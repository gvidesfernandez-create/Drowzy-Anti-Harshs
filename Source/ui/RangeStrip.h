#pragma once
#include "../PluginProcessor.h"
#include "Style.h"

// Control FRECUENCIAS: límites independientes, rango desplazable y zonas.
class RangeStrip : public juce::Component
{
public:
    explicit RangeStrip (DrowzyProcessor& p)
        : proc (p),
          lowAttach (*p.apvts.getParameter (ids::fmin), [this] (float) { refresh(); }),
          highAttach (*p.apvts.getParameter (ids::fmax), [this] (float) { refresh(); })
    {
        for (auto* label : { &lowText, &highText })
        {
            label->setEditable (true);
            label->setJustificationType (juce::Justification::centred);
            label->setFont (style::font (22.0f));
            label->setColour (juce::Label::textColourId, style::silver);
            addAndMakeVisible (label);
        }
        lowText.onTextChange  = [this] { typed (lowText, true); };
        highText.onTextChange = [this] { typed (highText, false); };

        static const struct { const char* name; float lo, hi; } zones[] =
            { { "Graves", 20, 120 }, { "Graves-medios", 120, 500 }, { "Medios", 500, 2000 },
              { "Presencia", 2000, 6000 }, { "Brillo", 6000, 20000 } };
        for (int i = 0; i < 5; ++i)
        {
            auto& b = zoneButtons[i];
            b.setButtonText (zones[i].name);
            const float lo = zones[i].lo, hi = zones[i].hi;
            b.onClick = [this, lo, hi]
            {
                lowAttach.setValueAsCompleteGesture (lo);
                highAttach.setValueAsCompleteGesture (hi);
            };
            addAndMakeVisible (b);
        }
        lowAttach.sendInitialUpdate();
    }

    void refresh()
    {
        const auto r = range();
        if (! lowText.isBeingEdited())  lowText.setText (style::hz (r.lo), juce::dontSendNotification);
        if (! highText.isBeingEdited()) highText.setText (style::hz (r.hi), juce::dontSendNotification);
        repaint();
    }

    void resized() override
    {
        lowText.setBounds (18, 32, 108, 40);
        highText.setBounds (getWidth() - 126, 32, 108, 40);
        const int widths[] = { 72, 112, 70, 86, 62 };
        int x = (getWidth() - (72 + 112 + 70 + 86 + 62 + 4 * 8)) / 2;
        for (int i = 0; i < 5; ++i)
        {
            zoneButtons[i].setBounds (x, getHeight() - 28, widths[i], 21);
            x += widths[i] + 8;
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (style::silver);
        g.setFont (style::font (18.0f).withExtraKerningFactor (0.18f));
        g.drawText ("FRECUENCIAS", getLocalBounds().removeFromTop (30).withTrimmedTop (6), juce::Justification::centred);
        for (auto* l : { &lowText, &highText })
        {
            auto box = l->getBounds().toFloat();
            g.setColour (style::glass);
            g.fillRoundedRectangle (box, 9.0f);
            g.setColour (juce::Colour (0xff2a3b5e));
            g.drawRoundedRectangle (box, 9.0f, 1.0f);
        }
        const auto t = track();
        g.setColour (juce::Colour (0xff2b3140));
        g.fillRoundedRectangle (t, 4.0f);
        const auto r = range();
        const float a = xFor (r.lo), z = xFor (r.hi);
        g.setColour (style::sapphire);
        g.fillRoundedRectangle (a, t.getY(), z - a, t.getHeight(), 4.0f);
        for (float x : { a, z })
        {
            juce::Path handle;
            handle.addRoundedRectangle (juce::Rectangle<float> (11.0f, 36.0f).withCentre ({ x, t.getCentreY() }), 4.0f);
            style::glowStroke (g, handle, 2.0f);
            g.setColour (style::sapphireLight);
            g.fillPath (handle);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        mode = 0;
        if (! track().expanded (14.0f, 18.0f).contains (e.position))
            return;
        start = range();
        downX = e.position.x;
        const float a = xFor (start.lo), z = xFor (start.hi);
        if (std::abs (e.position.x - a) <= 12.0f)      mode = 1;
        else if (std::abs (e.position.x - z) <= 12.0f) mode = 2;
        else if (e.position.x > a && e.position.x < z) mode = 3;
        if (mode & 1) lowAttach.beginGesture();
        if (mode & 2) highAttach.beginGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float ratio = std::pow (2.0f, dah::kMinRangeOctaves);
        const float f = fFor (e.position.x);
        if (mode == 1) lowAttach.setValueAsPartOfGesture (juce::jlimit (20.0f, start.hi / ratio, f));
        if (mode == 2) highAttach.setValueAsPartOfGesture (juce::jlimit (start.lo * ratio, 20000.0f, f));
        if (mode == 3)                                  // desplazar sin cambiar la anchura
        {
            const float k = juce::jlimit (20.0f / start.lo, 20000.0f / start.hi, f / fFor (downX));
            lowAttach.setValueAsPartOfGesture (start.lo * k);
            highAttach.setValueAsPartOfGesture (start.hi * k);
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (mode & 1) lowAttach.endGesture();
        if (mode & 2) highAttach.endGesture();
        mode = 0;
    }

private:
    dah::Range range() const
    {
        return dah::effectiveRange (*proc.apvts.getRawParameterValue (ids::fmin),
                                    *proc.apvts.getRawParameterValue (ids::fmax), proc.displaySampleRate());
    }
    juce::Rectangle<float> track() const { return { 146.0f, 48.0f, getWidth() - 292.0f, 9.0f }; }
    float xFor (float f) const { return track().getX() + track().getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
    float fFor (float x) const { return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - track().getX()) / track().getWidth())); }

    void typed (juce::Label& label, bool low)
    {
        const auto t = label.getText();
        float v = t.retainCharacters ("0123456789.,").replaceCharacter (',', '.').getFloatValue();
        if (t.containsIgnoreCase ("k") || v < 20.0f) v *= 1000.0f;
        if (v >= 20.0f)
        {
            const auto r = range();
            const float ratio = std::pow (2.0f, dah::kMinRangeOctaves);
            if (low) lowAttach.setValueAsCompleteGesture (juce::jlimit (20.0f, r.hi / ratio, v));
            else     highAttach.setValueAsCompleteGesture (juce::jlimit (r.lo * ratio, 20000.0f, v));
        }
        refresh();
    }

    DrowzyProcessor& proc;
    juce::Label lowText, highText;
    juce::TextButton zoneButtons[5];
    juce::ParameterAttachment lowAttach, highAttach;
    dah::Range start { 20, 20000 };
    float downX = 0.0f;
    int mode = 0;
};
