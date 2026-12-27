#pragma once
#include "../PluginProcessor.h"
#include "Style.h"

// Analizador editable. Dibuja exclusivamente datos que vienen del motor.
class Analyzer : public juce::Component
{
public:
    explicit Analyzer (DrowzyProcessor&);
    void setFrame (const dah::AnalyzerFrame&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void undo();

private:
    struct Region { float lo, hi, peakHz, depth; };
    enum class Drag { none, move, left, right, autoPending };

    float xFor (float f) const;
    float fFor (float x) const;
    float zeroY() const                  { return getHeight() * 0.27f; }
    float dbToPx() const                 { return getHeight() * 0.50f / dah::kMaxReductionDb; }
    std::vector<Region> regions() const;
    const Region* regionAt (juce::Point<float>, const std::vector<Region>&) const;
    std::vector<dah::Band> bandsAt (float x) const;
    bool find (std::uint32_t id, dah::Band&) const;
    std::uint32_t createBand (float lo, float hi, bool exclusion);
    void deleteSelected();
    static void limit (dah::Band&);

    DrowzyProcessor& proc;
    dah::AnalyzerFrame frame;
    float bars[96] {};
    std::uint32_t selected = 0, cycleFrom = 0;
    Drag drag = Drag::none;
    dah::Band dragStart;
    Region pending {};
    float downX = 0.0f;
    bool moved = false, undoPushed = false;
    juce::uint32 lastWheel = 0;
};
