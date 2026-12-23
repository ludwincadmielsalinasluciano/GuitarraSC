#pragma once
#include "Dsp.h"
#include <juce_dsp/juce_dsp.h>

namespace gsc
{
// Convolución por particiones sin latencia: los primeros 64 coeficientes se aplican de forma directa
// y el resto con FFT, un bloque por adelantado.
class Convolver
{
public:
    static constexpr int B = 64, N = 2 * B, Bins = B + 1;

    void load (const float* ir, int length)
    {
        head.fill (0.0f);
        for (int i = 0; i < std::min (B, length); ++i) head[(size_t) (B - 1 - i)] = ir[i];
        parts = std::max (0, (length - B + B - 1) / B);
        spectra.assign ((size_t) (parts * Bins * 2), 0.0f);
        history.assign ((size_t) (std::max (parts, 1) * Bins * 2), 0.0f);
        for (int p = 0; p < parts; ++p)
        {
            std::array<float, 2 * N> t {};
            for (int i = 0; i < B && B * (p + 1) + i < length; ++i) t[(size_t) i] = ir[B * (p + 1) + i];
            fft.performRealOnlyForwardTransform (t.data(), true);
            std::copy_n (t.data(), Bins * 2, spectra.data() + p * Bins * 2);
        }
        reset();
    }

    void reset() noexcept
    {
        std::fill (history.begin(), history.end(), 0.0f);
        line.fill (0.0f); block.fill (0.0f); tail.fill (0.0f);
        pos = 0; newest = 0;
    }

    void process (const float* in, float* out, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float x = in[i];
            line[(size_t) pos] = line[(size_t) (pos + B)] = x;
            // line[pos+1 .. pos+B] son las últimas B muestras, de la más antigua a la más nueva.
            const float* s = line.data() + pos + 1;
            float y = 0.0f;
            for (int k = 0; k < B; ++k) y += s[k] * head[(size_t) k];
            block[(size_t) (B + pos)] = x;
            out[i] = y + tail[(size_t) pos];
            if (++pos == B) { pos = 0; nextTail(); }
        }
    }

private:
    void nextTail() noexcept
    {
        if (parts > 0)
        {
            newest = (newest + parts - 1) % parts;
            std::array<float, 2 * N> t {};
            std::copy_n (block.data(), N, t.data());
            fft.performRealOnlyForwardTransform (t.data(), true);
            std::copy_n (t.data(), Bins * 2, history.data() + newest * Bins * 2);

            alignas (32) std::array<float, 2 * N> acc {};
            for (int p = 0; p < parts; ++p)
            {
                const float* x = history.data() + ((newest + p) % parts) * Bins * 2;
                const float* h = spectra.data() + p * Bins * 2;
                for (int k = 0; k < Bins * 2; k += 2)
                {
                    acc[(size_t) k]     += x[k] * h[k] - x[k + 1] * h[k + 1];
                    acc[(size_t) k + 1] += x[k] * h[k + 1] + x[k + 1] * h[k];
                }
            }
            fft.performRealOnlyInverseTransform (acc.data());
            std::copy_n (acc.data() + B, B, tail.data());
        }
        std::copy_n (block.data() + B, B, block.data());
    }

    juce::dsp::FFT fft { 7 };
    int parts = 0, pos = 0, newest = 0;
    std::array<float, B> head {}, tail {};
    std::array<float, 2 * B + 1> line {};
    std::array<float, N> block {};
    std::vector<float> spectra, history;
};

// Cambia la frecuencia de muestreo de una respuesta de cabina con un sinc enventanado. Solo fuera del audio.
inline std::vector<float> resampleOffline (const std::vector<float>& in, double from, double to)
{
    if (std::abs (from - to) < 0.5 || in.empty()) return in;
    const double ratio = to / from, cut = std::min (1.0, ratio);
    const int half = (int) std::ceil (24.0 / cut);
    std::vector<float> out ((size_t) std::max (1.0, std::ceil ((double) in.size() * ratio)));
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double centre = (double) i / ratio;
        const int c = (int) std::floor (centre);
        double sum = 0;
        for (int k = c - half; k <= c + half; ++k)
        {
            if (k < 0 || k >= (int) in.size()) continue;
            const double d = centre - k, x = kPi * d * cut;
            const double sinc = std::abs (x) < 1e-9 ? 1.0 : std::sin (x) / x;
            const double win = 0.5 + 0.5 * std::cos (kPi * d / (half + 1));
            sum += in[(size_t) k] * sinc * win * cut;
        }
        out[i] = (float) (sum / ratio);   // conserva la ganancia de la respuesta, no la de la señal
    }
    return out;
}
} // namespace gsc
