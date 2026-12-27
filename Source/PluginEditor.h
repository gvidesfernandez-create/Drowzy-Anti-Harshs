#pragma once
#include "PluginProcessor.h"
#include "ui/Analyzer.h"
#include "ui/RangeStrip.h"
#include "ui/Style.h"

class DrowzyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseW = 1100, baseH = 520;

    explicit DrowzyEditor (DrowzyProcessor&);
    ~DrowzyEditor() override;
    void resized() override;
    void refresh();                              // también lo usa la prueba de captura
    Analyzer& analyzerView()                     { return analyzer; }

private:
    struct Chassis : juce::Component { void paint (juce::Graphics&) override; juce::Image mascot; };
    struct Header : juce::Component { void paint (juce::Graphics&) override; dah::AnalyzerFrame frame; };

    void timerCallback() override                { refresh(); }

    DrowzyProcessor& proc;
    style::Look look;
    juce::Component content;
    Chassis chassis;
    Header header;
    Analyzer analyzer;
    RangeStrip strip;
    style::Knob focus, smooth, intensity;
    juce::ComboBox oversampling;
    juce::TextButton deltaButton, undoButton;
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> focusA, smoothA, intensityA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osA;
    dah::AnalyzerFrame latest;
};
