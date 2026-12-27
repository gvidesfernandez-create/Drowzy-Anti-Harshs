#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/Engine.h"
#include "dsp/TripleBuffer.h"

namespace ids
{
inline constexpr const char* focus = "focus";
inline constexpr const char* smooth = "smooth";
inline constexpr const char* intensity = "intensity";
inline constexpr const char* fmin = "fmin";
inline constexpr const char* fmax = "fmax";
inline constexpr const char* oversampling = "oversampling";
}

class DrowzyProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::AsyncUpdater
{
public:
    DrowzyProcessor();
    ~DrowzyProcessor() override;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Drowzy Anti-Harsh"; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Bandas: la lista de este lado es la fuente de verdad; el audio recibe copias.
    std::vector<dah::Band> getBands() const;
    std::uint32_t addBand (dah::Band);          // 0 si no quedan huecos
    void updateBand (const dah::Band&);
    void removeBand (std::uint32_t id);
    void pushUndo();
    bool undo();

    bool pullAnalyzer (dah::AnalyzerFrame&);
    double displaySampleRate() const               { return sampleRateForUi.load(); }
    void applyPendingChanges()                     { handleUpdateNowIfNeeded(); }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<bool> delta { false };             // escucha auxiliar: no se guarda
    std::atomic<float> uiScale { 1.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void rebuildEngine (bool fadeIn);
    void publishBandsLocked();
    void markStateChanged()         { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
    void run (juce::AudioBuffer<float>&, bool bypassed);
    int requestedFactor() const;

    std::unique_ptr<dah::Engine> engine;
    juce::CriticalSection buildLock, bandLock, frameLock;
    double preparedRate = 0.0;

    std::vector<dah::Band> bands;
    std::vector<std::vector<dah::Band>> history;
    std::uint32_t nextId = 1;
    dah::TripleBuffer<dah::BandSet> bandBuffer;
    dah::TripleBuffer<dah::AnalyzerFrame> frameBuffer;

    std::atomic<float>* focusValue {};
    std::atomic<float>* smoothValue {};
    std::atomic<float>* intensityValue {};
    std::atomic<float>* fminValue {};
    std::atomic<float>* fmaxValue {};
    std::atomic<float>* osValue {};
    std::atomic<double> sampleRateForUi { 48000.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrowzyProcessor)
};
