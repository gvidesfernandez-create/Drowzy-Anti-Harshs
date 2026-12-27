#pragma once
// Definición única de rangos, curvas y constantes. La usan el DSP, la interfaz y las pruebas.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dah
{
constexpr float kMinHz = 20.0f;
constexpr float kMaxHz = 20000.0f;
constexpr float kMaxReductionDb = 18.0f;     // techo provisional: validar escuchando
constexpr float kMinRangeOctaves = 1.0f / 3.0f;
constexpr int   kMaxManualBands = 32;
constexpr int   kMaxExclusions  = 32;
constexpr int   kMaxBands = kMaxManualBands + kMaxExclusions;
constexpr int   kNumColumns = 384;           // columnas logarítmicas del analizador
constexpr int   kNumOsChoices = 6;           // 1x, 2x, 4x, 8x, 16x, 32x

struct Band
{
    std::uint32_t id = 0;
    float lo = 1000.0f, hi = 2000.0f;
    bool active = true;
    bool exclusion = false;
};

struct BandSet
{
    Band bands[kMaxBands];
    int count = 0;
};

struct Params
{
    float focus = 0.5f, smooth = 0.5f, intensity = 0.5f;   // 0..1
    float fmin = 1000.0f, fmax = 12000.0f;                 // Hz
    bool delta = false;
    bool bypass = false;
};

struct Range { float lo, hi; };

// Rango que de verdad se procesa. La interfaz dibuja exactamente este resultado.
inline Range effectiveRange (float fmin, float fmax, double sampleRate)
{
    const float top = std::min (kMaxHz, static_cast<float> (sampleRate * 0.49));
    const float ratio = std::pow (2.0f, kMinRangeOctaves);
    float lo = std::clamp (fmin, kMinHz, top / ratio);
    float hi = std::clamp (fmax, lo * ratio, top);
    return { lo, hi };
}

inline float thresholdDb (float focus)        { return 10.0f - 8.0f * std::pow (std::clamp (focus, 0.0f, 1.0f), 0.8f); }
inline float persistenceMs (float focus)      { return 100.0f * std::pow (0.2f, std::clamp (focus, 0.0f, 1.0f)); }
inline float smoothingOctaves (float smooth)  { return (1.0f / 24.0f) * std::pow (12.0f, std::clamp (smooth, 0.0f, 1.0f)); }
inline float ratioFor (float intensity)       { return 1.6f * std::clamp (intensity, 0.0f, 1.0f); }
inline float maxReductionDb (float intensity) { return kMaxReductionDb * std::pow (std::clamp (intensity, 0.0f, 1.0f), 1.5f); }

inline float columnHz (int column)
{
    return kMinHz * std::pow (kMaxHz / kMinHz, (column + 0.5f) / static_cast<float> (kNumColumns));
}
} // namespace dah
