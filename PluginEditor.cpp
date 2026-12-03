#include "PluginEditor.h"

RevSwellAudioProcessorEditor::RevSwellAudioProcessorEditor(RevSwellAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(460, 370);

    auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& name,
                            double min, double max, double val, std::function<void(float)> onChange)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
        s.setRange(min, max, 0.05);
        s.setValue(val, juce::dontSendNotification);
        s.onValueChange = [this, &s, onChange] {
            onChange((float)s.getValue());
            processor.renderRiser();
        };
        addAndMakeVisible(s);

        l.setText(name, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(l);
    };

    setupKnob(swellSlider, swellLabel, "Swell (s)", 0.5, 5.0, processor.swellSeconds,
              [this](float v) { processor.swellSeconds = v; });
    setupKnob(roomSlider, roomLabel, "Reverb Size", 0.2, 0.99, processor.roomSize,
              [this](float v) { processor.roomSize = v; });
    setupKnob(curveSlider, curveLabel, "Curve", 0.5, 4.0, processor.curvePower,
              [this](float v) { processor.curvePower = v; });

    phoneToggle.setToggleState(processor.phoneMode, juce::dontSendNotification);
    phoneToggle.onClick = [this] {
        processor.phoneMode = phoneToggle.getToggleState();
        processor.renderRiser();
    };
    addAndMakeVisible(phoneToggle);

    stutterToggle.setToggleState(processor.stutterEnabled, juce::dontSendNotification);
    stutterToggle.onClick = [this] {
        processor.stutterEnabled = stutterToggle.getToggleState();
        processor.renderRiser();
    };
    addAndMakeVisible(stutterToggle);

    stutterRateBox.addItemList({ "1/4", "1/8", "1/16", "1/32", "1/64" }, 1);
    stutterRateBox.setSelectedId(processor.stutterRateIndex + 1, juce::dontSendNotification);
    stutterRateBox.onChange = [this] {
        processor.stutterRateIndex = juce::jmax(0, stutterRateBox.getSelectedId() - 1);
        processor.renderRiser();
    };
    addAndMakeVisible(stutterRateBox);

    stutterDepthLabel.setText("Depth", juce::dontSendNotification);
    stutterDepthLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(stutterDepthLabel);

    stutterDepthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    stutterDepthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 22);
    stutterDepthSlider.setRange(0.0, 1.0, 0.05);
    stutterDepthSlider.setValue(processor.stutterDepth, juce::dontSendNotification);
    stutterDepthSlider.onValueChange = [this] {
        processor.stutterDepth = (float)stutterDepthSlider.getValue();
        processor.renderRiser();
    };
    addAndMakeVisible(stutterDepthSlider);

    previewBtn.onClick = [this] { processor.triggerPreview(); };
    addAndMakeVisible(previewBtn);

    statusLabel.setText("Drop a vocal WAV file anywhere on this window", juce::dontSendNotification);
    statusLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(statusLabel);

    dragPad.onRequestFile = [this] { return processor.exportTempWav(); };
    addAndMakeVisible(dragPad);
}

void RevSwellAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff14161f));
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText("REV-SWELL", 16, 12, 200, 28, juce::Justification::left);
}

void RevSwellAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(16);
    area.removeFromTop(34);

    statusLabel.setBounds(area.removeFromTop(24));
    area.removeFromTop(8);

    auto knobRow = area.removeFromTop(115);
    int w = knobRow.getWidth() / 3;
    auto placeKnob = [&](juce::Slider& s, juce::Label& l) {
        auto col = knobRow.removeFromLeft(w);
        l.setBounds(col.removeFromTop(20));
        s.setBounds(col);
    };
    placeKnob(swellSlider, swellLabel);
    placeKnob(roomSlider, roomLabel);
    placeKnob(curveSlider, curveLabel);

    area.removeFromTop(10);
    auto btnRow = area.removeFromTop(32);
    previewBtn.setBounds(btnRow.removeFromLeft(160));
    btnRow.removeFromLeft(16);
    phoneToggle.setBounds(btnRow.removeFromLeft(120));

    area.removeFromTop(10);
    auto stutterRow = area.removeFromTop(28);
    stutterToggle.setBounds(stutterRow.removeFromLeft(88));
    stutterRow.removeFromLeft(8);
    stutterRateBox.setBounds(stutterRow.removeFromLeft(76));
    stutterRow.removeFromLeft(8);
    stutterDepthLabel.setBounds(stutterRow.removeFromLeft(46));
    stutterRow.removeFromLeft(4);
    stutterDepthSlider.setBounds(stutterRow);

    area.removeFromTop(14);
    dragPad.setBounds(area);
}

bool RevSwellAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    return !files.isEmpty() && (files[0].endsWithIgnoreCase(".wav") || files[0].endsWithIgnoreCase(".aif"));
}

void RevSwellAudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int)
{
    juce::File f(files[0]);
    if (processor.loadVocalFile(f))
        statusLabel.setText("Loaded: " + f.getFileName(), juce::dontSendNotification);
}
