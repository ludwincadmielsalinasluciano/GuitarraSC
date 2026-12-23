#pragma once
#include "engine/Engine.h"
#include "dsp/Convolver.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <random>

namespace kit
{
inline int failures = 0, checks = 0;
inline void check (bool ok, const std::string& what)
{
    ++checks; static const bool all = std::getenv ("GSC_DETALLE") != nullptr;      // con esa variable se ven también las que pasan
    if (ok && all) std::printf ("  bien   %s\n", what.c_str());
    if (! ok) { ++failures; std::printf ("  FALLA  %s\n", what.c_str()); std::fflush (stdout); }
}
inline std::string num (double x) { char b[32]; std::snprintf (b, sizeof b, "%.4g", x); return b; }

using Audio = std::vector<float>;
inline double rms (const Audio& a, size_t from = 0, size_t to = 0)
{
    if (to == 0) to = a.size();
    double s = 0; for (size_t i = from; i < to; ++i) s += (double) a[i] * a[i];
    return std::sqrt (s / (double) std::max<size_t> (1, to - from));
}
inline double db (double x) { return 20 * std::log10 (std::max (x, 1e-9)); }
inline float peak (const Audio& a) { float p = 0; for (float x : a) p = std::max (p, std::abs (x)); return p; }
inline bool finite (const Audio& a) { for (float x : a) if (! std::isfinite (x)) return false; return true; }

inline Audio sine (double hz, double amp, double seconds, double sr)
{
    Audio a ((size_t) (seconds * sr));
    for (size_t i = 0; i < a.size(); ++i) a[i] = (float) (amp * std::sin (2 * gsc::kPi * hz * (double) i / sr));
    return a;
}

// Cuerda pulsada de Karplus-Strong: acordes y notas sueltas parecidos a una guitarra directa.
inline Audio guitar (double seconds, double sr, float peakLevel = 0.25f)
{
    Audio out ((size_t) (seconds * sr), 0.0f);
    std::mt19937 rng (7); std::uniform_real_distribution<float> noise (-1, 1);
    const auto pluck = [&] (double hz, double at, double len)
    {
        const double period = sr / hz; const int n = (int) period; const float frac = (float) (period - n);
        std::vector<float> d ((size_t) n + 2); float lp = 0;
        for (auto& x : d) { lp += 0.35f * (noise (rng) - lp); x = lp; }
        size_t p = 0; float last = 0;
        for (size_t i = (size_t) (at * sr); i < std::min (out.size(), (size_t) ((at + len) * sr)); ++i)
        {
            const float a = d[p], b = d[(p + 1) % d.size()], y = a + frac * 0.0f + 0.0f * b;
            out[i] += y; const float f = 0.4985f * (y + last); last = y; d[p] = f; p = (p + 1) % d.size();
        }
    };
    const double chords[][5] { { 82.41, 123.47, 164.81, 207.65, 246.94 }, { 110, 164.81, 220, 277.18, 329.63 }, { 146.83, 220, 293.66, 369.99, 440 } };
    double t = 0.02; int c = 0;
    while (t < seconds) { for (double f : chords[c % 3]) pluck (f, t, 0.95); t += 1.0; ++c; }
    const float p = peak (out); for (auto& x : out) x *= peakLevel / p;
    return out;
}

struct Stereo { Audio L, R; };

inline std::shared_ptr<gsc::Block> make (const char* id, double sr = 48000, std::initializer_list<std::pair<const char*, float>> values = {}, const std::string& file = {})
{
    const auto* t = gsc::findBlockType (id);
    auto b = t->create (*t);
    static gsc::Shared shared; b->shared = &shared;
    for (auto& [k, x] : values) { const int i = t->indexOf (k); check (i >= 0, std::string ("parámetro ") + id + "." + k); if (i >= 0) b->param[(size_t) i] = x; }
    if (! file.empty()) { std::string e; check (b->load (std::filesystem::path (file), e), "carga " + file + ": " + e); }
    b->prepare (sr, gsc::kMaxBlockSize);
    return b;
}
inline Stereo run (gsc::Block& b, const Audio& in, std::function<int (size_t)> size = [] (size_t) { return 128; })
{
    Stereo o { in, in };
    for (size_t p = 0; p < in.size();)
    {
        const int n = (int) std::min ((size_t) std::clamp (size (p), 1, gsc::kMaxBlockSize), in.size() - p);
        gsc::Signal s { o.L.data() + p, o.R.data() + p, n, false };
        b.run (s); p += (size_t) n;
    }
    return o;
}
inline double tone (const Audio& a, double hz, double sr, size_t from)      // amplitud de una frecuencia (ventana de Hann)
{
    double re = 0, im = 0, w = 0; const size_t n = a.size() - from;
    for (size_t i = 0; i < n; ++i)
    { const double h = 0.5 - 0.5 * std::cos (2 * gsc::kPi * (double) i / (double) n), p = 2 * gsc::kPi * hz * (double) i / sr; re += h * a[from + i] * std::cos (p); im += h * a[from + i] * std::sin (p); w += h; }
    return 2 * std::sqrt (re * re + im * im) / w;
}
} // namespace kit
