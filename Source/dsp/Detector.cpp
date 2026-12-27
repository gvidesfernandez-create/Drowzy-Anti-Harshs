#include "Detector.h"
#include <algorithm>
#include <cmath>

namespace dah
{
namespace
{
inline float raised (float x) noexcept                 // transición suave 0..1
{
    x = std::clamp (x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}
}

void Detector::prepare (double sampleRate, int fftSize, int hopSize)
{
    sr = sampleRate;
    N = fftSize;
    K = N / 2 + 1;
    hopSec = hopSize / sampleRate;
    const auto n = static_cast<size_t> (K);
    for (auto* v : { &avgPower, &spec, &env, &base, &clipped, &target, &temp, &smoothed, &gain, &weight, &gate, &manual })
        v->assign (n, 0.0f);
    prefix.assign (n + 1, 0.0);
    peaks.assign (n + 2, 0);
    log2Table.assign (n + 1, 0);
    for (int i = 2; i <= K; ++i)
        log2Table[static_cast<size_t> (i)] = log2Table[static_cast<size_t> (i / 2)] + 1;
    levels = log2Table[n] + 1;
    sparse.assign (n * static_cast<size_t> (levels), 0.0f);
    reset();
}

void Detector::reset() noexcept
{
    std::fill (avgPower.begin(), avgPower.end(), 0.0f);
    std::fill (smoothed.begin(), smoothed.end(), 0.0f);
    std::fill (gain.begin(), gain.end(), 1.0f);
    slowEnergy = 0.0f;
    primed = false;
}

void Detector::buildSparse (const std::vector<float>& src) noexcept
{
    std::copy (src.begin(), src.end(), sparse.begin());
    for (int l = 1; l < levels; ++l)
    {
        const int half = 1 << (l - 1);
        const float* prev = sparse.data() + static_cast<size_t> ((l - 1) * K);
        float* cur = sparse.data() + static_cast<size_t> (l * K);
        for (int i = 0; i < K; ++i)
            cur[i] = std::max (prev[i], prev[std::min (i + half, K - 1)]);
    }
}

float Detector::rangeMax (int a, int b) const noexcept
{
    a = std::max (a, 0);
    b = std::min (b, K - 1);
    const int l = log2Table[static_cast<size_t> (b - a + 1)];
    const float* row = sparse.data() + static_cast<size_t> (l * K);
    return std::max (row[a], row[b - (1 << l) + 1]);
}

// Media móvil cuyo radio es proporcional a la frecuencia.
void Detector::boxBlur (std::vector<float>& v, float halfRatio) noexcept
{
    prefix[0] = 0.0;
    for (int k = 0; k < K; ++k)
        prefix[static_cast<size_t> (k + 1)] = prefix[static_cast<size_t> (k)] + v[static_cast<size_t> (k)];
    for (int k = 0; k < K; ++k)
    {
        const int r = std::max (1, static_cast<int> (std::lround (k * halfRatio)));
        const int a = std::max (0, k - r), b = std::min (K - 1, k + r);
        v[static_cast<size_t> (k)] = static_cast<float> ((prefix[static_cast<size_t> (b + 1)] - prefix[static_cast<size_t> (a)]) / (b - a + 1));
    }
}

void Detector::process (const float* power, const Params& p, const BandSet& bands) noexcept
{
    const float binHz = static_cast<float> (sr / N);

    // 1. Persistencia: promedio temporal de potencia (Enfoque acorta el tiempo)
    const float alpha = primed ? std::exp (static_cast<float> (-hopSec) / (persistenceMs (p.focus) * 0.001f)) : 0.0f;
    float energy = 0.0f;
    for (int k = 0; k < K; ++k)
    {
        auto& a = avgPower[static_cast<size_t> (k)];
        a = alpha * a + (1.0f - alpha) * power[k];
        if (a < 1.0e-20f) a = 0.0f;
        energy += power[k];
    }

    // 2. Transitorios: salto brusco de energía respecto al promedio lento
    const bool transient = primed && energy > 1.0e-8f && energy > slowEnergy * 8.0f;
    const float slowAlpha = std::exp (static_cast<float> (-hopSec) / 0.2f);
    slowEnergy = slowAlpha * slowEnergy + (1.0f - slowAlpha) * energy;
    primed = true;

    // 3. Espectro en dB con suavizado de 3 bins
    float globalMax = -200.0f;
    for (int k = 0; k < K; ++k)
    {
        const float l = avgPower[static_cast<size_t> (std::max (k - 1, 0))];
        const float c = avgPower[static_cast<size_t> (k)];
        const float r = avgPower[static_cast<size_t> (std::min (k + 1, K - 1))];
        const float v = 10.0f * std::log10 (0.25f * l + 0.5f * c + 0.25f * r + 1.0e-20f);
        spec[static_cast<size_t> (k)] = v;
        globalMax = std::max (globalMax, v);
    }

    // 4. Envolvente de picos: así los valles entre armónicos no inflan el exceso
    buildSparse (spec);
    int count = 0;
    peaks[static_cast<size_t> (count++)] = 0;
    for (int k = 1; k < K - 1; ++k)
    {
        const float v = spec[static_cast<size_t> (k)];
        const int near = std::max (4, k / 20), wide = std::max (24, k / 4);
        if (v >= rangeMax (k - near, k + near) && v > rangeMax (k - wide, k + wide) - 24.0f)
            peaks[static_cast<size_t> (count++)] = k;
    }
    peaks[static_cast<size_t> (count++)] = K - 1;
    const float floorDb = std::max (globalMax - 60.0f, -90.0f);
    for (int i = 0; i + 1 < count; ++i)
    {
        const int a = peaks[static_cast<size_t> (i)], b = peaks[static_cast<size_t> (i + 1)];
        const float va = std::max (spec[static_cast<size_t> (a)], floorDb);
        const float vb = std::max (spec[static_cast<size_t> (b)], floorDb);
        for (int k = a; k <= b; ++k)
            env[static_cast<size_t> (k)] = va + (vb - va) * (b > a ? float (k - a) / float (b - a) : 0.0f);
    }

    // 5. Referencia local: media de una octava, en dos pasadas para que el propio pico no la infle
    auto octaveMean = [this] (const std::vector<float>& src)
    {
        prefix[0] = 0.0;
        for (int k = 0; k < K; ++k)
            prefix[static_cast<size_t> (k + 1)] = prefix[static_cast<size_t> (k)] + src[static_cast<size_t> (k)];
        for (int k = 0; k < K; ++k)
        {
            const int a = std::max (0, std::min (static_cast<int> (k * 0.707f), k - 12));
            const int b = std::min (K - 1, std::max (static_cast<int> (k * 1.414f), k + 12));
            base[static_cast<size_t> (k)] = static_cast<float> ((prefix[static_cast<size_t> (b + 1)] - prefix[static_cast<size_t> (a)]) / (b - a + 1));
        }
    };
    octaveMean (env);
    for (int k = 0; k < K; ++k)
        clipped[static_cast<size_t> (k)] = std::min (env[static_cast<size_t> (k)], base[static_cast<size_t> (k)] + 3.0f);
    octaveMean (clipped);

    // 6. Rango, bandas manuales y exclusiones
    const Range range = effectiveRange (p.fmin, p.fmax, sr);
    const float width = smoothingOctaves (p.smooth);
    const float taper = std::min (width, 0.5f * std::log2 (range.hi / range.lo));
    for (int k = 0; k < K; ++k)
    {
        const float f = std::max (k * binHz, 1.0f);
        const bool inside = f >= range.lo && f <= range.hi;
        float w = inside ? raised (std::log2 (f / range.lo) / taper) * raised (std::log2 (range.hi / f) / taper) : 0.0f;
        float g = inside ? 1.0f : 0.0f;
        float m = 0.0f;
        for (int i = 0; i < bands.count; ++i)
        {
            const Band& b = bands.bands[i];
            if (! b.active)
                continue;
            if (b.exclusion)
            {
                if (f >= b.lo && f <= b.hi) { w = 0.0f; g = 0.0f; }
                else w *= raised ((f < b.lo ? std::log2 (b.lo / f) : std::log2 (f / b.hi)) * 12.0f);
            }
            else if (f >= b.lo && f <= b.hi)
            {
                m = std::max (m, raised (std::min (std::log2 (f / b.lo), std::log2 (b.hi / f)) * 24.0f + 0.25f));
            }
        }
        weight[static_cast<size_t> (k)] = w;
        gate[static_cast<size_t> (k)] = g;
        manual[static_cast<size_t> (k)] = m;
    }

    // 7. Exceso y atenuación objetivo (Intensidad gobierna cantidad y techo)
    const float thr = thresholdDb (p.focus);
    const float thrManual = std::max (thr - 6.0f, thr * 0.35f);   // siempre más sensible, nunca negativo
    const float amax = maxReductionDb (p.intensity);
    const float ratio = ratioFor (p.intensity);
    for (int k = 0; k < K; ++k)
    {
        const float f = std::max (k * binHz, 1.0f);
        const float oct = std::log2 (f / 4000.0f);
        const float tilt = 2.0f * std::exp (-0.5f * oct * oct) - 0.5f;   // énfasis suave 2-8 kHz
        const float t = thr + (thrManual - thr) * manual[static_cast<size_t> (k)];
        const float x = env[static_cast<size_t> (k)] - base[static_cast<size_t> (k)] + tilt - t;
        float r = 0.0f;
        if (amax > 0.0f && x > 0.0f && env[static_cast<size_t> (k)] > -80.0f && gate[static_cast<size_t> (k)] > 0.0f)
            r = amax * (1.0f - std::exp (-ratio * x / amax));
        target[static_cast<size_t> (k)] = transient ? r * 0.5f : r;
    }

    // 8. Suavizado de bordes: dilatar y promediar conserva la profundidad del pico
    const float radiusRatio = std::pow (2.0f, width * 0.5f) - 1.0f;
    buildSparse (target);
    for (int k = 0; k < K; ++k)
    {
        const int r = std::max (2, static_cast<int> (std::lround (k * radiusRatio)));
        temp[static_cast<size_t> (k)] = rangeMax (k - r, k + r);
    }
    boxBlur (temp, radiusRatio * 0.5f);
    boxBlur (temp, radiusRatio * 0.5f);

    // 9. Límites duros y tiempos adaptativos según frecuencia
    for (int k = 0; k < K; ++k)
    {
        const auto i = static_cast<size_t> (k);
        const float goal = std::min (temp[i] * weight[i], amax);
        const float f = std::max (k * binHz, 1.0f);
        const float pos = std::clamp (std::log2 (f / 500.0f) / 3.0f, 0.0f, 1.0f);
        float attack = 0.020f + (0.005f - 0.020f) * pos;
        const float release = 0.200f + (0.060f - 0.200f) * pos;
        if (transient) attack *= 3.0f;
        const float tau = goal > smoothed[i] ? attack : release;
        const float c = std::exp (static_cast<float> (-hopSec) / tau);
        float v = c * smoothed[i] + (1.0f - c) * goal;
        if (gate[i] == 0.0f || v < 1.0e-4f) v = 0.0f;
        smoothed[i] = v;
        gain[i] = std::exp (-0.11512925f * v);
    }
}
} // namespace dah
