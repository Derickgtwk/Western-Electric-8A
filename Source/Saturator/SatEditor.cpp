#include "SatEditor.h"

using namespace juce;
using namespace vintage;

namespace
{
constexpr int kWidth = 560, kHeight = 360;

// válvulas de cada modelo, gravadas na plaqueta
const char* const kSubtitles[] = {
    "SATURADOR  ·  102-D  102-D  205-D",
    "SATURADOR  ·  4 × 101-D  ·  RC",
    "SATURADOR  ·  VF14  ·  CLASSE A",
    "SATURADOR  ·  BA-11A  →  BA-2A  ·  EF37A",
};
}

Type8ASatEditor::Type8ASatEditor (Type8ASatProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&lnf);
    texture = makePanelTexture (kWidth, kHeight);

    model.addItemList (Type8ASatProcessor::modelNames(), 1);
    addAndMakeVisible (model);
    modelAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, SatIDs::model, model);

    modelLabel.setText ("MODELO", dontSendNotification);
    modelLabel.setFont (serif (13.0f, true));
    modelLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (modelLabel);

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
    startTimerHz (10);
}

void Type8ASatEditor::timerCallback()
{
    const int m = model.getSelectedItemIndex();
    if (m != shownModel)
    {
        shownModel = m;
        repaint (140, 16, 280, 64); // só a plaqueta
    }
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

    const int m = jlimit (0, Type8ASatProcessor::kNumModels - 1, model.getSelectedItemIndex());
    drawNameplate (g, Rectangle<float> (140.0f, 16.0f, 280.0f, 64.0f), "TYPE 8-A  SAT",
                   String::fromUTF8 (kSubtitles[m]));

    g.setColour (kCream.withAlpha (0.18f));
    g.drawRoundedRectangle (Rectangle<float> (20.0f, 96.0f, 520.0f, 240.0f), 6.0f, 1.0f);
    g.drawHorizontalLine (140, 32.0f, 528.0f);
}

void Type8ASatEditor::resized()
{
    // Drive maior, à esquerda; Saída e Mix menores; chave de resposta à direita
    // seletor de modelo no alto; embaixo, Drive maior à esquerda, Saída e Mix
    // menores e a chave de resposta à direita
    modelLabel.setBounds (40, 108, 120, 22);
    model.setBounds (170, 106, 250, 26);

    constexpr int dy = 48;
    drive.label.setBounds (30, 104 + dy, 150, 18);
    drive.slider.setBounds (35, 120 + dy, 140, 160);

    output.label.setBounds (190, 120 + dy, 110, 18);
    output.slider.setBounds (200, 138 + dy, 90, 120);
    mix.label.setBounds (300, 120 + dy, 110, 18);
    mix.slider.setBounds (310, 138 + dy, 90, 120);

    responseLabel.setBounds (405, 140 + dy, 130, 18);
    response.setBounds (430, 166 + dy, 110, 56);
}
