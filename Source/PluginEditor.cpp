#include "PluginEditor.h"

using namespace style;

namespace
{
juce::Path polygon (std::initializer_list<juce::Point<float>> pts, float radius)
{
    juce::Path p;
    bool first = true;
    for (auto pt : pts)
    {
        if (first) p.startNewSubPath (pt); else p.lineTo (pt);
        first = false;
    }
    p.closeSubPath();
    return p.createPathWithRoundedCorners (radius);
}

juce::Path polyline (std::initializer_list<juce::Point<float>> pts)
{
    juce::Path p;
    bool first = true;
    for (auto pt : pts)
    {
        if (first) p.startNewSubPath (pt); else p.lineTo (pt);
        first = false;
    }
    return p.createPathWithRoundedCorners (16.0f);
}

void metal (juce::Graphics& g, const juce::Path& shape, juce::Colour top, juce::Colour bottom)
{
    const auto b = shape.getBounds();
    g.setGradientFill ({ top, b.getX(), b.getY(), bottom, b.getX() + b.getWidth() * 0.25f, b.getBottom(), false });
    g.fillPath (shape);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (shape);
    juce::Random rng (41);                       // cepillado fijo
    for (float y = b.getY(); y < b.getBottom(); y += 1.0f)
    {
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (rng.nextFloat() * 0.07f));
        const float x = b.getX() + rng.nextFloat() * b.getWidth() * 0.4f;
        g.fillRect (x - 80.0f, y, b.getWidth() * (0.5f + rng.nextFloat()), 1.0f);
    }
}
}

void DrowzyEditor::Chassis::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff10131b));

    const auto body = polygon ({ { 70, 6 }, { 1030, 6 }, { 1094, 56 }, { 1095, 448 }, { 1026, 514 }, { 74, 514 }, { 5, 448 }, { 6, 58 } }, 30.0f);
    metal (g, body, juce::Colour (0xffdfe3e9), juce::Colour (0xff7d8592));
    g.setColour (juce::Colour (0xff353b47));
    g.strokePath (body, juce::PathStrokeType (3.0f));

    // paneles laterales elevados
    for (bool right : { false, true })
    {
        auto mx = [right] (float x) { return right ? 1100.0f - x : x; };
        const auto side = polygon ({ { mx (66), 16 }, { mx (206), 20 }, { mx (206), 340 }, { mx (192), 506 }, { mx (78), 506 }, { mx (15), 444 }, { mx (16), 64 } }, 20.0f);
        metal (g, side, juce::Colour (0xffd2d7df), juce::Colour (0xff939aa6));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.strokePath (side, juce::PathStrokeType (1.4f));
        glowStroke (g, polyline ({ { mx (24), 112 }, { mx (26), 74 }, { mx (72), 24 }, { mx (108), 17 } }), 5.0f);
        glowStroke (g, polyline ({ { mx (20), 214 }, { mx (20), 372 } }), 5.0f);
        glowStroke (g, polyline ({ { mx (19), 420 }, { mx (24), 448 }, { mx (72), 498 }, { mx (112), 500 } }), 5.0f);
    }

    // pantalla y panel de frecuencias
    for (auto r : { juce::Rectangle<float> (210, 26, 680, 312), juce::Rectangle<float> (242, 342, 616, 114) })
    {
        g.setColour (juce::Colour (0xff4a515e));
        g.fillRoundedRectangle (r.expanded (5.0f), 22.0f);
        g.setColour (glass);
        g.fillRoundedRectangle (r, 18.0f);
        g.setColour (juce::Colour (0xff2b3650));
        g.drawRoundedRectangle (r, 18.0f, 1.2f);
    }

    // placa inferior del fabricante
    const auto plate = polygon ({ { 366, 462 }, { 736, 462 }, { 764, 494 }, { 752, 508 }, { 348, 508 }, { 336, 494 } }, 8.0f);
    g.setColour (ink);
    g.fillPath (plate);
    glowStroke (g, polyline ({ { 424, 466 }, { 380, 468 }, { 354, 500 }, { 394, 501 } }), 3.5f);
    glowStroke (g, polyline ({ { 676, 466 }, { 720, 468 }, { 746, 500 }, { 706, 501 } }), 3.5f);
    auto maker = lettering ("DROWZY THE PRODUCER", 11.0f, 4.6f);
    const auto mb = maker.getBounds();
    maker.applyTransform (juce::AffineTransform::translation (550.0f - mb.getCentreX(), 485.0f - mb.getCentreY()));
    g.setColour (silver);
    g.strokePath (maker, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Drowzy JG (recorte de la referencia aprobada)
    const auto window = polygon ({ { 16, 364 }, { 112, 354 }, { 232, 362 }, { 232, 452 }, { 206, 508 }, { 92, 508 }, { 16, 436 } }, 12.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (window);
        g.setColour (ink);
        g.fillRect (15, 354, 222, 157);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (mascot, juce::Rectangle<float> (15.0f, 354.0f, 221.3f, 161.2f));
    }
    g.setColour (juce::Colour (0xff353b47));
    g.strokePath (window, juce::PathStrokeType (2.0f));

    // rótulos laterales
    auto title = [&g] (const char* text, int cx, int y, float size)
    {
        g.setColour (ink);
        g.setFont (font (size));
        g.drawText (u (text), cx - 100, y, 200, 20, juce::Justification::centred);
    };
    title ("ENFOQUE", 116, 50, 20.0f);
    title ("SUAVIZADO DE BORDES", 114, 214, 15.0f);
    title ("INTENSIDAD", 984, 50, 20.0f);
    title ("OVERSAMPLING", 992, 270, 17.0f);

    g.setColour (ink);                           // iconos
    g.drawEllipse (108.0f, 29.0f, 16.0f, 16.0f, 2.0f);
    g.fillEllipse (114.0f, 35.0f, 4.0f, 4.0f);
    g.fillRect (115, 25, 2, 7); g.fillRect (115, 42, 2, 7); g.fillRect (104, 36, 7, 2); g.fillRect (121, 36, 7, 2);
    for (auto [x, h] : { std::pair { 972, 10 }, { 978, 18 }, { 984, 13 }, { 990, 20 } })
        g.fillRect (x, 46 - h, 4, h);
}

void DrowzyEditor::Header::paint (juce::Graphics& g)
{
    g.fillAll (glass);
    auto title = lettering ("DROWZY", 23.0f, 6.5f);
    title.applyTransform (juce::AffineTransform::translation (16.0f, 9.0f));
    g.setColour (juce::Colours::white);
    g.strokePath (title, juce::PathStrokeType (5.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (silver);
    g.setFont (font (15.0f).withExtraKerningFactor (0.3f));
    g.drawText ("ANTI-HARSH", 13, 37, 140, 16, juce::Justification::left);

    auto readout = [&g] (int x, const juce::String& value, const char* caption)
    {
        g.setColour (juce::Colour (0xff33425f));
        g.fillRect (x, 8, 1, 38);
        g.setColour (silver);
        g.setFont (font (22.0f));
        g.drawText (value, x + 12, 6, 92, 24, juce::Justification::left);
        g.setColour (muted);
        g.setFont (font (13.0f, false));
        g.drawText (u (caption), x + 12, 29, 100, 16, juce::Justification::left);
    };
    const float red = frame.maxReductionDb;
    readout (392, (red > 0.05f ? "-" : "") + juce::String (red, 1) + " dB", "Máx. reducción");
    readout (506, (frame.inOutDb > 0.05f ? "+" : "") + juce::String (std::abs (frame.inOutDb) < 0.05f ? 0.0f : frame.inOutDb, 1) + " dB", "Salida − entrada");

    // medidor de actividad: reducción máxima actual respecto al techo
    for (int i = 0; i < 4; ++i)
    {
        const bool lit = red > 0.2f + i * 3.0f;
        g.setColour (lit ? sapphire : juce::Colour (0xff1d2942));
        g.fillRoundedRectangle (628.0f + i * 9.0f, 40.0f - (i + 1) * 7.0f, 6.0f, (i + 1) * 7.0f, 2.0f);
    }
}

DrowzyEditor::DrowzyEditor (DrowzyProcessor& p)
    : AudioProcessorEditor (p), proc (p), analyzer (p), strip (p)
{
    setLookAndFeel (&look);
    chassis.mascot = juce::ImageCache::getFromMemory (BinaryData::mascot_png, BinaryData::mascot_pngSize);
    chassis.setBufferedToImage (true);
    chassis.setOpaque (true);
    header.setOpaque (true);

    addAndMakeVisible (content);
    content.setBounds (0, 0, baseW, baseH);
    content.addAndMakeVisible (chassis);
    chassis.setBounds (content.getLocalBounds());
    for (juce::Component* c : std::initializer_list<juce::Component*> { &header, &analyzer, &strip, &focus, &smooth, &intensity, &oversampling, &deltaButton, &undoButton })
        content.addAndMakeVisible (c);

    header.setBounds (220, 36, 660, 56);
    analyzer.setBounds (220, 94, 660, 236);
    strip.setBounds (242, 342, 616, 114);
    focus.setBounds (56, 72, 120, 134);
    smooth.setBounds (62, 236, 104, 116);
    intensity.setBounds (924, 72, 120, 134);
    oversampling.setBounds (928, 296, 128, 44);
    deltaButton.setBounds (382, 48, 112, 26);
    undoButton.setBounds (500, 48, 86, 26);

    deltaButton.setButtonText (u ("Escuchar Δ"));
    deltaButton.setClickingTogglesState (true);
    deltaButton.setTooltip (u ("Oye solo lo que el plugin está quitando"));
    deltaButton.onClick = [this] { proc.delta = deltaButton.getToggleState(); };
    undoButton.setButtonText ("Deshacer");
    undoButton.setTooltip (u ("Deshace el último cambio en las bandas (Ctrl+Z)"));
    undoButton.onClick = [this] { analyzer.undo(); };
    analyzer.setHelpText (u ("Doble clic crea una banda. Arrastra para mover. Clic derecho elimina o excluye. Alt+clic desactiva."));

    oversampling.addItemList ({ "1x", "2x", "4x", "8x", "16x", "32x" }, 1);
    using Slider = juce::AudioProcessorValueTreeState::SliderAttachment;
    focusA = std::make_unique<Slider> (proc.apvts, ids::focus, focus);
    smoothA = std::make_unique<Slider> (proc.apvts, ids::smooth, smooth);
    intensityA = std::make_unique<Slider> (proc.apvts, ids::intensity, intensity);
    osA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, ids::oversampling, oversampling);
    for (auto* k : { &focus, &smooth, &intensity })
    {
        k->setDoubleClickReturnValue (true, 50.0);
    }

    sendLookAndFeelChange();                     // aplica los colores a las cajas de valor
    for (auto* k : { &focus, &smooth, &intensity })
        k->updateText();

    const float scale = proc.uiScale.load();
    setResizable (true, true);
    setResizeLimits (baseW * 3 / 4, baseH * 3 / 4, baseW * 3 / 2, baseH * 3 / 2);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (baseW) / baseH);
    setSize (juce::roundToInt (baseW * scale), juce::roundToInt (baseH * scale));
    startTimerHz (30);
}

DrowzyEditor::~DrowzyEditor()
{
    stopTimer();
    proc.delta = false;                          // nunca dejar la escucha Δ activa sin verla
    setLookAndFeel (nullptr);
}

void DrowzyEditor::resized()
{
    const float scale = static_cast<float> (getWidth()) / baseW;
    content.setTransform (juce::AffineTransform::scale (scale));
    proc.uiScale = scale;
}

void DrowzyEditor::refresh()
{
    if (proc.pullAnalyzer (latest))
    {
        analyzer.setFrame (latest);
        header.frame = latest;
        header.repaint();
    }
    else
        analyzer.repaint();
    strip.refresh();
}
