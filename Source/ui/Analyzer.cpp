#include "Analyzer.h"

using namespace style;

Analyzer::Analyzer (DrowzyProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    std::fill (std::begin (frame.spectrumDb), std::end (frame.spectrumDb), -120.0f);
    std::fill (std::begin (bars), std::end (bars), -120.0f);
}

float Analyzer::xFor (float f) const { return 8.0f + (getWidth() - 16.0f) * std::log (f / 20.0f) / std::log (1000.0f); }
float Analyzer::fFor (float x) const { return juce::jlimit (20.0f, 20000.0f, 20.0f * std::pow (1000.0f, (x - 8.0f) / (getWidth() - 16.0f))); }

void Analyzer::setFrame (const dah::AnalyzerFrame& f)
{
    frame = f;
    for (int i = 0; i < 96; ++i)
    {
        float v = -120.0f;
        for (int c = i * 4; c < i * 4 + 4; ++c)
            v = juce::jmax (v, f.spectrumDb[c]);
        bars[i] = juce::jmax (v, bars[i] - 2.5f);       // caída visual breve
    }
    repaint();
}

std::vector<Analyzer::Region> Analyzer::regions() const
{
    std::vector<Region> out;
    int start = -1, best = 0;
    for (int c = 0; c <= dah::kNumColumns; ++c)
    {
        const bool on = c < dah::kNumColumns && frame.reductionDb[c] > 1.0f;
        if (on && start < 0) { start = c; best = c; }
        if (on && frame.reductionDb[c] > frame.reductionDb[best]) best = c;
        if (! on && start >= 0)
        {
            out.push_back ({ dah::columnHz (start), dah::columnHz (c - 1), dah::columnHz (best), frame.reductionDb[best] });
            start = -1;
        }
    }
    std::sort (out.begin(), out.end(), [] (const Region& a, const Region& b) { return a.depth > b.depth; });
    if (out.size() > 12) out.resize (12);
    return out;
}

const Analyzer::Region* Analyzer::regionAt (juce::Point<float> p, const std::vector<Region>& rs) const
{
    if (p.y < zeroY() - 10.0f)
        return nullptr;
    for (const auto& r : rs)
        if (p.x >= xFor (r.lo) - 6.0f && p.x <= xFor (r.hi) + 6.0f && p.y <= zeroY() + r.depth * dbToPx() + 14.0f)
            return &r;
    return nullptr;
}

std::vector<dah::Band> Analyzer::bandsAt (float x) const
{
    std::vector<dah::Band> out;
    for (const auto& b : proc.getBands())
        if (x >= xFor (b.lo) - 3.0f && x <= xFor (b.hi) + 3.0f)
            out.push_back (b);
    return out;
}

bool Analyzer::find (std::uint32_t id, dah::Band& out) const
{
    for (const auto& b : proc.getBands())
        if (b.id == id) { out = b; return true; }
    return false;
}

void Analyzer::limit (dah::Band& b)
{
    b.lo = juce::jlimit (20.0f, 18800.0f, b.lo);
    b.hi = juce::jlimit (b.lo * 1.06f, 20000.0f, b.hi);  // anchura mínima ~1 semitono
}

std::uint32_t Analyzer::createBand (float lo, float hi, bool exclusion)
{
    dah::Band b;
    b.lo = lo; b.hi = hi; b.exclusion = exclusion;
    limit (b);
    proc.pushUndo();
    return proc.addBand (b);
}

void Analyzer::deleteSelected()
{
    if (selected == 0) return;
    proc.pushUndo();
    proc.removeBand (selected);
    selected = 0;
    repaint();
}

void Analyzer::undo()
{
    proc.undo();
    selected = 0;
    repaint();
}

bool Analyzer::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelected(); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))   { undo(); return true; }
    return false;
}

void Analyzer::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const auto p = e.position;
    drag = Drag::none;
    moved = undoPushed = false;
    downX = p.x;
    cycleFrom = 0;

    // 1) extremos (zona de agarre de 24 px), primero la banda seleccionada
    auto list = proc.getBands();
    std::stable_partition (list.begin(), list.end(), [this] (const dah::Band& b) { return b.id == selected; });
    const dah::Band* hit = nullptr;
    Drag mode = Drag::none;
    for (const auto& b : list)
    {
        const float dl = std::abs (p.x - xFor (b.lo)), dr = std::abs (p.x - xFor (b.hi));
        if (juce::jmin (dl, dr) <= 12.0f && std::abs (p.y - zeroY()) <= 30.0f)
        {
            hit = &b;
            mode = dl < dr ? Drag::left : Drag::right;
            break;
        }
    }
    // 2) cuerpo de banda; clics sucesivos recorren las solapadas
    const auto under = bandsAt (p.x);
    if (hit == nullptr && ! under.empty())
    {
        hit = &under.back();
        for (const auto& b : under)
            if (b.id == selected) { hit = &b; cycleFrom = b.id; }
        mode = Drag::move;
    }

    if (hit != nullptr)
    {
        selected = hit->id;
        dragStart = *hit;
        if (e.mods.isPopupMenu()) { deleteSelected(); return; }
        if (e.mods.isAltDown())
        {
            auto b = *hit;
            b.active = ! b.active;
            proc.pushUndo();
            proc.updateBand (b);
        }
        else
            drag = mode;
        repaint();
        return;
    }

    // 3) región detectada automáticamente
    const auto rs = regions();
    if (const auto* r = regionAt (p, rs))
    {
        if (e.mods.isPopupMenu())
        {
            selected = createBand (r->lo / 1.03f, r->hi * 1.03f, true);    // exclusión
        }
        else
        {
            pending = *r;
            drag = Drag::autoPending;
            selected = 0;
        }
    }
    else
        selected = 0;
    repaint();
}

void Analyzer::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || (std::abs (e.position.x - downX) < 3.0f && ! moved))
        return;
    moved = true;
    if (drag == Drag::autoPending)                     // arrastrar una región automática la vuelve manual
    {
        const float widen = juce::jmax (1.0f, std::sqrt (1.12f * pending.lo / pending.hi));
        selected = createBand (pending.lo / widen, pending.hi * widen, false);
        if (selected == 0 || ! find (selected, dragStart)) { drag = Drag::none; return; }
        drag = Drag::move;
        undoPushed = true;
    }
    if (! undoPushed) { proc.pushUndo(); undoPushed = true; }
    auto b = dragStart;
    const float ratio = fFor (e.position.x) / fFor (downX);
    if (drag == Drag::move)
    {
        const float k = juce::jlimit (20.0f / b.lo, 20000.0f / b.hi, ratio);
        b.lo *= k; b.hi *= k;
    }
    else if (drag == Drag::left)
        b.lo = juce::jmin (fFor (e.position.x), b.hi / 1.06f);
    else
        b.hi = juce::jmax (fFor (e.position.x), b.lo * 1.06f);
    limit (b);
    proc.updateBand (b);
    repaint();
}

void Analyzer::mouseUp (const juce::MouseEvent& e)
{
    if (! moved && drag == Drag::move && cycleFrom != 0 && e.getNumberOfClicks() == 1)
    {
        const auto under = bandsAt (e.position.x);
        for (size_t i = 0; i < under.size(); ++i)
            if (under[i].id == cycleFrom) { selected = under[(i + 1) % under.size()].id; break; }
        repaint();
    }
    drag = Drag::none;
}

void Analyzer::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! bandsAt (e.position.x).empty())
        return;
    const float f = fFor (e.position.x), half = std::pow (2.0f, 1.0f / 6.0f);
    selected = createBand (f / half, f * half, false);
    repaint();
}

void Analyzer::mouseMove (const juce::MouseEvent& e)
{
    bool edge = false;
    for (const auto& b : proc.getBands())
        if (std::abs (e.position.y - zeroY()) <= 30.0f
            && juce::jmin (std::abs (e.position.x - xFor (b.lo)), std::abs (e.position.x - xFor (b.hi))) <= 12.0f)
            edge = true;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor
                         : bandsAt (e.position.x).empty() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
}

void Analyzer::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    dah::Band b;
    if (selected == 0 || ! find (selected, b) || w.deltaY == 0.0f)
        return;
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastWheel > 600) proc.pushUndo();
    lastWheel = now;
    const float k = std::pow (2.0f, juce::jlimit (-0.15f, 0.15f, w.deltaY * 0.4f));
    b.lo /= k; b.hi *= k;
    if (b.hi < b.lo * 1.06f) return;
    limit (b);
    proc.updateBand (b);
    repaint();
}

void Analyzer::paint (juce::Graphics& g)
{
    const float w = static_cast<float> (getWidth()), h = static_cast<float> (getHeight());
    const float base = h - 20.0f, y0 = zeroY();
    g.fillAll (glass);

    g.setColour (juce::Colour (0xff18233a));
    for (float decade : { 10.0f, 100.0f, 1000.0f, 10000.0f })
        for (int m = 1; m < 10; ++m)
        {
            const float f = decade * m;
            if (f >= 20.0f && f <= 20000.0f)
                g.drawVerticalLine (juce::roundToInt (xFor (f)), 4.0f, base);
        }
    for (float y = y0; y < base; y += 6.0f * dbToPx())
        g.drawHorizontalLine (juce::roundToInt (y), 0.0f, w);

    g.setFont (font (14.0f, false));
    for (auto [f, t] : { std::pair { 20.0f, "20" }, { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" }, { 20000.0f, "20k" } })
    {
        g.setColour (muted);
        g.drawText (t, juce::Rectangle<float> (40, 16).withCentre ({ juce::jlimit (20.0f, w - 20.0f, xFor (f)), h - 9.0f }), juce::Justification::centred);
    }

    // espectro (-90..0 dBFS)
    g.setGradientFill ({ silver.withAlpha (0.92f), 0.0f, h * 0.35f, sapphire.withAlpha (0.22f), 0.0f, base, false });
    const float step = (w - 16.0f) / 96.0f;
    for (int i = 0; i < 96; ++i)
    {
        const float level = juce::jlimit (0.0f, 1.0f, (bars[i] + 90.0f) / 84.0f);
        if (level > 0.0f)
            g.fillRect (8.0f + i * step, base - level * h * 0.62f, step * 0.74f, level * h * 0.62f);
    }

    // fuera del rango de Frecuencias
    const auto range = dah::effectiveRange (*proc.apvts.getRawParameterValue (ids::fmin),
                                            *proc.apvts.getRawParameterValue (ids::fmax), proc.displaySampleRate());
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRect (0.0f, 0.0f, xFor (range.lo), base);
    g.fillRect (xFor (range.hi), 0.0f, w - xFor (range.hi), base);
    g.setColour (sapphire.withAlpha (0.55f));
    g.drawVerticalLine (juce::roundToInt (xFor (range.lo)), 0.0f, base);
    g.drawVerticalLine (juce::roundToInt (xFor (range.hi)), 0.0f, base);

    // bandas manuales y exclusiones
    for (const auto& b : proc.getBands())
    {
        const float a = xFor (b.lo), z = xFor (b.hi);
        const bool sel = b.id == selected;
        const auto colour = b.exclusion ? juce::Colour (0xff9aa3b2) : sapphire;
        const float alpha = b.active && z > xFor (range.lo) && a < xFor (range.hi) ? 1.0f : 0.35f;
        g.setColour (colour.withAlpha ((sel ? 0.24f : 0.12f) * alpha));
        g.fillRect (a, 4.0f, z - a, base - 4.0f);
        if (b.exclusion)
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (juce::Rectangle<float> (a, 4.0f, z - a, base - 4.0f).toNearestInt());
            g.setColour (colour.withAlpha (0.25f * alpha));
            for (float x = a - base; x < z; x += 10.0f)
                g.drawLine (x, base, x + base, 0.0f, 1.0f);
        }
        g.setColour (colour.withAlpha ((sel ? 1.0f : 0.65f) * alpha));
        g.drawVerticalLine (juce::roundToInt (a), 4.0f, base);
        g.drawVerticalLine (juce::roundToInt (z), 4.0f, base);
        g.drawHorizontalLine (juce::roundToInt (y0 - 24.0f), a, z);
        for (float x : { a, z })
        {
            const auto handle = juce::Rectangle<float> (9.0f, 40.0f).withCentre ({ x, y0 });
            g.setColour (colour.withAlpha (alpha));
            g.fillRoundedRectangle (handle, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.8f * alpha));
            g.fillRoundedRectangle (handle.reduced (3.0f, 6.0f), 1.5f);
        }
        if (sel)
        {
            g.setColour (silver);
            g.setFont (font (14.0f));
            const auto label = (b.exclusion ? u ("Exclusión  ") : juce::String()) + hz (b.lo) + u (" – ") + hz (b.hi)
                             + (b.active ? juce::String() : u ("  (desactivada)"));
            g.drawText (label, juce::Rectangle<float> (230.0f, 18.0f).withCentre ({ juce::jlimit (116.0f, w - 116.0f, (a + z) * 0.5f), 13.0f }),
                        juce::Justification::centred);
        }
    }

    if (proc.getBands().empty())
    {
        g.setColour (muted);
        g.setFont (font (14.0f, false));
        g.drawText ("Doble clic para crear una banda", juce::Rectangle<float> (0.0f, 6.0f, w, 18.0f), juce::Justification::centred);
    }

    // reducción real aplicada por el motor
    juce::Path red, line;
    red.startNewSubPath (xFor (dah::columnHz (0)), y0);
    for (int c = 0; c < dah::kNumColumns; ++c)
    {
        const float x = xFor (dah::columnHz (c)), y = y0 + frame.reductionDb[c] * dbToPx();
        red.lineTo (x, y);
        if (c == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    red.lineTo (xFor (dah::columnHz (dah::kNumColumns - 1)), y0);
    red.closeSubPath();
    g.setGradientFill ({ rustLine.withAlpha (0.55f), 0.0f, y0, rust.withAlpha (0.85f), 0.0f, y0 + 12.0f * dbToPx(), false });
    g.fillPath (red);
    glowStroke (g, line, 1.4f, rustLine);

    g.setFont (font (12.0f, false));
    g.setColour (muted.withAlpha (0.9f));
    for (int db : { 6, 12, 18 })
        g.drawText ("-" + juce::String (db), juce::Rectangle<float> (w - 30.0f, y0 + db * dbToPx() - 7.0f, 26.0f, 14.0f), juce::Justification::right);
}
