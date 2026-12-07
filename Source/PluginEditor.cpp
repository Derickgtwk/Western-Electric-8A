#include "PluginEditor.h"

using namespace juce;

namespace
{
const Colour kPanel   { 0xff17150f };
const Colour kCream   { 0xffe9dfc4 };
const Colour kBrass   { 0xffb8914a };
const Colour kNickelA { 0xffd9d9d2 };
const Colour kNickelB { 0xff8e8f88 };
const Colour kEngrave { 0xff2a2620 };
const Colour kRed     { 0xffa8322a };

Font serif (float h, bool bold = false)
{
    return Font (FontOptions (Font::getDefaultSerifFontName(), h, bold ? Font::bold : Font::plain));
}

void drawScrew (Graphics& g, Point<float> c, float r)
{
    g.setGradientFill (ColourGradient (kNickelA, c.translated (-r, -r), kNickelB.darker (0.4f), c.translated (r, r), false));
    g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
    g.setColour (kEngrave.withAlpha (0.8f));
    g.drawLine (c.x - r * 0.7f, c.y + r * 0.2f, c.x + r * 0.7f, c.y - r * 0.2f, 1.3f);
}
} // namespace

//==============================================================================
VintageLookAndFeel::VintageLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, kCream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, kCream);
    setColour (ComboBox::textColourId, kCream);
    setColour (ComboBox::arrowColourId, kBrass);
    setColour (PopupMenu::backgroundColourId, kPanel.brighter (0.1f));
    setColour (PopupMenu::textColourId, kCream);
    setColour (PopupMenu::highlightedBackgroundColourId, kBrass.darker (0.3f));
    setColour (ToggleButton::textColourId, kCream);
}

void VintageLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, Slider&)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();

    // escala gravada (marcas 0..10, como nos potenciômetros da época)
    g.setColour (kCream.withAlpha (0.75f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        const float r1 = r * 0.86f, r2 = r * (i % 5 == 0 ? 1.0f : 0.94f);
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), i % 5 == 0 ? 1.6f : 1.0f);
    }

    // knob de baquelite
    const float kr = r * 0.72f;
    const auto knob = Rectangle<float> (kr * 2, kr * 2).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (knob.translated (2.0f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xff4a3a2c), knob.getTopLeft(), Colour (0xff0d0a08), knob.getBottomRight(), false));
    g.fillEllipse (knob);
    // estrias
    g.setColour (Colours::black.withAlpha (0.45f));
    for (int i = 0; i < 24; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 24.0f;
        g.drawLine (c.x + kr * 0.92f * std::sin (a), c.y - kr * 0.92f * std::cos (a), c.x + kr * std::sin (a), c.y - kr * std::cos (a), 1.2f);
    }
    const auto cap = knob.reduced (kr * 0.22f);
    g.setGradientFill (ColourGradient (Colour (0xff3b2f25), cap.getTopLeft(), Colour (0xff1a1410), cap.getBottomRight(), false));
    g.fillEllipse (cap);

    // ponteiro
    const float angle = startAngle + pos * (endAngle - startAngle);
    Path p;
    p.addRoundedRectangle (-1.8f, -kr * 0.95f, 3.6f, kr * 0.55f, 1.5f);
    g.setColour (kCream);
    g.fillPath (p, AffineTransform::rotation (angle).translated (c));
}

void VintageLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool, bool)
{
    // chave de alavanca (tumbler) com placa H / L, como a "gain switch" do 8-A
    const auto area = b.getLocalBounds().toFloat();
    const auto plate = area.withSizeKeepingCentre (26.0f, area.getHeight() - 4.0f);
    g.setGradientFill (ColourGradient (kNickelA, plate.getTopLeft(), kNickelB, plate.getBottomRight(), false));
    g.fillRoundedRectangle (plate, 4.0f);
    const auto c = plate.getCentre();
    g.setColour (Colours::black);
    g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c));
    const float dir = b.getToggleState() ? -1.0f : 1.0f;
    g.setColour (kNickelA.brighter (0.2f));
    g.drawLine (c.x, c.y, c.x, c.y + dir * plate.getHeight() * 0.38f, 5.0f);
    g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ c.x, c.y + dir * plate.getHeight() * 0.38f }));

    g.setColour (kCream);
    g.setFont (serif (12.0f, true));
    g.drawText ("H", area.withTrimmedLeft (plate.getRight() - area.getX() + 6.0f).removeFromTop (area.getHeight() * 0.5f), Justification::centredLeft);
    g.drawText ("L", area.withTrimmedLeft (plate.getRight() - area.getX() + 6.0f).removeFromBottom (area.getHeight() * 0.5f), Justification::centredLeft);
}

void VintageLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    const auto r = Rectangle<float> ((float) w, (float) h).reduced (1.0f);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (kBrass.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path tri;
    const float ax = r.getRight() - 12.0f, ay = r.getCentreY();
    tri.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (kBrass);
    g.fillPath (tri);
}

Font VintageLookAndFeel::getComboBoxFont (ComboBox&) { return serif (13.0f); }

Label* VintageLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (serif (12.0f));
    l->setColour (Label::textColourId, kCream.withAlpha (0.85f));
    l->setColour (Label::outlineColourId, kBrass.withAlpha (0.25f));
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    return l;
}

//==============================================================================
void PlateMeter::setValue (float mA)
{
    value = mA;
    shown += 0.25f * (value - shown); // inércia do ponteiro
    repaint();
}

void PlateMeter::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (4.0f);
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;

    // aro de latão
    g.setGradientFill (ColourGradient (kBrass.brighter (0.4f), b.getTopLeft(), kBrass.darker (0.6f), b.getBottomRight(), false));
    g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (c));
    const auto face = Rectangle<float> (r * 1.8f, r * 1.8f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xfff1e8cf), face.getTopLeft(), Colour (0xffcfc2a0), face.getBottomRight(), false));
    g.fillEllipse (face);

    const auto pivot = Point<float> (c.x, c.y + r * 0.45f);
    const float len = r * 0.95f;
    const float a0 = -0.85f, a1 = 0.85f;
    constexpr float maxMa = 40.0f;

    g.setColour (kEngrave);
    g.setFont (serif (r * 0.12f));
    for (int i = 0; i <= 20; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 20.0f;
        const int label = i * 2;
        const bool major = i % 5 == 0;
        const float r1 = len * (major ? 0.82f : 0.87f), r2 = len * 0.93f;
        g.drawLine (pivot.x + r1 * std::sin (a), pivot.y - r1 * std::cos (a), pivot.x + r2 * std::sin (a), pivot.y - r2 * std::cos (a), major ? 1.5f : 0.8f);
        if (major)
        {
            const float rt = len * 0.70f;
            g.drawText (String (label), Rectangle<float> (30.0f, 14.0f).withCentre ({ pivot.x + rt * std::sin (a), pivot.y - rt * std::cos (a) }), Justification::centred);
        }
    }
    g.setFont (serif (r * 0.11f, true));
    g.drawText ("MILIAMPERES", face.withTrimmedTop (face.getHeight() * 0.52f).removeFromTop (r * 0.16f), Justification::centred);
    g.setFont (serif (r * 0.09f));
    g.drawText (String::fromUTF8 ("PLACA  ·  3º ESTÁGIO"), face.withTrimmedTop (face.getHeight() * 0.62f).removeFromTop (r * 0.14f), Justification::centred);

    const float v = jlimit (0.0f, maxMa * 1.05f, shown);
    const float a = a0 + (a1 - a0) * v / maxMa;
    g.setColour (kRed);
    g.drawLine (pivot.x, pivot.y, pivot.x + len * 0.9f * std::sin (a), pivot.y - len * 0.9f * std::cos (a), 1.8f);
    g.setColour (kEngrave);
    g.fillEllipse (Rectangle<float> (r * 0.12f, r * 0.12f).withCentre (pivot));

    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillEllipse (face.withHeight (face.getHeight() * 0.45f).reduced (face.getWidth() * 0.12f, 4.0f));
}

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
    gainSwitch.setBounds (lx + 110, 312, 110, 44);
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
