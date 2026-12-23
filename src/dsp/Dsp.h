#pragma once
// Primitivas de audio sin dependencias de la interfaz. Nada de aquí reserva memoria al procesar.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace gsc
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline float clamp01 (float x) noexcept { return std::clamp (x, 0.0f, 1.0f); }

// Aproximación racional de tanh: continua, monótona y saturada en ±1.
inline float fastTanh (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Rampa lineal de un tramo a otro para que los cambios de ganancia no suenen a escalón.
struct Ramp
{
    float current = 0.0f;
    void snap (float v) noexcept { current = v; }
    template <class Fn>
    void run (float target, int n, Fn&& fn) noexcept
    {
        const float step = (target - current) / (float) n;
        for (int i = 0; i < n; ++i) { current += step; fn (i, current); }
        current = target;
    }
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() noexcept { z1 = z2 = 0; }
    float operator() (float x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    void set (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }

    static double omega (double f, double sr) noexcept { return 2.0 * kPi * std::clamp (f, 1.0, sr * 0.49) / sr; }

    void lowpass (double f, double q, double sr) noexcept
    {
        const double w = omega (f, sr), c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double f, double q, double sr) noexcept
    {
        const double w = omega (f, sr), c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass (double f, double q, double sr) noexcept
    {
        const double w = omega (f, sr), c = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double f, double q, double db, double sr) noexcept
    {
        const double a = std::pow (10.0, db / 40), w = omega (f, sr), c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * a, -2 * c, 1 - al * a, 1 + al / a, -2 * c, 1 - al / a);
    }
    void lowShelf (double f, double db, double sr, double q = 0.707) noexcept
    {
        const double a = std::pow (10.0, db / 40), w = omega (f, sr), c = std::cos (w), al = std::sin (w) / (2 * q),
                     s = 2 * std::sqrt (a) * al;
        set (a * ((a + 1) - (a - 1) * c + s), 2 * a * ((a - 1) - (a + 1) * c), a * ((a + 1) - (a - 1) * c - s),
             (a + 1) + (a - 1) * c + s, -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - s);
    }
    void highShelf (double f, double db, double sr, double q = 0.707) noexcept
    {
        const double a = std::pow (10.0, db / 40), w = omega (f, sr), c = std::cos (w), al = std::sin (w) / (2 * q),
                     s = 2 * std::sqrt (a) * al;
        set (a * ((a + 1) + (a - 1) * c + s), -2 * a * ((a - 1) + (a + 1) * c), a * ((a + 1) + (a - 1) * c - s),
             (a + 1) - (a - 1) * c + s, 2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - s);
    }
    double magnitude (double f, double sr) const noexcept
    {
        const double w = 2 * kPi * f / sr, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = b1 * s1 + b2 * s2, dr = 1 + a1 * c1 + a2 * c2, di = a1 * s1 + a2 * s2;
        return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
    }
};

// Paso bajo de un polo; hp() devuelve la entrada menos la parte grave.
struct OnePole
{
    float a = 1.0f, z = 0.0f;
    void set (double f, double sr) noexcept { a = (float) (1.0 - std::exp (-2.0 * kPi * std::min (f, sr * 0.49) / sr)); }
    void reset() noexcept { z = 0; }
    float lp (float x) noexcept { z += a * (x - z); return z; }
    float hp (float x) noexcept { return x - lp (x); }
};

// Filtro de estado variable (TPT), estable al mover la frecuencia muestra a muestra.
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0, band = 0, low = 0;
    void reset() noexcept { ic1 = ic2 = 0; }
    void set (float f, float q, double sr) noexcept
    {
        g = (float) std::tan (kPi * std::clamp ((double) f, 10.0, sr * 0.45) / sr);
        k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void operator() (float x) noexcept
    {
        const float v3 = x - ic2;
        band = a1 * ic1 + a2 * v3;
        low = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * band - ic1; ic2 = 2 * low - ic2;
    }
};

struct Envelope
{
    float up = 1, down = 1, z = 0;
    static float coef (double ms, double sr) noexcept { return (float) (1.0 - std::exp (-1.0 / (std::max (ms, 0.01) * 0.001 * sr))); }
    void set (double attackMs, double releaseMs, double sr) noexcept { up = coef (attackMs, sr); down = coef (releaseMs, sr); }
    void reset() noexcept { z = 0; }
    float operator() (float x) noexcept { z += (x > z ? up : down) * (x - z); return z; }
};

class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int size = 8;
        while (size < maxSamples + 8) size <<= 1;
        buf.assign ((size_t) size, 0.0f); mask = size - 1; w = 0;
    }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) noexcept { w = (w + 1) & mask; buf[(size_t) w] = x; }
    float at (int d) const noexcept { return buf[(size_t) ((w - d) & mask)]; }   // 0 = última muestra escrita
    float read (float d) const noexcept                                          // Hermite de 4 puntos
    {
        const int i = (int) d; const float f = d - (float) i;
        const float y0 = at (i > 0 ? i - 1 : 0), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    int capacity() const noexcept { return mask; }
private:
    std::vector<float> buf { std::vector<float> (8) };
    int mask = 7, w = 0;
};

struct Lfo
{
    double phase = 0, inc = 0;
    void set (double hz, double sr) noexcept { inc = hz / sr; }
    void advance (int n = 1) noexcept { phase += inc * n; phase -= std::floor (phase); }
    float sine (double offset = 0) const noexcept { return (float) std::sin (2 * kPi * (phase + offset)); }
};

// Control de tonos pasivo FMV (Fender, Marshall, Mesa) discretizado con la transformada bilineal.
// Ecuaciones: Yeh y Smith, "Discretization of the '59 Fender Bassman Tone Stack", DAFx-06.
struct ToneStack
{
    struct Parts { double r1, r2, r3, r4, c1, c2, c3; };
    std::array<double, 4> b { 1, 0, 0, 0 }, a { 1, 0, 0, 0 };
    std::array<double, 3> z {};

    void reset() noexcept { z.fill (0); }
    static void analog (const Parts& p, double t, double m, double l, double (&B)[4], double (&A)[4]) noexcept
    {
        const auto [R1, R2, R3, R4, C1, C2, C3] = p;
        B[0] = 0;
        B[1] = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        B[2] = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
             + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
             + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        const double c = C1 * C2 * C3;
        B[3] = l * m * c * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * c * (R1 * R3 * R3 + R3 * R3 * R4)
             + m * c * (R1 * R3 * R3 + R3 * R3 * R4) + t * c * R1 * R3 * R4 - t * m * c * R1 * R3 * R4
             + t * l * c * R1 * R2 * R4;
        A[0] = 1;
        A[1] = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        A[2] = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
             + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        A[3] = l * m * c * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * c * (R1 * R3 * R3 + R3 * R3 * R4)
             + m * c * (R3 * R3 * R4 + R1 * R3 * R3 - R1 * R3 * R4) + l * c * R1 * R2 * R4 + c * R1 * R3 * R4;
    }
    void set (const Parts& p, double treble, double mid, double bass, double sr) noexcept
    {
        double B[4], A[4];
        analog (p, treble, mid, bass, B, A);
        const double c = 2 * sr, c2 = c * c, c3 = c2 * c;
        const double a0 = A[0] + A[1] * c + A[2] * c2 + A[3] * c3;
        b = { (B[1] * c + B[2] * c2 + B[3] * c3) / a0, (B[1] * c - B[2] * c2 - 3 * B[3] * c3) / a0,
              (-B[1] * c - B[2] * c2 + 3 * B[3] * c3) / a0, (-B[1] * c + B[2] * c2 - B[3] * c3) / a0 };
        a = { 1, (3 * A[0] + A[1] * c - A[2] * c2 - 3 * A[3] * c3) / a0, (3 * A[0] - A[1] * c - A[2] * c2 + 3 * A[3] * c3) / a0,
              (A[0] - A[1] * c + A[2] * c2 - A[3] * c3) / a0 };
    }
    float operator() (float x) noexcept
    {
        const double y = b[0] * x + z[0];
        z[0] = b[1] * x - a[1] * y + z[1];
        z[1] = b[2] * x - a[2] * y + z[2];
        z[2] = b[3] * x - a[3] * y;
        return (float) y;
    }
};
} // namespace gsc
