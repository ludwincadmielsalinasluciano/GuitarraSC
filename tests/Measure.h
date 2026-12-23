#pragma once
#include "TestKit.h"

// Informe para ajustar niveles: no aprueba ni suspende nada.
inline void measure()
{
    using namespace kit;
    const double sr = 48000; const auto in = guitar (4, sr);
    std::printf ("entrada: rms %.1f dB, pico %.1f dB\n", db (rms (in)), db (peak (in)));
    const auto show = [&] (const std::string& name, gsc::Block& b)
    {
        const auto t0 = juce::Time::getHighResolutionTicks();
        const auto o = run (b, in);
        const double cpu = 100 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / 4;
        const auto sOut = [&] { b.reset(); return run (b, sine (220, 0.18, 1, sr)); }();
        const double f = tone (sOut.L, 220, sr, 24000); double h = 0;
        for (int k = 2; k < 12; ++k) h += std::pow (tone (sOut.L, 220.0 * k, sr, 24000), 2);
        std::printf ("%-26s rms %6.1f  pico %6.1f  THD %6.1f %%  CPU %5.2f %%\n", name.c_str(), db (rms (o.L)), db (peak (o.L)), 100 * std::sqrt (h) / f, cpu);
    };
    for (auto& t : gsc::blockTypes()) { if (std::string (t.id) == "amp") continue; show (t.id, *make (t.id)); }
    for (int voice = 0; voice < 4; ++voice)
        for (float g : { 2.0f, 5.0f, 8.0f }) show ("amp voz " + std::to_string (voice) + " gan " + std::to_string ((int) g), *make ("amp", sr, { { "voz", (float) voice }, { "ganancia", g } }));
    for (float d : { 0.0f, 5.0f, 10.0f }) for (const char* id : { "overdrive", "distorsion" }) show (std::string (id) + " " + std::to_string ((int) d), *make (id, sr, { { "drive", d } }));
    for (const char* m : { "wavenet_a1_standard.nam", "A2.nam", "lstm.nam" }) show (m, *make ("nam", sr, {}, std::string (GSC_NAM_MODELS) + "/" + m));
}
