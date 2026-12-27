#pragma once
// Sobremuestreo real por etapas 2x con FIR de media banda y fase lineal (hasta 32x).
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace dah
{
class Halfband
{
public:
    // length = 4m+3; la etapa retrasa (length-1)/2 muestras de su frecuencia de entrada en subida + bajada.
    void prepare (int length)
    {
        const double pi = 3.14159265358979323846;
        const double beta = 10.06;                      // Kaiser, ~100 dB
        const int centre = (length - 1) / 2;            // impar
        m = (centre - 1) / 2;
        auto i0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 60; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        taps.clear();
        double acc = 0.0;
        for (int n = 0; n < length; n += 2)             // solo los coeficientes no nulos fuera del centro
        {
            const double d = n - centre;
            const double r = d / centre;
            const double w = i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0 (beta);
            const double h = 0.5 * std::sin (pi * d / 2.0) / (pi * d / 2.0) * w;
            taps.push_back (static_cast<float> (h));
            acc += h;
        }
        for (auto& t : taps)                            // ganancia unitaria exacta en continua
            t = static_cast<float> (t * 0.5 / acc);
        size = static_cast<int> (taps.size());
        histA.assign (static_cast<size_t> (2 * size), 0.0f);
        histB.assign (static_cast<size_t> (m + 2), 0.0f);
        posA = posB = 0;
    }

    int delay() const noexcept { return 2 * m + 1; }

    void reset() noexcept
    {
        std::fill (histA.begin(), histA.end(), 0.0f);
        std::fill (histB.begin(), histB.end(), 0.0f);
        posA = posB = 0;
    }

    // 1 muestra -> 2 muestras
    void up (float x, float* out) noexcept
    {
        push (x);
        out[0] = 2.0f * convolve();
        out[1] = histA[static_cast<size_t> (posA + m)];  // rama del coeficiente central
    }

    // 2 muestras -> 1 muestra
    float down (const float* in) noexcept
    {
        push (in[0]);
        const int len = static_cast<int> (histB.size());
        posB = (posB + 1) % len;
        histB[static_cast<size_t> (posB)] = in[1];
        const float centre = histB[static_cast<size_t> ((posB + len - (m + 1)) % len)];
        return convolve() + 0.5f * centre;
    }

private:
    void push (float x) noexcept
    {
        posA = (posA == 0 ? size : posA) - 1;
        histA[static_cast<size_t> (posA)] = histA[static_cast<size_t> (posA + size)] = x;
    }

    float convolve() const noexcept
    {
        const float* h = histA.data() + posA;
        float s = 0.0f;
        for (int i = 0; i < size; ++i)
            s += taps[static_cast<size_t> (i)] * h[i];
        return s;
    }

    std::vector<float> taps, histA, histB;
    int size = 0, m = 0, posA = 0, posB = 0;
};

// Cadena completa de un canal: subida Nx, relleno de alineación y bajada.
class Oversampler
{
public:
    void prepare (int factor)
    {
        M = factor;
        stages = 0;
        while ((1 << stages) < factor) ++stages;
        static const int lengths[5] = { 139, 27, 19, 15, 15 };
        ups.assign (static_cast<size_t> (stages), {});
        downs.assign (static_cast<size_t> (stages), {});
        int total = 0;                                   // retardo en muestras de alta frecuencia
        for (int s = 0; s < stages; ++s)
        {
            ups[static_cast<size_t> (s)].prepare (lengths[s]);
            downs[static_cast<size_t> (s)].prepare (lengths[s]);
            total += ups[static_cast<size_t> (s)].delay() * (M >> s);
        }
        const int pad = (M - total % M) % M;
        padLine.assign (static_cast<size_t> (pad), 0.0f);
        latency = (total + pad) / M;                     // muestras de la frecuencia base, entero
        scratch.assign (static_cast<size_t> (2 * M), 0.0f);
        padPos = 0;
    }

    int latencySamples() const noexcept { return latency; }

    void reset() noexcept
    {
        for (auto& s : ups) s.reset();
        for (auto& s : downs) s.reset();
        std::fill (padLine.begin(), padLine.end(), 0.0f);
        padPos = 0;
    }

    void up (float x, float* out) noexcept              // escribe M muestras
    {
        out[0] = x;
        int n = 1;
        for (int s = 0; s < stages; ++s, n *= 2)
        {
            for (int i = 0; i < n; ++i)
                ups[static_cast<size_t> (s)].up (out[i], scratch.data() + 2 * i);
            std::copy (scratch.begin(), scratch.begin() + 2 * n, out);
        }
    }

    float down (float* block) noexcept                  // consume M muestras (modifica el bloque)
    {
        if (! padLine.empty())
            for (int i = 0; i < M; ++i)
            {
                std::swap (block[i], padLine[static_cast<size_t> (padPos)]);
                padPos = (padPos + 1) % static_cast<int> (padLine.size());
            }
        for (int s = stages - 1, n = M / 2; s >= 0; --s, n /= 2)
            for (int i = 0; i < n; ++i)
                block[i] = downs[static_cast<size_t> (s)].down (block + 2 * i);
        return block[0];
    }

private:
    int M = 1, stages = 0, latency = 0, padPos = 0;
    std::vector<Halfband> ups, downs;
    std::vector<float> padLine, scratch;
};
} // namespace dah
