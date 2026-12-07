#pragma once

#include "SatProcessor.h"
#include "../ui/Vintage.h"

#include <juce_audio_processors/juce_audio_processors.h>

class Type8ASatEditor final : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit Type8ASatEditor (Type8ASatProcessor&);
    ~Type8ASatEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (Knob&, const char* paramId, const juce::String& caption);
    void timerCallback() override;

    Type8ASatProcessor& processor;
    VintageLookAndFeel lnf;
    juce::Image texture;

    juce::ComboBox model;
    juce::Label modelLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttachment;
    int shownModel = -1;

    Knob drive, output, mix;
    juce::ToggleButton response;
    juce::Label responseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> responseAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Type8ASatEditor)
};
