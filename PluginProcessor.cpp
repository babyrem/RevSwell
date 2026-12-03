#include "PluginProcessor.h"
#include "PluginEditor.h"

RevSwellAudioProcessor::RevSwellAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    formatManager.registerBasicFormats();
}

void RevSwellAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
}

void RevSwellAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // Keep project BPM synced with FL Studio
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpmOpt = pos->getBpm())
            {
                double hostBpm = *bpmOpt;
                if (hostBpm >= 40.0 && hostBpm <= 300.0)
                    currentBpm.store(hostBpm);
            }
        }
    }

    if (!isPreviewing.load())
        return;

    const juce::SpinLock::ScopedTryLockType lock(bufferLock);
    if (!lock.isLocked() || riserBuffer.getNumSamples() == 0)
        return;

    int numSamples = buffer.getNumSamples();
    int totalRiserSamples = riserBuffer.getNumSamples();
    int pos = playhead.load();

    for (int i = 0; i < numSamples; ++i)
    {
        if (pos >= totalRiserSamples)
        {
            isPreviewing.store(false);
            break;
        }
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            int srcCh = juce::jmin(ch, riserBuffer.getNumChannels() - 1);
            buffer.addSample(ch, i, riserBuffer.getSample(srcCh, pos));
        }
        ++pos;
    }
    playhead.store(pos);
}

bool RevSwellAudioProcessor::loadVocalFile(const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr)
        return false;

    int maxSamples = (int)(reader->sampleRate * 1.5);
    int numSamples = juce::jmin((int)reader->lengthInSamples, maxSamples);

    juce::AudioBuffer<float> temp(2, numSamples);
    reader->read(&temp, 0, numSamples, 0, true, true);

    {
        const juce::SpinLock::ScopedLockType lock(bufferLock);
        dryBuffer = std::move(temp);
    }

    renderRiser();
    return true;
}

void RevSwellAudioProcessor::renderRiser()
{
    if (dryBuffer.getNumSamples() == 0)
        return;

    int dryLen = dryBuffer.getNumSamples();
    int tailLen = (int)(swellSeconds * currentSampleRate);
    int totalLen = dryLen + tailLen;

    juce::AudioBuffer<float> work(2, totalLen);
    work.clear();

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < dryLen; ++i)
            work.setSample(ch, i, dryBuffer.getSample(ch, dryLen - 1 - i));

    juce::Reverb reverb;
    reverb.setSampleRate(currentSampleRate);
    juce::Reverb::Parameters params;
    params.roomSize = roomSize;
    params.damping = 0.35f;
    params.wetLevel = 1.0f;
    params.dryLevel = 0.0f;
    params.width = 1.0f;
    reverb.setParameters(params);
    reverb.processStereo(work.getWritePointer(0), work.getWritePointer(1), totalLen);

    for (int ch = 0; ch < 2; ++ch)
        work.reverse(ch, 0, totalLen);

    int outLen = juce::jmin(tailLen, totalLen);
    juce::AudioBuffer<float> out(2, outLen);
    int startOffset = totalLen - outLen;

    for (int ch = 0; ch < 2; ++ch)
        out.copyFrom(ch, 0, work, ch, startOffset, outLen);

    if (phoneMode)
    {
        juce::dsp::IIR::Filter<float> hpL, hpR, lpL, lpR;
        auto hpCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 350.0f);
        auto lpCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 3000.0f);
        hpL.coefficients = hpR.coefficients = hpCoeffs;
        lpL.coefficients = lpR.coefficients = lpCoeffs;

        for (int i = 0; i < outLen; ++i)
        {
            out.setSample(0, i, lpL.processSample(hpL.processSample(out.getSample(0, i))));
            out.setSample(1, i, lpR.processSample(hpR.processSample(out.getSample(1, i))));
        }
    }

    // Tempo-synced stutter gate (phase-locked to the end of the riser)
    if (stutterEnabled && stutterDepth > 0.001f)
    {
        static constexpr double rateBeats[5] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
        int idx = juce::jlimit(0, 4, stutterRateIndex);
        double bpm = juce::jlimit(40.0, 300.0, currentBpm.load());
        double samplesPerCycle = (60.0 / bpm) * rateBeats[idx] * currentSampleRate;

        if (samplesPerCycle > 16.0)
        {
            constexpr double edge = 0.08; // Short ramp to prevent clicks
            for (int i = 0; i < outLen; ++i)
            {
                double distFromEnd = (double)(outLen - 1 - i);
                double phase = 1.0 - (std::fmod(distFromEnd, samplesPerCycle) / samplesPerCycle);

                float gate = 0.0f;
                if (phase >= 0.5)
                {
                    double tOn = (phase - 0.5) / edge;
                    double tOff = (1.0 - phase) / edge;
                    gate = (float)juce::jlimit(0.0, 1.0, juce::jmin(tOn, tOff));
                }

                float gain = 1.0f - stutterDepth * (1.0f - gate);
                out.setSample(0, i, out.getSample(0, i) * gain);
                out.setSample(1, i, out.getSample(1, i) * gain);
            }
        }
    }

    int fadeOutSamples = juce::jmin(256, outLen / 8);
    for (int i = 0; i < outLen; ++i)
    {
        float t = (float)i / (float)outLen;
        float env = std::pow(t, curvePower);
        if (i > outLen - fadeOutSamples)
            env *= (float)(outLen - i) / (float)fadeOutSamples;

        out.setSample(0, i, out.getSample(0, i) * env);
        out.setSample(1, i, out.getSample(1, i) * env);
    }

    float peak = out.getMagnitude(0, outLen);
    if (peak > 0.0001f)
        out.applyGain(0.89f / peak);

    const juce::SpinLock::ScopedLockType lock(bufferLock);
    riserBuffer = std::move(out);
}

void RevSwellAudioProcessor::triggerPreview()
{
    playhead.store(0);
    isPreviewing.store(true);
}

juce::File RevSwellAudioProcessor::exportTempWav()
{
    const juce::SpinLock::ScopedLockType lock(bufferLock);
    if (riserBuffer.getNumSamples() == 0)
        return {};

    auto tempFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                        .getChildFile("RevSwell_Riser.wav");
    tempFile.deleteFile();

    juce::WavAudioFormat wav;
    if (auto stream = std::unique_ptr<juce::FileOutputStream>(tempFile.createOutputStream()))
    {
        if (auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                wav.createWriterFor(stream.get(), currentSampleRate, 2, 24, {}, 0)))
        {
            stream.release();
            writer->writeFromAudioSampleBuffer(riserBuffer, 0, riserBuffer.getNumSamples());
        }
    }
    return tempFile;
}

juce::AudioProcessorEditor* RevSwellAudioProcessor::createEditor()
{
    return new RevSwellAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RevSwellAudioProcessor();
}
