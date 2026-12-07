#include "Vintage.h"

using namespace juce;

namespace vintage
{
const Colour kPanel   { 0xff17150f };
const Colour kCream   { 0xffe9dfc4 };
const Colour kBrass   { 0xffb8914a };
const Colour kNickelA { 0xffd9d9d2 };
const Colour kNickelB { 0xff8e8f88 };
const Colour kEngrave { 0xff2a2620 };
const Colour kRed     { 0xffa8322a };

Font serif (float h, bool bold)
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

Image makePanelTexture (int w, int h)
{
    Image texture (Image::RGB, w, h, true);
    Graphics tg (texture);
    tg.fillAll (kPanel);
    Random rng (8);
    const int dots = w * h / 44;
    for (int i = 0; i < dots; ++i)
    {
        const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h;
        const float s = 0.6f + rng.nextFloat() * 2.2f;
        tg.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.03f + rng.nextFloat() * 0.05f));
        tg.fillEllipse (x, y, s, s);
    }
    return texture;
}

void drawNameplate (Graphics& g, Rectangle<float> plate, const String& title, const String& subtitle)
{
    g.setGradientFill (ColourGradient (kNickelA, plate.getTopLeft(), kNickelB, plate.getBottomRight(), false));
    g.fillRoundedRectangle (plate, 4.0f);
    g.setColour (kEngrave);
    g.drawRoundedRectangle (plate.reduced (3.0f), 3.0f, 1.0f);
    g.setFont (serif (28.0f, true));
    g.drawText (title, plate.withTrimmedBottom (22.0f), Justification::centredBottom);
    g.setFont (serif (11.0f));
    g.drawText (subtitle, plate.withTrimmedTop (42.0f).withTrimmedBottom (6.0f), Justification::centred);
    for (auto pt : { Point<float> (plate.getX() + 10, plate.getCentreY()), Point<float> (plate.getRight() - 10, plate.getCentreY()) })
        drawScrew (g, pt, 4.0f);
}
} // namespace vintage

using namespace vintage;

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
    const auto plate = Rectangle<float> (area.getX() + 2.0f, area.getY() + 2.0f, 26.0f, area.getHeight() - 4.0f);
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
    const auto upText = b.getProperties().getWithDefault ("upText", "H").toString();
    const auto downText = b.getProperties().getWithDefault ("downText", "L").toString();
    g.drawText (upText, area.withTrimmedLeft (plate.getRight() - area.getX() + 6.0f).removeFromTop (area.getHeight() * 0.5f), Justification::centredLeft);
    g.drawText (downText, area.withTrimmedLeft (plate.getRight() - area.getX() + 6.0f).removeFromBottom (area.getHeight() * 0.5f), Justification::centredLeft);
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

