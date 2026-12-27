// Pruebas numéricas del motor. No sustituyen la escucha.
#include "../Source/dsp/Engine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace dah;
static int failures = 0;
static const double pi = 3.14159265358979323846;

static void check (bool ok, const std::string& name, double value, const char* unit)
{
    std::printf ("[%s] %-62s %10.3f %s\n", ok ? " OK " : "FALLA", name.c_str(), value, unit);
    if (! ok) ++failures;
}

static std::vector<float> noise (int n, float amp, unsigned seed = 1)
{
    std::mt19937 g (seed);
    std::normal_distribution<float> d (0.0f, amp);
    std::vector<float> v (static_cast<size_t> (n));
    for (auto& x : v) x = d (g);
    return v;
}

// filtro de Kellet: ruido rosa aproximado
static std::vector<float> pink (int n)
{
    auto w = noise (n, 0.08f, 7);
    float b0 = 0, b1 = 0, b2 = 0;
    for (auto& x : w)
    {
        b0 = 0.99765f * b0 + x * 0.0990460f;
        b1 = 0.96300f * b1 + x * 0.2965164f;
        b2 = 0.57000f * b2 + x * 1.0526913f;
        x = (b0 + b1 + b2 + x * 0.1848f) * 0.25f;
    }
    return w;
}

static void peakFilter (std::vector<float>& v, double sr, double f0, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0), w = 2 * pi * f0 / sr, al = std::sin (w) / (2 * q);
    const double a0 = 1 + al / A;
    const double b0 = (1 + al * A) / a0, b1 = -2 * std::cos (w) / a0, b2 = (1 - al * A) / a0, a1 = b1, a2 = (1 - al / A) / a0;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (auto& s : v)
    {
        const double y = b0 * s + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = s; y2 = y1; y1 = y; s = static_cast<float> (y);
    }
}

static std::vector<float> run (Engine& e, std::vector<float> in, const Params& p, const BandSet& b, int block = 512,
                               std::vector<float>* meanReduction = nullptr)
{
    std::vector<float> acc (static_cast<size_t> (e.detector().numBins()), 0.0f);
    int frames = 0;
    for (size_t pos = 0; pos < in.size(); pos += static_cast<size_t> (block))
    {
        const int n = static_cast<int> (std::min (in.size() - pos, static_cast<size_t> (block)));
        float* ptr[1] = { in.data() + pos };
        if (e.process (ptr, n, p, b) && pos > in.size() / 3)
        {
            for (size_t k = 0; k < acc.size(); ++k) acc[k] += e.detector().reductionDb()[k];
            ++frames;
        }
    }
    if (meanReduction != nullptr)
    {
        for (auto& a : acc) a /= static_cast<float> (std::max (frames, 1));
        *meanReduction = acc;
    }
    return in;
}

static double errorDb (const std::vector<float>& out, const std::vector<float>& in, int latency)
{
    double peak = 1e-20;
    for (size_t i = static_cast<size_t> (latency) + 4000; i < out.size(); ++i)
        peak = std::max (peak, std::abs (double (out[i]) - in[i - static_cast<size_t> (latency)]));
    return 20 * std::log10 (peak);
}

int main()
{
    const double sr = 48000.0;
    Params p;
    BandSet none;
    const int len = 48000 * 3;

    // 1. Nulo con Intensidad 0
    {
        Params z = p; z.intensity = 0.0f;
        auto in = noise (len, 0.2f);
        Engine e (sr, 1, 1);
        check (e.latencySamples() == 2048, "Latencia a 1x y 48 kHz", e.latencySamples(), "muestras");
        const double err = errorDb (run (e, in, z, none), in, e.latencySamples());
        check (err < -110.0, "Nulo a 1x, Intensidad 0 (error de pico)", err, "dBFS");
    }

    // 2. Oversampling: latencia alineada y error de paso con señal de banda limitada
    for (int M : { 2, 4, 8, 16, 32 })
    {
        Params z = p; z.intensity = 0.0f;
        std::vector<float> in (static_cast<size_t> (len / 2));
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = float (0.2 * std::sin (2 * pi * 997 * i / sr) + 0.2 * std::sin (2 * pi * 9013 * i / sr) + 0.2 * std::sin (2 * pi * 18000 * i / sr));
        Engine e (sr, M, 1);
        const double err = errorDb (run (e, in, z, none), in, e.latencySamples());
        check (err < -70.0, "Paso a " + std::to_string (M) + "x, latencia " + std::to_string (e.latencySamples()) + " (error de pico)", err, "dBFS");
    }

    // 3. Ruido rosa sin resonancias
    const float binHz = float (sr / 2048);
    auto meanIn = [&] (const std::vector<float>& r, float lo, float hi)
    {
        double s = 0; int n = 0;
        for (size_t k = 0; k < r.size(); ++k)
            if (k * binHz >= lo && k * binHz <= hi) { s += r[k]; ++n; }
        return s / std::max (n, 1);
    };
    {
        Engine e (sr, 1, 1);
        std::vector<float> red;
        run (e, pink (len), p, none, 512, &red);
        const double m = meanIn (red, 1000, 12000);
        check (m < 1.0, "Ruido rosa 50/50: reducción media en 1-12 kHz", m, "dB");
    }

    // 4. Resonancia de +12 dB en ruido rosa
    for (double f0 : { 2500.0, 4000.0, 8000.0 })
    {
        auto in = pink (len);
        peakFilter (in, sr, f0, 10.0, 12.0);
        Params q = p; q.intensity = 0.7f;
        Engine e (sr, 1, 1);
        std::vector<float> red;
        run (e, in, q, none, 512, &red);
        size_t best = 0;
        for (size_t k = 0; k < red.size(); ++k)
            if (red[k] > red[best]) best = k;
        const double off = std::abs (std::log2 (best * binHz / f0));
        check (off < 1.0 / 12.0, "Resonancia " + std::to_string (int (f0)) + " Hz: error del centro", off * 12.0, "semitonos");
        check (red[best] > 2.0f, "Resonancia " + std::to_string (int (f0)) + " Hz: reducción media en el pico", red[best], "dB");
    }

    // 5. Rango, exclusión y banda manual
    {
        auto in = pink (len);
        peakFilter (in, sr, 4000, 10.0, 12.0);
        Params q = p; q.intensity = 1.0f; q.focus = 1.0f;
        Engine e (sr, 1, 1);
        std::vector<float> red;
        run (e, in, q, none, 512, &red);
        double outside = 0;
        for (size_t k = 0; k < red.size(); ++k)
            if (k * binHz < 1000 || k * binHz > 12000) outside = std::max (outside, double (red[k]));
        check (outside == 0.0, "Fuera del rango: reducción máxima", outside, "dB");

        BandSet ex; ex.count = 1; ex.bands[0] = { 1, 3000.0f, 5000.0f, true, true };
        Engine e2 (sr, 1, 1);
        run (e2, in, q, ex, 512, &red);
        double inside = 0;
        for (size_t k = 0; k < red.size(); ++k)
            if (k * binHz >= 3000 && k * binHz <= 5000) inside = std::max (inside, double (red[k]));
        check (inside == 0.0, "Dentro de una exclusión: reducción máxima", inside, "dB");

        // resonancia suave: el automático apenas la toca, la banda manual sí
        auto soft = pink (len);
        peakFilter (soft, sr, 7000, 8.0, 5.0);
        BandSet man; man.count = 1; man.bands[0] = { 2, 6000.0f, 8000.0f, true, false };
        std::vector<float> a, b;
        Engine e3 (sr, 1, 1), e4 (sr, 1, 1);
        run (e3, soft, p, none, 512, &a);
        run (e4, soft, p, man, 512, &b);
        const double extra = meanIn (b, 6700, 7300) - meanIn (a, 6700, 7300);
        check (extra > 0.5, "Banda manual 6-8 kHz, resonancia suave: reducción extra", extra, "dB");

        Params top = p; top.focus = 1.0f;
        Engine e5 (sr, 1, 1), e6 (sr, 1, 1);
        run (e5, soft, top, none, 512, &a);
        run (e6, soft, top, man, 512, &b);
        const double extraTop = meanIn (b, 6700, 7300) - meanIn (a, 6700, 7300);
        check (extraTop > 0.1, "Banda manual con Enfoque 100 %: sigue teniendo efecto", extraTop, "dB");
    }

    // 6. El resultado no depende del tamaño de bloque
    {
        auto in = pink (len / 2);
        Engine a (sr, 4, 1), b (sr, 4, 1), c (sr, 4, 1);
        const auto x = run (a, in, p, none, 1), y = run (b, in, p, none, 64), z = run (c, in, p, none, 4096);
        double diff = 0;
        for (size_t i = 0; i < x.size(); ++i)
            diff = std::max (diff, std::max (std::abs (double (x[i]) - y[i]), std::abs (double (x[i]) - z[i])));
        check (diff == 0.0, "Bloques de 1, 64 y 4096: diferencia máxima", diff, "");
    }

    // 7. Robustez: NaN/infinito, silencio, extremos y frecuencias de muestreo
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        Engine e (rate, 2, 2);
        Params q = p; q.intensity = 1.0f; q.focus = 1.0f; q.smooth = 0.0f; q.fmin = 20.0f; q.fmax = 20000.0f;
        auto l = noise (32768, 0.5f), r = noise (32768, 0.5f, 3);
        l[100] = std::nanf (""); r[200] = INFINITY;
        for (size_t i = 10000; i < 20000; ++i) l[i] = r[i] = 0.0f;
        bool finite = true;
        for (int pos = 0; pos + 256 <= 32768; pos += 256)
        {
            float* ptr[2] = { l.data() + pos, r.data() + pos };
            q.smooth = (pos / 256) % 2 ? 1.0f : 0.0f;
            e.process (ptr, 256, q, none);
        }
        for (size_t i = 0; i < l.size(); ++i) finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        check (finite, "Sin NaN ni infinitos a " + std::to_string (int (rate)) + " Hz", e.latencySamples(), "muestras de latencia");
    }

    // 8. Delta = entrada retrasada - salida
    {
        auto in = pink (len / 2);
        peakFilter (in, sr, 4000, 10.0, 12.0);
        Params d = p; d.delta = true; d.intensity = 1.0f;
        Params w = d; w.delta = false;
        Engine a (sr, 1, 1), b (sr, 1, 1);
        const auto wet = run (a, in, w, none), delta = run (b, in, d, none);
        double diff = 0;
        for (size_t i = 6000; i < in.size(); ++i)
            diff = std::max (diff, std::abs (double (wet[i]) + delta[i] - in[i - 2048]));
        check (diff < 1e-5, "Delta + procesado = original", diff, "");
    }

    // Informativo: un tono puro es un pico máximo y se atenúa
    for (float amount : { 0.5f, 1.0f })
    {
        std::vector<float> tone (static_cast<size_t> (len / 2));
        for (size_t i = 0; i < tone.size(); ++i) tone[i] = float (0.25 * std::sin (2 * pi * 3000 * i / sr));
        Params t = p; t.intensity = amount;
        Engine e (sr, 1, 1);
        const auto out = run (e, tone, t, none);
        double a2 = 0, b2 = 0;
        for (size_t i = out.size() / 2; i < out.size(); ++i) { a2 += double (tone[i]) * tone[i]; b2 += double (out[i]) * out[i]; }
        std::printf ("[INFO] Tono puro de 3 kHz, Intensidad %3.0f %%: cambio de nivel %6.2f dB\n", amount * 100.0f, 10 * std::log10 (b2 / a2));
    }

    // 9. CPU en esta máquina (estéreo, 48 kHz). Informativo, no es un aprobado.
    std::printf ("\nCPU medida en esta máquina, estéreo 48 kHz, bloque de 64 (1,33 ms de plazo):\n");
    for (int M : { 1, 2, 4, 8, 16, 32 })
    {
        Engine e (sr, M, 2);
        auto l = pink (48000 * 4), r = pink (48000 * 4);
        double total = 0, worst = 0;
        for (size_t pos = 0; pos + 64 <= l.size(); pos += 64)
        {
            float* ptr[2] = { l.data() + pos, r.data() + pos };
            const auto t0 = std::chrono::steady_clock::now();
            e.process (ptr, 64, p, none);
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            total += s; worst = std::max (worst, s);
        }
        std::printf ("  %2dx: %5.1f %% de un núcleo, peor bloque %6.2f ms, latencia %d muestras\n",
                     M, 100.0 * total / 4.0, worst * 1000.0, e.latencySamples());
    }

    std::printf ("\n%s (%d fallos)\n", failures == 0 ? "TODO OK" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
