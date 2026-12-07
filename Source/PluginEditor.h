#pragma once

#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Visual de painel de bastidor dos anos 1920: aço preto "crackle",
// placa de níquel, knobs de baquelite e um miliamperímetro de placa.
class VintageLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VintageLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

class PlateMeter final : public juce::Component
{
public:
    void setValue (float milliamps);
    void paint (juce::Graphics&) override;

private:
    float value = 0.0f, shown = 0.0f;
};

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
