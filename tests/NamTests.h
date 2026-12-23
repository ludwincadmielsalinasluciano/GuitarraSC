#pragma once
#include "TestKit.h"
#include <fstream>

inline void namTests()
{
    using namespace kit; const std::string dir = GSC_NAM_MODELS;
    for (const char* m : { "A2.nam", "wavenet_a1_standard.nam", "my_model.nam", "lstm.nam", "wavenet.nam", "slimmable_container.nam" })
    {
        const auto in = guitar (1.0, 48000); auto a = make ("nam", 48000, {}, dir + "/" + m), b = make ("nam", 48000, {}, dir + "/" + m);
        const auto x = run (*a, in, [] (size_t) { return 64; }), y = run (*b, in, [] (size_t p) { return 1 + (int) (p * 7 % 509); });
        double d = 0; for (size_t i = 0; i < in.size(); ++i) d = std::max (d, (double) std::abs (x.L[i] - y.L[i]));
        check (finite (x.L) && peak (x.L) < 8, std::string (m) + ": acotado"); check (d < 5e-3, std::string (m) + ": igual con otro tamaño de bloque (dif " + num (d) + ")");
    }
    // A 44.1 y 96 kHz debe sonar como a 48: se compara el espectro de una nota.
    std::map<int, double> ref;
    for (double sr : { 48000.0, 44100.0, 96000.0 })
    {
        auto b = make ("nam", sr, {}, dir + "/wavenet_a1_standard.nam"); const auto o = run (*b, sine (220, 0.1, 1.2, sr));
        for (int k = 1; k <= 4; ++k) { const double a = db (tone (o.L, 220.0 * k, sr, (size_t) (sr * 0.3))); if (sr == 48000) ref[k] = a; else if (ref[k] > -60) check (std::abs (a - ref[k]) < 0.8, "NAM a " + num (sr) + ", armónico " + num (k) + ": " + num (a - ref[k]) + " dB de diferencia"); }
    }
    // Archivos rotos: error claro, sin cerrarse.
    const auto tmp = std::filesystem::temp_directory_path(); std::string e;
    const auto bad = [&] (const std::string& text, const char* name) { const auto p = tmp / name; { std::ofstream f (p, std::ios::binary); f << text; } const auto* t = gsc::findBlockType ("nam"); auto b = t->create (*t); e.clear(); const bool ok = b->load (p, e); std::filesystem::remove (p); check (! ok && ! e.empty(), std::string ("archivo inválido rechazado: ") + name); };
    bad ("esto no es json", "gsc_a.nam"); bad ("{}", "gsc_b.nam"); bad (R"({"version":"0.5.4","architecture":"WaveNet","config":{},"weights":[]})", "gsc_c.nam"); bad ("", "gsc_d.nam");
    { const auto* t = gsc::findBlockType ("nam"); auto b = t->create (*t); check (! b->load (tmp / "no_existe_gsc.nam", e), "archivo ausente rechazado"); }
    // IR en WAV: carga, recorta el silencio inicial y normaliza.
    {
        const auto wavFile = juce::File::createTempFile (".wav"); juce::WavAudioFormat wav; juce::AudioBuffer<float> ir (1, 3000); ir.clear(); ir.setSample (0, 1500, 0.02f); ir.setSample (0, 1540, -0.01f);
        { std::unique_ptr<juce::OutputStream> s (wavFile.createOutputStream()); auto w = wav.createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (44100).withNumChannels (1).withBitsPerSample (24)); w->writeFromAudioSampleBuffer (ir, 0, 3000); }
        auto b = make ("cabina", 48000, { { "compresion", 0 }, { "corte_bajo", 20 }, { "corte_alto", 20000 } }, wavFile.getFullPathName().toStdString());
        Audio in (4800, 0.0f); in[0] = 1; const auto o = run (*b, in); size_t at = 0; for (size_t i = 0; i < o.L.size(); ++i) if (std::abs (o.L[i]) > std::abs (o.L[at])) at = i;
        check (at < 20, "IR: el silencio inicial no añade latencia (pico en la muestra " + num ((double) at) + ")"); check (peak (o.L) > 0.3f, "IR: volumen igualado"); wavFile.deleteFile();
    }
}
