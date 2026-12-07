#pragma once
// Visual compartilhado pelos plugins: painel de bastidor dos anos 1920.

#include <juce_gui_basics/juce_gui_basics.h>

namespace vintage
{
extern const juce::Colour kPanel, kCream, kBrass, kNickelA, kNickelB, kEngrave, kRed;

juce::Font serif (float h, bool bold = false);
void drawScrew (juce::Graphics&, juce::Point<float> c, float r);
juce::Image makePanelTexture (int w, int h);
void drawNameplate (juce::Graphics&, juce::Rectangle<float> plate, const juce::String& title, const juce::String& subtitle);
} // namespace vintage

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
