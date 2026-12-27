#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace dah
{
int Engine::frameSizeFor (double sampleRate) noexcept
{
    if (sampleRate <= 50000.0)  return 2048;
    if (sampleRate <= 100000.0) return 4096;
    if (sampleRate <= 200000.0) return 8192;
    return 16384;
}

Engine::Engine (double sampleRate, int osFactor, int numCh, bool fadeIn)
    : sr (sampleRate), M (osFactor), channels (numCh), N (frameSizeFor (sampleRate)),
      H (N / 4), Nhi (N * osFactor), fade (fadeIn)
{
    const double pi = 3.14159265358979323846;
    for (int c = 0; c < channels; ++c)
    {
        auto x = std::make_unique<Channel>();
        x->os.prepare (M);
        x->baseIn.assign (static_cast<size_t> (N), 0.0f);
        x->hiIn.assign (static_cast<size_t> (Nhi), 0.0f);
        x->hiOut.assign (static_cast<size_t> (Nhi), 0.0f);
        x->block.assign (static_cast<size_t> (M), 0.0f);
        latency = N + x->os.latencySamples();
        x->dry.assign (static_cast<size_t> (latency), 0.0f);
        ch.push_back (std::move (x));
    }
    det.prepare (sr, N, H);
    baseFft.prepare (N);
    hiFft.prepare (Nhi);
    baseTime.resize (N); baseSpec.resize (N);
    hiTime.resize (Nhi); hiSpec.resize (Nhi); hiOutTime.resize (Nhi);
    baseWindow.resize (static_cast<size_t> (N));
    hiWindow.resize (static_cast<size_t> (Nhi));
    for (int i = 0; i < N; ++i)
        baseWindow[static_cast<size_t> (i)] = static_cast<float> (0.5 - 0.5 * std::cos (2.0 * pi * i / N));
    for (int i = 0; i < Nhi; ++i)
        hiWindow[static_cast<size_t> (i)] = static_cast<float> (std::sin (pi * i / Nhi));   // raíz de Hann
    power.assign (static_cast<size_t> (N / 2 + 1), 0.0f);
    deltaStep = static_cast<float> (1.0 / (0.01 * sr));
    levelCoeff = static_cast<float> (std::exp (-1.0 / (0.3 * sr)));
}

void Engine::reset() noexcept
{
    for (auto& x : ch)
    {
        std::fill (x->baseIn.begin(), x->baseIn.end(), 0.0f);
        std::fill (x->dry.begin(), x->dry.end(), 0.0f);
        std::fill (x->hiIn.begin(), x->hiIn.end(), 0.0f);
        std::fill (x->hiOut.begin(), x->hiOut.end(), 0.0f);
        x->os.reset();
    }
    det.reset();
    basePos = hiPos = dryPos = hopCount = 0;
    samplesSinceReset = 0;
    deltaMix = bypassMix = inPow = outPow = 0.0f;
    frame = {};
}

bool Engine::process (float* const* audio, int numSamples, const Params& p, const BandSet& bands) noexcept
{
    bool fresh = false;
    const float deltaTarget = p.delta ? 1.0f : 0.0f;
    const float bypassTarget = p.bypass ? 1.0f : 0.0f;
    const int fadeLength = static_cast<int> (0.01 * sr);

    for (int n = 0; n < numSamples; ++n)
    {
        deltaMix = deltaTarget > deltaMix ? std::min (deltaTarget, deltaMix + deltaStep)
                                          : std::max (deltaTarget, deltaMix - deltaStep);
        bypassMix = bypassTarget > bypassMix ? std::min (bypassTarget, bypassMix + deltaStep)
                                             : std::max (bypassTarget, bypassMix - deltaStep);
        float ramp = 1.0f;
        if (fade && samplesSinceReset < latency + fadeLength)
            ramp = std::clamp (float (samplesSinceReset - latency) / float (fadeLength), 0.0f, 1.0f);
        ++samplesSinceReset;

        float in2 = 0.0f, out2 = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            Channel& x = *ch[static_cast<size_t> (c)];
            float in = audio[c][n];
            if (! std::isfinite (in) || std::abs (in) > 1.0e6f)
                in = 0.0f;

            x.baseIn[static_cast<size_t> (basePos)] = in;
            x.os.up (in, x.hiIn.data() + hiPos);

            // leer salida ya completa
            std::copy (x.hiOut.begin() + hiPos, x.hiOut.begin() + hiPos + M, x.block.begin());
            std::fill (x.hiOut.begin() + hiPos, x.hiOut.begin() + hiPos + M, 0.0f);
            const float wet = x.os.down (x.block.data()) * ramp;

            const float dry = x.dry[static_cast<size_t> (dryPos)];
            x.dry[static_cast<size_t> (dryPos)] = in;

            const float out = wet + deltaMix * ((dry - wet) - wet);
            audio[c][n] = out + bypassMix * (dry - out);
            in2 += dry * dry;
            out2 += wet * wet;
        }
        inPow  = levelCoeff * inPow  + (1.0f - levelCoeff) * in2 / float (channels);
        outPow = levelCoeff * outPow + (1.0f - levelCoeff) * out2 / float (channels);

        basePos = (basePos + 1) % N;
        hiPos = (hiPos + M) % Nhi;
        dryPos = (dryPos + 1) % latency;

        if (++hopCount == H)
        {
            hopCount = 0;
            processFrame (p, bands);
            fresh = true;
        }
    }
    if (fresh)
        publishFrame();
    return fresh;
}

void Engine::processFrame (const Params& p, const BandSet& bands) noexcept
{
    // Detector: estéreo enlazado (máximo por bin) para no desplazar la imagen
    std::fill (power.begin(), power.end(), 0.0f);
    const float norm = (4.0f / N) * (4.0f / N);
    for (int c = 0; c < channels; ++c)
    {
        const auto& x = *ch[static_cast<size_t> (c)];
        for (int i = 0; i < N; ++i)
            baseTime[i] = x.baseIn[static_cast<size_t> ((basePos + i) % N)] * baseWindow[static_cast<size_t> (i)];
        baseFft.forward (baseTime.data(), baseSpec.data());
        power[0] = std::max (power[0], baseSpec[0] * baseSpec[0] * norm * 0.25f);
        power[static_cast<size_t> (N / 2)] = std::max (power[static_cast<size_t> (N / 2)], baseSpec[1] * baseSpec[1] * norm * 0.25f);
        for (int k = 1; k < N / 2; ++k)
        {
            const float re = baseSpec[2 * k], im = baseSpec[2 * k + 1];
            power[static_cast<size_t> (k)] = std::max (power[static_cast<size_t> (k)], (re * re + im * im) * norm);
        }
    }
    det.process (power.data(), p, bands);

    // Audio: misma resolución en Hz a cualquier factor, así la máscara encaja bin a bin
    const auto& g = det.gains();
    const float scale = 1.0f / (2.0f * Nhi);
    for (auto& xp : ch)
    {
        Channel& x = *xp;
        const int head = Nhi - hiPos;
        for (int i = 0; i < head; ++i)   hiTime[i] = x.hiIn[static_cast<size_t> (hiPos + i)] * hiWindow[static_cast<size_t> (i)];
        for (int i = head; i < Nhi; ++i) hiTime[i] = x.hiIn[static_cast<size_t> (i - head)] * hiWindow[static_cast<size_t> (i)];
        hiFft.forward (hiTime.data(), hiSpec.data());
        hiSpec[0] *= g[0];
        if (M == 1)
            hiSpec[1] *= g[static_cast<size_t> (N / 2)];
        for (int k = 1; k < std::min (N / 2 + 1, Nhi / 2); ++k)
        {
            hiSpec[2 * k]     *= g[static_cast<size_t> (k)];
            hiSpec[2 * k + 1] *= g[static_cast<size_t> (k)];
        }
        hiFft.inverse (hiSpec.data(), hiOutTime.data());
        for (int i = 0; i < head; ++i)   x.hiOut[static_cast<size_t> (hiPos + i)] += hiOutTime[i] * hiWindow[static_cast<size_t> (i)] * scale;
        for (int i = head; i < Nhi; ++i) x.hiOut[static_cast<size_t> (i - head)]  += hiOutTime[i] * hiWindow[static_cast<size_t> (i)] * scale;
    }
}

void Engine::publishFrame() noexcept
{
    const float binHz = static_cast<float> (sr / N);
    const int K = det.numBins();
    const auto& red = det.reductionDb();
    const float step = std::pow (kMaxHz / kMinHz, 0.5f / kNumColumns);
    float maxRed = 0.0f;
    for (int col = 0; col < kNumColumns; ++col)
    {
        const float f = columnHz (col);
        int a = static_cast<int> (std::ceil (f / step / binHz));
        int b = static_cast<int> (std::floor (f * step / binHz));
        if (b < a)
            a = b = static_cast<int> (std::lround (f / binHz));
        a = std::clamp (a, 0, K - 1);
        b = std::clamp (b, a, K - 1);
        float pw = 0.0f, r = 0.0f;
        for (int k = a; k <= b; ++k)
        {
            pw = std::max (pw, power[static_cast<size_t> (k)]);
            r = std::max (r, red[static_cast<size_t> (k)]);
        }
        const float exact = std::clamp (f / binHz, 0.0f, float (K - 1));
        if (f * (step - 1.0f / step) < binHz)        // columna más estrecha que un bin: interpolar
        {
            const int i0 = static_cast<int> (exact), i1 = std::min (i0 + 1, K - 1);
            const float t = exact - float (i0);
            pw = power[static_cast<size_t> (i0)] * (1.0f - t) + power[static_cast<size_t> (i1)] * t;
            r = red[static_cast<size_t> (i0)] * (1.0f - t) + red[static_cast<size_t> (i1)] * t;
        }
        const bool audible = f < sr * 0.5;
        frame.spectrumDb[col] = audible ? 10.0f * std::log10 (pw + 1.0e-12f) : -120.0f;
        frame.reductionDb[col] = audible ? r : 0.0f;
        maxRed = std::max (maxRed, frame.reductionDb[col]);
    }
    if (bypassMix >= 1.0f)                          // en bypass no se aplica nada: no mostrarlo
    {
        std::fill (std::begin (frame.reductionDb), std::end (frame.reductionDb), 0.0f);
        maxRed = 0.0f;
    }
    frame.maxReductionDb = maxRed;
    frame.inputDb = 10.0f * std::log10 (inPow + 1.0e-12f);
    frame.inOutDb = bypassMix < 1.0f && inPow > 1.0e-9f ? 10.0f * std::log10 ((outPow + 1.0e-12f) / (inPow + 1.0e-12f)) : 0.0f;
}
} // namespace dah
