#pragma once

#include "PluginProcessor.h"

#include "ui/Vintage.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Painel completo do Type 8A: todos os controles do aparelho e o
// miliamperímetro de placa.
class Type8AEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Type8AEditor (Type8AProcessor&);
    ~Type8AEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (Knob&, const char* paramId, const juce::String& caption);

    Type8AProcessor& processor;
    VintageLookAndFeel lnf;
    juce::Image texture;

    Knob input, gainPot, filament, bVolts, iron, bandwidth, noise, output, mix;
    juce::ToggleButton gainSwitch { "H" };
    juce::ComboBox stage3, quality;
    juce::Label gainSwitchLabel, stage3Label, qualityLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gainSwitchAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stage3Attachment, qualityAttachment;
    PlateMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Type8AEditor)
};
