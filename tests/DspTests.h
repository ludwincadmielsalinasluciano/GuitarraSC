#pragma once
#include "TestKit.h"
#include <complex>

inline void dspTests()
{
    using namespace kit; using C = std::complex<double>;
    // Convolución particionada frente a la suma directa, con tamaños de bloque irregulares.
    for (int len : { 1, 40, 64, 65, 200, 2048, 8192 })
    {
        std::mt19937 rng (3); std::uniform_real_distribution<float> u (-1, 1);
        Audio ir ((size_t) len), x (12000), y (x.size()); for (auto& a : ir) a = u (rng) * 0.05f; for (auto& a : x) a = u (rng);
        gsc::Convolver c; c.load (ir.data(), len);
        for (size_t p = 0; p < x.size();) { const int n = (int) std::min<size_t> (1 + rng() % 500, x.size() - p); c.process (x.data() + p, y.data() + p, n); p += (size_t) n; }
        double worst = 0;
        for (size_t i = 0; i < x.size(); i += 7) { double s = 0; for (int k = 0; k < len && (size_t) k <= i; ++k) s += (double) ir[(size_t) k] * x[i - (size_t) k]; worst = std::max (worst, std::abs (s - y[i])); }
        check (worst < 2e-4, "convolución de " + std::to_string (len) + " muestras: error " + num (worst));
    }
    // Control de tonos: las ecuaciones frente al circuito resuelto por nudos.
    const gsc::ToneStack::Parts parts[] { { 250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9 }, { 220e3, 1e6, 25e3, 33e3, 470e-12, 22e-9, 22e-9 }, { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 } };
    double worst = 0; bool stable = true;
    for (auto& p : parts) for (double t : { 0.02, 0.5, 0.98 }) for (double m : { 0.02, 0.5, 0.98 }) for (double l : { 0.005, 0.3, 0.995 })
    {
        double B[4], A[4]; gsc::ToneStack::analog (p, t, m, l, B, A);
        gsc::ToneStack ts; ts.set (p, t, m, l, 192000);
        for (double f : { 60.0, 250.0, 1000.0, 4000.0 })
        {
            const C s (0, 2 * gsc::kPi * f);
            const C eq = (B[0] + s * (B[1] + s * (B[2] + s * B[3]))) / (A[0] + s * (A[1] + s * (A[2] + s * A[3])));
            // Nudos: 0=A (alto de agudos) 1=Y (graves) 2=X (tras R4) 3=T (alto de medios) 4=W (cursor de medios)
            C G[5][6] {}; const auto link = [&] (int a, int b, C g) { if (a >= 0) { G[a][a] += g; if (b >= 0) G[a][b] -= g; } if (b >= 0) { G[b][b] += g; if (a >= 0) G[b][a] -= g; } };
            const auto fromIn = [&] (int a, C g) { G[a][a] += g; G[a][5] += g; };
            fromIn (0, s * p.c1); fromIn (2, 1.0 / p.r4); link (0, 1, 1.0 / p.r1); link (2, 1, s * p.c2); link (2, 4, s * p.c3);
            link (1, 3, 1.0 / (l * p.r2)); link (3, 4, 1.0 / ((1 - m) * p.r3)); link (4, -1, 1.0 / (m * p.r3));
            for (int i = 0; i < 5; ++i) { for (int j = i + 1; j < 5; ++j) { const C k = G[j][i] / G[i][i]; for (int c = i; c < 6; ++c) G[j][c] -= k * G[i][c]; } }
            C v[5]; for (int i = 4; i >= 0; --i) { C r = G[i][5]; for (int c = i + 1; c < 5; ++c) r -= G[i][c] * v[c]; v[i] = r / G[i][i]; }
            const C out = v[1] + t * (v[0] - v[1]);
            worst = std::max (worst, std::abs (20 * std::log10 (std::abs (eq) / std::abs (out))));
            const C z = std::exp (C (0, -2 * gsc::kPi * f / 192000)); const C dig = (ts.b[0] + z * (ts.b[1] + z * (ts.b[2] + z * ts.b[3]))) / (1.0 + z * (ts.a[1] + z * (ts.a[2] + z * ts.a[3])));
            worst = std::max (worst, std::abs (20 * std::log10 (std::abs (dig) / std::abs (out))));
        }
        float y = ts (1.0f); for (int i = 0; i < 400000; ++i) y = ts (0.0f); stable &= std::abs (y) < 1e-4f;
    }
    check (worst < 0.05, "control de tonos: diferencia máxima con el circuito " + num (worst) + " dB");
    check (stable, "control de tonos estable en los extremos");
    // Remuestreo de IR: conserva la respuesta.
    { Audio ir (400, 0.0f); ir[20] = 1; ir[60] = -0.4f; const auto r = gsc::resampleOffline (ir, 44100, 48000);
      const auto mag = [] (const Audio& a, double f, double sr) { C z = 0; for (size_t i = 0; i < a.size(); ++i) z += (double) a[i] * std::exp (C (0, -2 * gsc::kPi * f * (double) i / sr)); return std::abs (z); };
      for (double f : { 100.0, 1000.0, 6000.0 }) check (std::abs (db (mag (r, f, 48000) / mag (ir, f, 44100))) < 0.1, "remuestreo de IR a " + num (f) + " Hz"); }
}
