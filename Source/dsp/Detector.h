#pragma once
// Analiza un espectro y produce la curva de reducción (dB, >= 0) por bin.
#include "Config.h"
#include <vector>

namespace dah
{
class Detector
{
public:
    void prepare (double sampleRate, int fftSize, int hopSize);
    void reset() noexcept;

    // power: potencia por bin (estéreo enlazado), 0 dB = seno a fondo de escala
    void process (const float* power, const Params&, const BandSet&) noexcept;

    int numBins() const noexcept                       { return K; }
    const std::vector<float>& reductionDb() const noexcept { return smoothed; }
    const std::vector<float>& gains() const noexcept       { return gain; }

private:
    void buildSparse (const std::vector<float>& src) noexcept;
    float rangeMax (int a, int b) const noexcept;       // inclusive
    void boxBlur (std::vector<float>& v, float halfRatio) noexcept;

    double sr = 48000.0, hopSec = 0.01;
    int N = 2048, K = 1025, levels = 1;
    float slowEnergy = 0.0f;
    bool primed = false;

    std::vector<float> avgPower, spec, env, base, clipped, target, temp, smoothed, gain, weight, gate, manual;
    std::vector<double> prefix;
    std::vector<float> sparse;
    std::vector<int> peaks, log2Table;
};
} // namespace dah
