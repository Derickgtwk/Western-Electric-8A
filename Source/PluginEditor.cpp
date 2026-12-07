#include "PluginEditor.h"

using namespace juce;

using namespace vintage;

//==============================================================================
Type8AEditor::Type8AEditor (Type8AProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&lnf);

    // textura "crackle" do painel, gerada uma vez
    texture = Image (Image::RGB, 860, 460, true);
    {
        Graphics tg (texture);
        tg.fillAll (kPanel);
        Random rng (8);
        for (int i = 0; i < 9000; ++i)
        {
            const float x = rng.nextFloat() * 860.0f, y = rng.nextFloat() * 460.0f;
            const float s = 0.6f + rng.nextFloat() * 2.2f;
            tg.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.03f + rng.nextFloat() * 0.05f));
            tg.fillEllipse (x, y, s, s);
        }
    }

    addKnob (input, ParamIDs::input, "ENTRADA");
    addKnob (gainPot, ParamIDs::gainPot, "GANHO");
    addKnob (filament, ParamIDs::filament, "FILAMENTO");
    addKnob (bVolts, ParamIDs::bVolts, "BATERIA B");
    addKnob (iron, ParamIDs::iron, "FERRO");
    addKnob (bandwidth, ParamIDs::bandwidth, "BANDA");
    addKnob (noise, ParamIDs::noise, String::fromUTF8 ("RUÍDO"));
    addKnob (output, ParamIDs::output, String::fromUTF8 ("SAÍDA"));
    addKnob (mix, ParamIDs::mix, "MIX");

    addAndMakeVisible (gainSwitch);
    gainSwitchAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::gainSwitch, gainSwitch);

    stage3.addItemList ({ String::fromUTF8 ("130 V / C −9 V"), String::fromUTF8 ("350 V / C −22,5 V") }, 1);
    quality.addItemList ({ "1x", "2x", "4x" }, 1);
    addAndMakeVisible (stage3);
    addAndMakeVisible (quality);
    stage3Attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::stage3, stage3);
    qualityAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::quality, quality);

    for (auto [label, text] : { std::pair { &gainSwitchLabel, "CHAVE DE GANHO" }, { &stage3Label, "3º ESTÁGIO" }, { &qualityLabel, "OVERSAMPLING" } })
    {
        label->setText (String::fromUTF8 (text), dontSendNotification);
        label->setFont (serif (12.0f, true));
        label->setJustificationType (Justification::centredLeft);
        addAndMakeVisible (*label);
    }

    addAndMakeVisible (meter);

    setSize (860, 460);
    startTimerHz (30);
}

Type8AEditor::~Type8AEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Type8AEditor::addKnob (Knob& k, const char* paramId, const String& caption)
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

void Type8AEditor::paint (Graphics& g)
{
    g.drawImageAt (texture, 0, 0);

    const auto b = getLocalBounds().toFloat();
    // chanfro do painel
    g.setColour (Colours::black);
    g.drawRect (b, 3.0f);
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawRect (b.reduced (3.0f), 1.0f);

    for (auto pt : { Point<float> (18, 18), Point<float> (b.getRight() - 18, 18), Point<float> (18, b.getBottom() - 18), Point<float> (b.getRight() - 18, b.getBottom() - 18) })
        drawScrew (g, pt, 7.0f);

    // placa de identificação em níquel
    const auto plate = Rectangle<float> (250.0f, 18.0f, 360.0f, 64.0f);
    g.setGradientFill (ColourGradient (kNickelA, plate.getTopLeft(), kNickelB, plate.getBottomRight(), false));
    g.fillRoundedRectangle (plate, 4.0f);
    g.setColour (kEngrave);
    g.drawRoundedRectangle (plate.reduced (3.0f), 3.0f, 1.0f);
    g.setFont (serif (28.0f, true));
    g.drawText ("TYPE 8-A", plate.withTrimmedBottom (22.0f), Justification::centredBottom);
    g.setFont (serif (11.0f));
    g.drawText (String::fromUTF8 ("AMPLIFICADOR  ·  1923  ·  102-D  102-D  205-D"), plate.withTrimmedTop (42.0f).withTrimmedBottom (6.0f), Justification::centred);
    for (auto pt : { Point<float> (plate.getX() + 10, plate.getCentreY()), Point<float> (plate.getRight() - 10, plate.getCentreY()) })
        drawScrew (g, pt, 4.0f);

    // molduras gravadas das seções
    g.setColour (kCream.withAlpha (0.18f));
    g.drawRoundedRectangle (Rectangle<float> (290.0f, 100.0f, 548.0f, 330.0f), 6.0f, 1.0f);
    g.drawRoundedRectangle (Rectangle<float> (22.0f, 100.0f, 254.0f, 330.0f), 6.0f, 1.0f);

    g.setColour (kCream.withAlpha (0.4f));
    g.setFont (serif (10.0f));
    g.drawText (String::fromUTF8 ("BATERIAS:  A 12 V  ·  B 130 V e 350 V  ·  C −9 V ou −22,5 V"), Rectangle<float> (290.0f, 432.0f, 548.0f, 20.0f), Justification::centred);
}

void Type8AEditor::resized()
{
    meter.setBounds (39, 108, 220, 200);

    const int lx = 40, lw = 220;
    gainSwitchLabel.setBounds (lx, 318, 110, 18);
    gainSwitch.setBounds (lx + 150, 312, 70, 44);
    stage3Label.setBounds (lx, 364, 110, 22);
    stage3.setBounds (lx + 100, 364, lw - 100, 24);
    qualityLabel.setBounds (lx, 396, 110, 22);
    quality.setBounds (lx + 100, 396, lw - 100, 24);

    Knob* row1[] = { &input, &gainPot, &filament, &bVolts, &iron };
    Knob* row2[] = { &bandwidth, &noise, &output, &mix };
    auto place = [] (Knob* const* row, int count, int y)
    {
        const int pitch = 108;
        const int x0 = 296 + (5 - count) * pitch / 2;
        for (int i = 0; i < count; ++i)
        {
            const int x = x0 + i * pitch;
            row[i]->label.setBounds (x, y, pitch, 18);
            row[i]->slider.setBounds (x + 6, y + 18, 96, 120);
        }
    };
    place (row1, 5, 112);
    place (row2, 4, 274);
}

void Type8AEditor::timerCallback()
{
    meter.setValue (processor.plateMilliamps.load());
}
