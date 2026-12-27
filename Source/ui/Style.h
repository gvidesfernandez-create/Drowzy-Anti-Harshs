#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include <optional>

namespace style
{
const juce::Colour sapphire { 0xff2f86ff }, sapphireLight { 0xff9fd0ff }, rust { 0xffb8452f }, rustLine { 0xffff6247 },
                   glass { 0xff080b12 }, ink { 0xff171b23 }, silver { 0xffd7dde6 }, muted { 0xff8b97ab };

inline juce::String u (const char* utf8) { return juce::String::fromUTF8 (utf8); }

inline juce::Font font (float height, bool bold = true)
{
    static const auto boldFace = juce::Typeface::createSystemTypefaceFor (BinaryData::RajdhaniBold_ttf, BinaryData::RajdhaniBold_ttfSize);
    static const auto semiFace = juce::Typeface::createSystemTypefaceFor (BinaryData::RajdhaniSemiBold_ttf, BinaryData::RajdhaniSemiBold_ttfSize);
    return juce::Font (juce::FontOptions (bold ? boldFace : semiFace).withHeight (height));
}

inline juce::String hz (float f)
{
    if (f >= 1000.0f)
        return juce::String (f / 1000.0f, f >= 10000.0f ? 1 : 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz";
    return juce::String (juce::roundToInt (f)) + " Hz";
}

inline void glowStroke (juce::Graphics& g, const juce::Path& p, float width, juce::Colour c = sapphire)
{
    const juce::PathStrokeType::JointStyle j = juce::PathStrokeType::curved;
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (c.withAlpha (0.07f));
        g.strokePath (p, juce::PathStrokeType (width + i * 3.5f, j, juce::PathStrokeType::rounded));
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (width, j, juce::PathStrokeType::rounded));
    g.setColour (sapphireLight.withAlpha (0.85f));
    g.strokePath (p, juce::PathStrokeType (width * 0.35f, j, juce::PathStrokeType::rounded));
}

// Rotulación propia "bubble" minimalista: trazos gruesos con uniones y puntas redondas.
inline float glyph (juce::Path& p, juce::juce_wchar c, float x, float h)
{
    float w = 0.66f;
    auto M = [&] (float a, float b) { p.startNewSubPath (x + a * h, b * h); };
    auto L = [&] (float a, float b) { p.lineTo (x + a * h, b * h); };
    auto Q = [&] (float ca, float cb, float a, float b) { p.quadraticTo (x + ca * h, cb * h, x + a * h, b * h); };
    switch (c)
    {
        case 'D': w = 0.70f; M (0, 0); L (.28f, 0); Q (.70f, 0, .70f, .5f); Q (.70f, 1, .28f, 1); L (0, 1); p.closeSubPath(); break;
        case 'R': M (0, 1); L (0, 0); L (.40f, 0); Q (.66f, 0, .66f, .27f); Q (.66f, .54f, .40f, .54f); L (0, .54f); M (.36f, .54f); L (.66f, 1); break;
        case 'O': w = 0.72f; M (.36f, 0); Q (.72f, 0, .72f, .36f); L (.72f, .64f); Q (.72f, 1, .36f, 1); Q (0, 1, 0, .64f); L (0, .36f); Q (0, 0, .36f, 0); break;
        case 'W': w = 0.98f; M (0, 0); L (.24f, 1); L (.49f, .34f); L (.74f, 1); L (.98f, 0); break;
        case 'Z': M (0, 0); L (.66f, 0); L (0, 1); L (.66f, 1); break;
        case 'Y': w = 0.68f; M (0, 0); L (.34f, .5f); L (.68f, 0); M (.34f, .5f); L (.34f, 1); break;
        case 'T': M (0, 0); L (.66f, 0); M (.33f, 0); L (.33f, 1); break;
        case 'H': w = 0.64f; M (0, 0); L (0, 1); M (.64f, 0); L (.64f, 1); M (0, .5f); L (.64f, .5f); break;
        case 'E': w = 0.56f; M (.56f, 0); L (.16f, 0); Q (0, 0, 0, .16f); L (0, .84f); Q (0, 1, .16f, 1); L (.56f, 1); M (0, .5f); L (.46f, .5f); break;
        case 'P': w = 0.64f; M (0, 1); L (0, 0); L (.38f, 0); Q (.64f, 0, .64f, .29f); Q (.64f, .58f, .38f, .58f); L (0, .58f); break;
        case 'U': M (0, 0); L (0, .66f); Q (0, 1, .33f, 1); Q (.66f, 1, .66f, .66f); L (.66f, 0); break;
        case 'C': M (.66f, .15f); Q (.56f, 0, .36f, 0); Q (0, 0, 0, .5f); Q (0, 1, .36f, 1); Q (.56f, 1, .66f, .85f); break;
        default:  w = 0.30f; break;
    }
    return w * h;
}

inline juce::Path lettering (const juce::String& text, float height, float gap)
{
    juce::Path p;
    float x = 0.0f;
    for (auto c : text)
        x += glyph (p, c, x, height) + gap;
    return p;
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::Slider::textBoxTextColourId, silver);
        setColour (juce::Slider::textBoxBackgroundColourId, glass);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff1c2a44));
        setColour (juce::ComboBox::textColourId, silver);
        setColour (juce::PopupMenu::backgroundColourId, ink);
        setColour (juce::PopupMenu::textColourId, silver);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, sapphire);
        setColour (juce::Label::textWhenEditingColourId, silver);
        setColour (juce::TextEditor::highlightColourId, sapphire.withAlpha (0.5f));
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (font (19.0f));
        return l;
    }

    juce::Font getLabelFont (juce::Label& l) override              { return font (l.getFont().getHeight()); }
    juce::Font getComboBoxFont (juce::ComboBox&) override          { return font (21.0f); }
    juce::Font getPopupMenuFont() override                         { return font (18.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (15.0f); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
        const auto c = area.getCentre();
        const float angle = start + pos * (end - start);
        auto circle = [c] (float radius) { return juce::Rectangle<float> (radius * 2, radius * 2).withCentre (c); };

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (circle (r + 3).translated (0, 4));
        g.setColour (ink);
        g.fillEllipse (circle (r + 2));

        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, end, true);
        g.setColour (juce::Colour (0xff26344f));
        g.strokePath (track, juce::PathStrokeType (3.0f));
        if (pos > 0.001f)
        {
            value.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, angle, true);
            glowStroke (g, value, 3.2f);
        }

        const float cap = r * 0.74f;
        g.setGradientFill ({ juce::Colour (0xff4b5262), c.x, c.y - r, juce::Colour (0xff181c25), c.x, c.y + r, false });
        g.fillEllipse (circle (r - 6));
        g.setGradientFill ({ juce::Colour (0xfff2f4f7), c.x - cap, c.y - cap, juce::Colour (0xff6f7784), c.x + cap, c.y + cap, false });
        g.fillEllipse (circle (cap));
        for (int i = 0; i < 90; ++i)                     // reflejo de metal torneado
        {
            const float a = juce::MathConstants<float>::twoPi * i / 90.0f;
            const float s = std::cos (2.0f * (a - 0.7f));
            g.setColour ((s > 0 ? juce::Colours::white : juce::Colours::black).withAlpha (std::abs (s) * 0.13f));
            g.drawLine (c.x, c.y, c.x + std::sin (a) * (cap - 2), c.y - std::cos (a) * (cap - 2), 1.6f);
        }
        juce::Path pointer;
        pointer.startNewSubPath (c.getPointOnCircumference (cap * 0.55f, angle));
        pointer.lineTo (c.getPointOnCircumference (cap * 0.94f, angle));
        g.setColour (sapphire);
        g.strokePath (pointer, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<int> (w, h).toFloat().reduced (2.0f);
        g.setColour (glass);
        g.fillRoundedRectangle (r, 9.0f);
        juce::Path outline;
        outline.addRoundedRectangle (r, 9.0f);
        glowStroke (g, outline, 1.4f);
        juce::Path arrow;
        arrow.startNewSubPath (w - 28.0f, h * 0.44f);
        arrow.lineTo (w - 21.0f, h * 0.60f);
        arrow.lineTo (w - 14.0f, h * 0.44f);
        g.strokePath (arrow, juce::PathStrokeType (2.2f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 36, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (b.getToggleState() ? sapphire.withAlpha (0.75f) : juce::Colour (down || over ? 0xff1b2740 : 0xff0e1422));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (sapphire.withAlpha (over ? 0.9f : 0.45f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
};

// Perilla: arrastre vertical, Shift para ajuste fino, doble clic restaura, valor editable.
class Knob : public juce::Slider
{
public:
    Knob()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 24);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! isEnabled())
            return;
        lastY = e.position.y;
        proportion = valueToProportionOfLength (getValue());
        gesture.emplace (*this);                 // avisa al DAW: inicio de automatización
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! gesture)
            return;
        const double perPixel = e.mods.isShiftDown() ? 0.0005 : 0.005;
        proportion = juce::jlimit (0.0, 1.0, proportion + (lastY - e.position.y) * perPixel);
        lastY = e.position.y;
        setValue (proportionOfLengthToValue (proportion), juce::sendNotificationSync);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        gesture.reset();
    }

private:
    float lastY = 0.0f;
    double proportion = 0.0;
    std::optional<juce::Slider::ScopedDragNotification> gesture;
};
} // namespace style
