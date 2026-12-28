#pragma once
// Recortes con antialias. Cada uno devuelve la media de su curva entre la muestra anterior y la actual (antiderivada de primer orden,
// Parker y otros, DAFx-16): junto con el sobremuestreo x4, los espejos digitales quedan muy por debajo de la nota.
#include "Dsp.h"
#include <juce_dsp/juce_dsp.h>

namespace gsc
{
class Oversampled4
{
public:
    void prepare (int maxBlock)
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlock);
    }
    void reset() noexcept { if (os) os->reset(); }
    template <class Fn>
    void run (float* x, int n, Fn&& fn) noexcept
    {
        juce::dsp::AudioBlock<float> io (&x, 1, (size_t) n);
        auto up = os->processSamplesUp (juce::dsp::AudioBlock<const float> (io));
        fn (up.getChannelPointer (0), (int) up.getNumSamples());
        os->processSamplesDown (io);
    }
private:
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

// x / √(1 + x²). Su antiderivada permite una forma cerrada sin divisiones peligrosas.
struct SoftClip
{
    double x1 = 0, r1 = 1;
    void reset() noexcept { x1 = 0; r1 = 1; }
    float operator() (double x) noexcept { const double r = std::sqrt (1 + x * x), y = (x + x1) / (r + r1); x1 = x; r1 = r; return (float) y; }
    static float at (float x) noexcept { return x / std::sqrt (1 + x * x); }
};

// Recta hasta 1 − w, esquina redonda y techo en 1. Con w pequeño es un diodo de silicio; con w grande, uno de germanio.
struct Knee
{
    static double f (double a, double w) noexcept { if (a <= 1 - w) return a; if (a >= 1 + w) return 1; const double d = a - (1 - w); return a - d * d / (4 * w); }
    static double F (double a, double w) noexcept
    {
        if (a <= 1 - w) return 0.5 * a * a;
        if (a < 1 + w) { const double d = a - (1 - w); return 0.5 * a * a - d * d * d / (12 * w); }
        const double b = 1 + w; return 0.5 * b * b - w * w * (2.0 / 3.0) + (a - b);
    }
};
// `n` es el techo de la mitad negativa: distinto de 1 da armónicos pares.
struct KneeClip
{
    double x1 = 0, F1 = 0;
    void reset() noexcept { x1 = F1 = 0; }
    static double value (double x, double w, double n) noexcept { return x >= 0 ? Knee::f (x, w) : -n * Knee::f (-x / n, w); }
    float operator() (double x, double w, double n = 1) noexcept
    {
        const double G = x >= 0 ? Knee::F (x, w) : n * n * Knee::F (-x / n, w), d = x - x1, y = std::abs (d) < 1.0e-6 ? value (0.5 * (x + x1), w, n) : (G - F1) / d;
        x1 = x; F1 = G; return (float) y;
    }
};
// Triodo: arriba la rejilla conduce y corta pronto; abajo la válvula se cierra poco a poco.
struct TubeClip
{
    double x1 = 0, F1 = 0;
    static constexpr double w = 0.72, q = 1.35;
    void reset() noexcept { x1 = F1 = 0; }
    static double f (double x) noexcept { return x >= 0 ? Knee::f (x, w) : x / std::sqrt (1 + x * x / (q * q)); }
    static double F (double x) noexcept { return x >= 0 ? Knee::F (x, w) : q * q * (std::sqrt (1 + x * x / (q * q)) - 1); }
    float operator() (double x) noexcept
    {
        const double G = F (x), d = x - x1, y = std::abs (d) < 1.0e-6 ? f (0.5 * (x + x1)) : (G - F1) / d;
        x1 = x; F1 = G; return (float) y;
    }
};
// |x|, para las octavas de los fuzz.
struct Rectifier
{
    double x1 = 0, F1 = 0;
    void reset() noexcept { x1 = F1 = 0; }
    float operator() (double x) noexcept { const double G = 0.5 * x * std::abs (x), d = x - x1, y = std::abs (d) < 1.0e-6 ? std::abs (0.5 * (x + x1)) : (G - F1) / d; x1 = x; F1 = G; return (float) y; }
};

struct Band { float hz, q, db; };       // hz = 0: sin usar
} // namespace gsc
