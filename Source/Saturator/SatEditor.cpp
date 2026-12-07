#include "SatEditor.h"

using namespace juce;
using namespace vintage;

namespace
{
constexpr int kWidth = 560, kHeight = 320;
}

Type8ASatEditor::Type8ASatEditor (Type8ASatProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&lnf);
    texture = makePanelTexture (kWidth, kHeight);

    addKnob (drive, SatIDs::drive, "DRIVE");
    addKnob (output, SatIDs::output, String::fromUTF8 ("SAÍDA"));
    addKnob (mix, SatIDs::mix, "MIX");

    response.getProperties().set ("upText", "AMPLA");
    response.getProperties().set ("downText", "ORIGINAL");
    addAndMakeVisible (response);
    responseAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, SatIDs::response, response);

    responseLabel.setText ("RESPOSTA", dontSendNotification);
    responseLabel.setFont (serif (13.0f, true));
    responseLabel.setJustificationType (Justification::centred);
    addAndMakeVisible (responseLabel);

    setSize (kWidth, kHeight);
}

Type8ASatEditor::~Type8ASatEditor()
{
    setLookAndFeel (nullptr);
}

void Type8ASatEditor::addKnob (Knob& k, const char* paramId, const String& caption)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 18);
    k.slider.setColour (Slider::textBoxOutlineColourId, kBrass.withAlpha (0.3f));
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (k.slider);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k.slider);

    k.label.setText (caption, dontSendNotification);
    k.label.setFont (serif (13.0f, true));
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.label);
}

void Type8ASatEditor::paint (Graphics& g)
{
    g.drawImageAt (texture, 0, 0);

    const auto b = getLocalBounds().toFloat();
    g.setColour (Colours::black);
    g.drawRect (b, 3.0f);
    for (auto pt : { Point<float> (16, 16), Point<float> (b.getRight() - 16, 16), Point<float> (16, b.getBottom() - 16), Point<float> (b.getRight() - 16, b.getBottom() - 16) })
        drawScrew (g, pt, 6.0f);

    drawNameplate (g, Rectangle<float> (140.0f, 16.0f, 280.0f, 64.0f), "TYPE 8-A  SAT",
                   String::fromUTF8 ("SATURADOR  ·  102-D  102-D  205-D"));

    g.setColour (kCream.withAlpha (0.18f));
    g.drawRoundedRectangle (Rectangle<float> (20.0f, 96.0f, 520.0f, 200.0f), 6.0f, 1.0f);
}

void Type8ASatEditor::resized()
{
    // Drive maior, à esquerda; Saída e Mix menores; chave de resposta à direita
    drive.label.setBounds (30, 104, 150, 18);
    drive.slider.setBounds (35, 122, 140, 164);

    output.label.setBounds (190, 120, 110, 18);
    output.slider.setBounds (200, 138, 90, 120);
    mix.label.setBounds (300, 120, 110, 18);
    mix.slider.setBounds (310, 138, 90, 120);

    responseLabel.setBounds (405, 140, 130, 18);
    response.setBounds (430, 166, 110, 56);
}
