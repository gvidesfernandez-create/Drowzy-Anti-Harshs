#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String hzText (float hz, int)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz"
                         : juce::String (juce::roundToInt (hz)) + " Hz";
}

float hzFromText (const juce::String& t)
{
    const float v = t.retainCharacters ("0123456789.,").replaceCharacter (',', '.').getFloatValue();
    return t.containsIgnoreCase ("k") || v < 20.0f ? v * 1000.0f : v;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout DrowzyProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = [] (const char* id, const juce::String& name)
    {
        return std::make_unique<Float> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                        juce::AudioParameterFloatAttributes()
                                            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + "%"; })
                                            .withValueFromStringFunction ([] (const juce::String& t) { return t.replaceCharacter (',', '.').getFloatValue(); }));
    };
    auto frequency = [] (const char* id, const juce::String& name, float initial)
    {
        juce::NormalisableRange<float> range (dah::kMinHz, dah::kMaxHz,
            [] (float a, float b, float n) { return a * std::pow (b / a, n); },
            [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
            [] (float a, float b, float v) { return juce::jlimit (a, b, v); });
        return std::make_unique<Float> (juce::ParameterID { id, 1 }, name, range, initial,
                                        juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzText).withValueFromStringFunction (hzFromText));
    };

    layout.add (percent (ids::focus, "Enfoque"),
                percent (ids::smooth, "Suavizado de bordes"),
                percent (ids::intensity, "Intensidad"),
                frequency (ids::fmin, juce::String::fromUTF8 ("Frecuencia mínima"), 1000.0f),
                frequency (ids::fmax, juce::String::fromUTF8 ("Frecuencia máxima"), 12000.0f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::oversampling, 1 }, "Oversampling",
                juce::StringArray { "1x", "2x", "4x", "8x", "16x", "32x" }, 0,
                juce::AudioParameterChoiceAttributes().withAutomatable (false)));
    return layout;
}

DrowzyProcessor::DrowzyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DrowzyAntiHarsh", createLayout())
{
    focusValue = apvts.getRawParameterValue (ids::focus);
    smoothValue = apvts.getRawParameterValue (ids::smooth);
    intensityValue = apvts.getRawParameterValue (ids::intensity);
    fminValue = apvts.getRawParameterValue (ids::fmin);
    fmaxValue = apvts.getRawParameterValue (ids::fmax);
    osValue = apvts.getRawParameterValue (ids::oversampling);
    apvts.addParameterListener (ids::oversampling, this);
}

DrowzyProcessor::~DrowzyProcessor()
{
    apvts.removeParameterListener (ids::oversampling, this);
    cancelPendingUpdate();
}

int DrowzyProcessor::requestedFactor() const
{
    return 1 << juce::jlimit (0, dah::kNumOsChoices - 1, juce::roundToInt (osValue->load()));
}

// El motor nuevo se construye fuera del hilo de audio; solo el intercambio usa el bloqueo del host.
void DrowzyProcessor::rebuildEngine (bool fadeIn)
{
    const juce::ScopedLock sl (buildLock);
    if (preparedRate <= 0.0)
        return;
    auto fresh = std::make_unique<dah::Engine> (preparedRate, requestedFactor(),
                                                juce::jlimit (1, 2, getTotalNumInputChannels()), fadeIn);
    const int latency = fresh->latencySamples();
    {
        const juce::ScopedLock audio (getCallbackLock());
        engine.swap (fresh);
    }
    setLatencySamples (latency);
}

void DrowzyProcessor::prepareToPlay (double sampleRate, int)
{
    {
        const juce::ScopedLock sl (buildLock);
        preparedRate = sampleRate;
    }
    sampleRateForUi = sampleRate;
    cancelPendingUpdate();
    rebuildEngine (false);
}

void DrowzyProcessor::reset()
{
    const juce::ScopedLock sl (getCallbackLock());
    if (engine != nullptr)
        engine->reset();
}

void DrowzyProcessor::parameterChanged (const juce::String&, float)    { triggerAsyncUpdate(); }

void DrowzyProcessor::handleAsyncUpdate()
{
    const juce::ScopedLock sl (buildLock);
    if (engine != nullptr && engine->osFactor() != requestedFactor())
        rebuildEngine (true);
}

double DrowzyProcessor::getTailLengthSeconds() const
{
    return preparedRate > 0.0 ? getLatencySamples() / preparedRate : 0.0;
}

bool DrowzyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return l.getMainInputChannelSet() == out
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void DrowzyProcessor::run (juce::AudioBuffer<float>& buffer, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    if (engine == nullptr || buffer.getNumChannels() < engine->numChannels())
        return;

    dah::Params p;
    p.focus = focusValue->load() / 100.0f;
    p.smooth = smoothValue->load() / 100.0f;
    p.intensity = intensityValue->load() / 100.0f;
    p.fmin = fminValue->load();
    p.fmax = fmaxValue->load();
    p.delta = delta.load();
    p.bypass = bypassed;

    bandBuffer.update();
    if (engine->process (buffer.getArrayOfWritePointers(), buffer.getNumSamples(), p, bandBuffer.readSlot()))
    {
        frameBuffer.writeSlot() = engine->analyzer();
        frameBuffer.publish();
    }
}

void DrowzyProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)          { run (b, false); }
void DrowzyProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&)  { run (b, true); }

bool DrowzyProcessor::pullAnalyzer (dah::AnalyzerFrame& out)
{
    const juce::ScopedLock sl (frameLock);          // solo entre lectores de interfaz
    if (! frameBuffer.update())
        return false;
    out = frameBuffer.readSlot();
    return true;
}

void DrowzyProcessor::publishBandsLocked()
{
    auto& set = bandBuffer.writeSlot();
    set.count = static_cast<int> (std::min (bands.size(), static_cast<size_t> (dah::kMaxBands)));
    std::copy_n (bands.begin(), set.count, set.bands);
    bandBuffer.publish();
}

std::vector<dah::Band> DrowzyProcessor::getBands() const
{
    const juce::ScopedLock sl (bandLock);
    return bands;
}

std::uint32_t DrowzyProcessor::addBand (dah::Band b)
{
    juce::ScopedLock sl (bandLock);
    const auto same = std::count_if (bands.begin(), bands.end(), [&] (const dah::Band& x) { return x.exclusion == b.exclusion; });
    if (same >= (b.exclusion ? dah::kMaxExclusions : dah::kMaxManualBands))
        return 0;
    b.id = nextId++;
    bands.push_back (b);
    publishBandsLocked();
    markStateChanged();
    return b.id;
}

void DrowzyProcessor::updateBand (const dah::Band& b)
{
    const juce::ScopedLock sl (bandLock);
    for (auto& x : bands)
        if (x.id == b.id)
            x = b;
    publishBandsLocked();
    markStateChanged();
}

void DrowzyProcessor::removeBand (std::uint32_t id)
{
    const juce::ScopedLock sl (bandLock);
    std::erase_if (bands, [id] (const dah::Band& x) { return x.id == id; });
    publishBandsLocked();
    markStateChanged();
}

void DrowzyProcessor::pushUndo()
{
    const juce::ScopedLock sl (bandLock);
    history.push_back (bands);
    if (history.size() > 50)
        history.erase (history.begin());
}

bool DrowzyProcessor::undo()
{
    const juce::ScopedLock sl (bandLock);
    if (history.empty())
        return false;
    bands = history.back();
    history.pop_back();
    publishBandsLocked();
    markStateChanged();
    return true;
}

void DrowzyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("BANDS"), nullptr);
    juce::ValueTree list ("BANDS");
    for (const auto& b : getBands())
        list.appendChild (juce::ValueTree ("BAND", { { "id", static_cast<int> (b.id) }, { "lo", b.lo }, { "hi", b.hi },
                                                     { "active", b.active }, { "exclusion", b.exclusion } }), nullptr);
    state.appendChild (list, nullptr);
    state.setProperty ("stateVersion", 1, nullptr);
    state.setProperty ("uiScale", uiScale.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void DrowzyProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    uiScale = juce::jlimit (0.75f, 1.5f, static_cast<float> (state.getProperty ("uiScale", 1.0f)));

    std::vector<dah::Band> loaded;
    std::uint32_t top = 0;
    for (const auto child : state.getChildWithName ("BANDS"))
    {
        dah::Band b;
        b.id = static_cast<std::uint32_t> (static_cast<int> (child["id"]));
        b.lo = juce::jlimit (dah::kMinHz, dah::kMaxHz, static_cast<float> (child["lo"]));
        b.hi = juce::jlimit (b.lo, dah::kMaxHz, static_cast<float> (child["hi"]));
        b.active = static_cast<bool> (child["active"]);
        b.exclusion = static_cast<bool> (child["exclusion"]);
        top = std::max (top, b.id);
        if (loaded.size() < static_cast<size_t> (dah::kMaxBands))
            loaded.push_back (b);
    }
    state.removeChild (state.getChildWithName ("BANDS"), nullptr);
    apvts.replaceState (state);
    {
        const juce::ScopedLock sl (bandLock);
        bands = std::move (loaded);
        history.clear();
        nextId = top + 1;
        publishBandsLocked();
    }
    triggerAsyncUpdate();
}

juce::AudioProcessorEditor* DrowzyProcessor::createEditor()    { return new DrowzyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()       { return new DrowzyProcessor(); }
