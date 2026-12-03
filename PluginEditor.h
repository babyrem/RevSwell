#pragma once
#include "PluginProcessor.h"

class DragExportPad : public juce::Component
{
public:
    std::function<juce::File()> onRequestFile;

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff252936));
        g.setColour(juce::Colour(0xff6ee7b7));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2), 6.0f, 1.5f);
        g.setFont(15.0f);
        g.drawText("DRAG THIS BAR INTO FL STUDIO PLAYLIST", getLocalBounds(), juce::Justification::centred);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 6 && onRequestFile)
        {
            auto file = onRequestFile();
            if (file.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false);
        }
    }
};

class RevSwellAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::FileDragAndDropTarget
{
public:
    explicit RevSwellAudioProcessorEditor(RevSwellAudioProcessor&);
    ~RevSwellAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    RevSwellAudioProcessor& processor;

    juce::Slider swellSlider, roomSlider, curveSlider, stutterDepthSlider;
    juce::Label swellLabel, roomLabel, curveLabel, stutterDepthLabel, statusLabel;
    juce::ToggleButton phoneToggle { "Phone EQ" };
    juce::ToggleButton stutterToggle { "Stutter" };
    juce::ComboBox stutterRateBox;
    juce::TextButton previewBtn { "Preview Riser" };
    DragExportPad dragPad;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RevSwellAudioProcessorEditor)
};
