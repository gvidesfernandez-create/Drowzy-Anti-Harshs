// Pruebas del plugin completo: estado, latencia, Oversampling, bypass y captura de la interfaz.
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <random>

static int failures = 0;
static void check (bool ok, const char* name)
{
    std::printf ("[%s] %s\n", ok ? " OK " : "FALLA", name);
    if (! ok) ++failures;
}

static void setParam (DrowzyProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

// ruido rosa con varias resonancias, para ver actividad real
static void feed (DrowzyProcessor& p, int blocks, int channels = 2)
{
    static std::mt19937 rng (5);
    std::normal_distribution<float> d (0.0f, 0.06f);
    static float b0 = 0, b1 = 0, b2 = 0;
    static double phase[4] = {};
    const double freqs[4] = { 1850.0, 3200.0, 5600.0, 9300.0 };
    const float amps[4] = { 0.022f, 0.03f, 0.022f, 0.012f };
    juce::AudioBuffer<float> buffer (channels, 512);
    juce::MidiBuffer midi;
    for (int n = 0; n < blocks; ++n)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float w = d (rng);
            b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
            float x = (b0 + b1 + b2 + w * 0.1848f) * 0.5f;
            for (int k = 0; k < 4; ++k)
            {
                x += amps[k] * static_cast<float> (std::sin (phase[k]));
                phase[k] += juce::MathConstants<double>::twoPi * freqs[k] / 48000.0;
            }
            for (int c = 0; c < channels; ++c)
                buffer.setSample (c, i, x);
        }
        p.processBlock (buffer, midi);
    }
}

// Gestos de ratón sintéticos sobre el analizador
static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down,
                               juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier, int clicks = 1, bool dragged = false)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, clicks, dragged };
}

static void gestureTests()
{
    DrowzyProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    DrowzyEditor editor (p);
    auto& a = editor.analyzerView();
    auto x = [&a] (float f) { return 8.0f + (a.getWidth() - 16.0f) * std::log (f / 20.0f) / std::log (1000.0f); };
    const float y = a.getHeight() * 0.27f;
    auto drag = [&a] (juce::Point<float> from, juce::Point<float> to)
    {
        a.mouseDown (mouse (a, from, from));
        a.mouseDrag (mouse (a, to, from, juce::ModifierKeys::leftButtonModifier, 1, true));
        a.mouseUp (mouse (a, to, from));
    };

    const juce::Point<float> empty (x (3000.0f), y + 60.0f);
    a.mouseDown (mouse (a, empty, empty, juce::ModifierKeys::leftButtonModifier, 2));
    a.mouseDoubleClick (mouse (a, empty, empty, juce::ModifierKeys::leftButtonModifier, 2));
    a.mouseUp (mouse (a, empty, empty));
    auto bands = p.getBands();
    check (bands.size() == 1 && bands[0].lo < 3000.0f && bands[0].hi > 3000.0f, "doble clic crea una banda");
    if (bands.size() != 1) return;

    const auto first = bands[0];
    drag (empty, { x (4500.0f), empty.y });
    bands = p.getBands();
    check (std::abs (bands[0].lo / first.lo - 1.5f) < 0.02f && std::abs (bands[0].hi / bands[0].lo - first.hi / first.lo) < 0.01f,
           "arrastrar mueve sin cambiar la anchura");

    const auto moved = bands[0];
    drag ({ x (moved.hi), y }, { x (8000.0f), y });
    bands = p.getBands();
    check (std::abs (bands[0].hi - 8000.0f) < 100.0f && bands[0].lo == moved.lo, "arrastrar un extremo cambia la anchura");

    const juce::Point<float> body (x (5000.0f), y + 60.0f);
    a.mouseDown (mouse (a, body, body, juce::ModifierKeys (juce::ModifierKeys::altModifier | juce::ModifierKeys::leftButtonModifier)));
    a.mouseUp (mouse (a, body, body));
    check (! p.getBands()[0].active, "Alt+clic desactiva");

    a.mouseDown (mouse (a, body, body, juce::ModifierKeys::rightButtonModifier));
    check (p.getBands().empty(), "clic derecho elimina");
    a.undo();
    check (p.getBands().size() == 1, "Deshacer recupera la banda");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    DrowzyProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    check (p.getLatencySamples() == 2048, "latencia informada a 1x");

    check (! p.apvts.getParameter (ids::oversampling)->isAutomatable(), "Oversampling no automatizable");

    // cambio de factor: se reconstruye y se informa la latencia nueva
    bool allFactors = true;
    for (int i = 1; i < dah::kNumOsChoices; ++i)
    {
        setParam (p, ids::oversampling, static_cast<float> (i));
        p.applyPendingChanges();
        feed (p, 16);
        allFactors = allFactors && p.getLatencySamples() > 2048 && p.getLatencySamples() < 2200;
    }
    check (allFactors, "latencia actualizada de 2x a 32x");

    // estado: parámetros y bandas
    setParam (p, ids::focus, 72.5f);
    setParam (p, ids::smooth, 64.3f);
    setParam (p, ids::intensity, 79.6f);
    setParam (p, ids::fmin, 1200.0f);
    setParam (p, ids::fmax, 7600.0f);
    setParam (p, ids::oversampling, 3.0f);
    p.applyPendingChanges();
    p.addBand ({ 0, 2600.0f, 3900.0f, true, false });
    p.addBand ({ 0, 6500.0f, 7000.0f, false, true });
    p.uiScale = 1.25f;
    juce::MemoryBlock saved;
    p.getStateInformation (saved);

    DrowzyProcessor q;
    q.setPlayConfigDetails (2, 2, 48000.0, 512);
    q.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    q.prepareToPlay (48000.0, 512);
    const auto bands = q.getBands();
    auto value = [&q] (const char* id) { return q.apvts.getRawParameterValue (id)->load(); };
    check (std::abs (value (ids::focus) - 72.5f) < 0.05f && std::abs (value (ids::smooth) - 64.3f) < 0.05f
           && std::abs (value (ids::intensity) - 79.6f) < 0.05f, "perillas restauradas");
    check (std::abs (value (ids::fmin) - 1200.0f) < 1.0f && std::abs (value (ids::fmax) - 7600.0f) < 5.0f, "rango restaurado");
    check (juce::roundToInt (value (ids::oversampling)) == 3 && q.getLatencySamples() == p.getLatencySamples(), "Oversampling restaurado");
    check (bands.size() == 2 && bands[0].lo == 2600.0f && ! bands[0].exclusion && bands[1].exclusion && ! bands[1].active, "bandas restauradas");
    check (std::abs (q.uiScale.load() - 1.25f) < 0.01f, "tamaño de ventana restaurado");

    // deshacer y límites
    q.pushUndo();
    q.removeBand (bands[0].id);
    check (q.getBands().size() == 1 && q.undo() && q.getBands().size() == 2, "eliminar y deshacer");
    int added = 0;
    while (q.addBand ({ 0, 1000.0f, 1100.0f, true, false }) != 0) ++added;
    check (added == dah::kMaxManualBands - 1, "máximo de 32 bandas manuales");

    // estado corrupto no rompe nada
    const char junk[] = "esto no es un estado";
    q.setStateInformation (junk, sizeof (junk));
    check (q.getBands().size() >= 2, "estado inválido ignorado");

    // automatización rápida, mono y bypass
    bool finite = true;
    for (int i = 0; i < 100; ++i)
    {
        setParam (p, ids::intensity, i % 2 ? 100.0f : 0.0f);
        setParam (p, ids::fmin, i % 3 ? 20.0f : 8000.0f);
        juce::AudioBuffer<float> b (2, 128);
        for (int n = 0; n < 128; ++n) { b.setSample (0, n, std::sin (n * 0.3f)); b.setSample (1, n, std::sin (n * 0.7f)); }
        juce::MidiBuffer m;
        if (i % 10 < 5) p.processBlock (b, m); else p.processBlockBypassed (b, m);
        for (int n = 0; n < 128; ++n) finite = finite && std::isfinite (b.getSample (0, n)) && std::isfinite (b.getSample (1, n));
    }
    check (finite, "automatización y bypass sin NaN");
    {
        DrowzyProcessor mono;
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::mono());
        layout.outputBuses.add (juce::AudioChannelSet::mono());
        const bool ok = mono.setBusesLayout (layout);
        mono.prepareToPlay (44100.0, 512);
        feed (mono, 16, 1);
        check (ok, "mono");
    }

    gestureTests();

    // captura de la interfaz con datos reales del motor
    DrowzyProcessor shot;
    shot.setPlayConfigDetails (2, 2, 48000.0, 512);
    setParam (shot, ids::focus, 72.5f);
    setParam (shot, ids::smooth, 64.3f);
    setParam (shot, ids::intensity, 79.6f);
    setParam (shot, ids::fmin, 1200.0f);
    setParam (shot, ids::fmax, 12000.0f);
    shot.prepareToPlay (48000.0, 512);
    shot.addBand ({ 0, 2700.0f, 3800.0f, true, false });
    shot.addBand ({ 0, 7000.0f, 7800.0f, true, true });
    feed (shot, 200);
    std::unique_ptr<juce::AudioProcessorEditor> editor (shot.createEditor());
    check (editor != nullptr, "editor creado");
    static_cast<DrowzyEditor*> (editor.get())->refresh();
    if (argc > 1)
    {
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.5f);
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        check (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream), "captura guardada");
    }
    editor.reset();

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODO OK" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
