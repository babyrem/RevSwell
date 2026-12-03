#pragma once
#include <JuceHeader.h>

class RevSwellAudioProcessor : public juce::AudioProcessor
{
public:
    RevSwellAudioProcessor();
    ~RevSwellAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

    bool loadVocalFile(const juce::File& file);
    void renderRiser();
    void triggerPreview();
    juce::File exportTempWav();
    bool hasAudio() const { return dryBuffer.getNumSamples() > 0; }

    float swellSeconds = 2.0f;
    float roomSize = 0.85f;
    float curvePower = 2.2f;
    bool phoneMode = false;

    bool stutterEnabled = false;
    int stutterRateIndex = 2; // 0=1/4, 1=1/8, 2=1/16, 3=1/32, 4=1/64
    float stutterDepth = 1.0f;

private:
    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> riserBuffer;
    juce::SpinLock bufferLock;

    double currentSampleRate = 44100.0;
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<bool> isPreviewing { false };
    std::atomic<int> playhead { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RevSwellAudioProcessor)
};
