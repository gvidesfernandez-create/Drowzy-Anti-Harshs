#pragma once
// STFT de atenuación con detector a frecuencia base y audio opcionalmente sobremuestreado.
#include "Config.h"
#include "Detector.h"
#include "RealFft.h"
#include "Resampler.h"
#include <memory>
#include <vector>

namespace dah
{
struct AnalyzerFrame
{
    float spectrumDb[kNumColumns] {};
    float reductionDb[kNumColumns] {};
    float maxReductionDb = 0.0f;
    float inOutDb = 0.0f;          // nivel de salida menos nivel de entrada
    float inputDb = -120.0f;
};

class Engine
{
public:
    Engine (double sampleRate, int osFactor, int numChannels, bool fadeIn = false);

    int latencySamples() const noexcept { return latency; }
    int osFactor() const noexcept       { return M; }
    int numChannels() const noexcept    { return channels; }
    int frameSize() const noexcept      { return N; }
    void reset() noexcept;

    // Procesa en el sitio. Devuelve true si hay un cuadro nuevo para el analizador.
    bool process (float* const* audio, int numSamples, const Params&, const BandSet&) noexcept;

    const AnalyzerFrame& analyzer() const noexcept { return frame; }
    const Detector& detector() const noexcept      { return det; }

    static int frameSizeFor (double sampleRate) noexcept;

private:
    struct Channel
    {
        std::vector<float> baseIn, dry, hiIn, hiOut, block;
        Oversampler os;
    };

    void processFrame (const Params&, const BandSet&) noexcept;
    void publishFrame() noexcept;

    double sr;
    int M, channels, N, H, Nhi, latency = 0;
    int basePos = 0, hiPos = 0, dryPos = 0, hopCount = 0;
    bool fade;
    long long samplesSinceReset = 0;
    float bypassMix = 0.0f, deltaMix = 0.0f, deltaStep = 0.0f, inPow = 0.0f, outPow = 0.0f, levelCoeff = 0.0f;

    std::vector<std::unique_ptr<Channel>> ch;
    Detector det;
    RealFft baseFft, hiFft;
    AlignedBuffer baseTime, baseSpec, hiTime, hiSpec, hiOutTime;
    std::vector<float> baseWindow, hiWindow, power;
    AnalyzerFrame frame;
};
} // namespace dah
