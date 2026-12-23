#pragma once
#include "dsp/Dsp.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace gsc
{
struct Pitched { float hz = 0, clarity = 0; };

// El hilo de audio solo copia muestras; el análisis (YIN) se hace en el hilo que pregunta.
class Tuner
{
public:
    static constexpr int Size = 16384;

    void prepare (double sampleRate) { sr = sampleRate; }
    void push (const float* x, int n) noexcept
    {
        auto w = written.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) ring[(size_t) ((w + (unsigned) i) % Size)].store (x[i], std::memory_order_relaxed);
        written.store (w + (unsigned) n, std::memory_order_release);
    }

    Pitched analyse()
    {
        const int dec = std::max (1, (int) std::lround (sr / 24000.0));
        const double rate = sr / dec;
        const int maxLag = (int) (rate / 27.0), window = (int) (rate * 0.045), need = (window + maxLag + 2) * dec;
        if (need >= Size - 2048) return {};
        const auto end = written.load (std::memory_order_acquire);
        if (end < (unsigned) need) return {};

        // Paso bajo suave antes de diezmar: quita armónicos que confunden la búsqueda.
        Biquad lp1, lp2; lp1.lowpass (2200, 0.54, sr); lp2.lowpass (2200, 1.31, sr);
        x.clear();
        double energy = 0;
        for (int i = 0; i < need; ++i)
        {
            const float s = lp2 (lp1 (ring[(size_t) ((end - (unsigned) need + (unsigned) i) % Size)].load (std::memory_order_relaxed)));
            if (i % dec == 0) { x.push_back (s); energy += s * s; }
        }
        if (energy / (double) x.size() < 1.0e-8) return {};        // por debajo de -80 dB no hay nota

        d.assign ((size_t) maxLag + 1, 1.0f);
        double running = 0;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            float sum = 0;
            for (int i = 0; i < window; ++i) { const float e = x[(size_t) i] - x[(size_t) (i + lag)]; sum += e * e; }
            running += sum;
            d[(size_t) lag] = running > 0 ? (float) (sum * lag / running) : 1.0f;
        }
        const int minLag = std::max (2, (int) (rate / 1500.0));
        int best = -1;
        for (int lag = minLag; lag < maxLag; ++lag)
            if (d[(size_t) lag] < 0.12f)
            {
                while (lag + 1 < maxLag && d[(size_t) lag + 1] < d[(size_t) lag]) ++lag;
                best = lag; break;
            }
        if (best < 0)
        {
            best = (int) (std::min_element (d.begin() + minLag, d.end() - 1) - d.begin());
            if (d[(size_t) best] > 0.25f) return {};
        }
        const auto refine = [&] (int at)
        {
            const float a = d[(size_t) at - 1], b = d[(size_t) at], c = d[(size_t) at + 1], den = a - 2 * b + c;
            return at + (std::abs (den) > 1.0e-9f ? std::clamp (0.5 * (a - c) / den, -1.0, 1.0) : 0.0);
        };
        const float clarity = 1.0f - d[(size_t) best];
        double lag = refine (best);
        // En notas agudas el periodo ocupa pocas muestras: se mide sobre varios periodos y se divide.
        for (int k = 2; k <= 16 && lag * k < std::min (420.0, maxLag - 3.0); k *= 2)
        {
            int at = (int) std::lround (lag * k);
            for (int j = at - 1; j <= at + 1; ++j) if (d[(size_t) j] < d[(size_t) at]) at = j;
            if (d[(size_t) at] > 0.3f) break;
            lag = refine (at) / k;
        }
        return { (float) (rate / lag), clarity };
    }

private:
    double sr = 48000;
    std::array<std::atomic<float>, Size> ring {};
    std::atomic<unsigned> written { 0 };
    std::vector<float> x, d;
};
} // namespace gsc
