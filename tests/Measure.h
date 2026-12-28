#pragma once
// La lista de aparatos con la marca y el modelo que los inspira, tal como sale en docs/APARATOS.md.
inline int catalogue (const juce::File& file)
{
    const auto u8 = [] (const char* s) { return juce::String::fromUTF8 (s); };
    juce::String t = u8 ("# Aparatos de GuitarraSC\n\nEsta lista sale del programa: `gsc_tests catalogo docs/APARATOS.md`. Cada aparato es un circuito calculado que toma la idea del equipo indicado. No es una captura ni una copia medida, y las marcas pertenecen a sus dueños.\n"); int n = 0;
    for (auto& type : gsc::blockTypes()) if (type.role == gsc::Role::normal)
    {
        t << "\n## " << u8 (type.name) << u8 ("\n\n| Aparato | Inspirado en | Carácter |\n|---|---|---|\n");
        for (auto& m : type.models) { t << "| " << u8 (m.name) << " | " << u8 (m.maker) << " " << u8 (m.gear) << " | " << u8 (m.note) << " |\n"; ++n; }
    }
    std::printf ("%d aparatos\n", n); return file.replaceWithText (t, false, false, "\n") ? 0 : 1;
}
#include "TestKit.h"
#include <juce_audio_formats/juce_audio_formats.h>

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

// Pasa un WAV por una cadena suelta, para escucharla o analizarla fuera:  gsc_tests pasar entrada.wav salida.wav overdrive drive=6 + amp voz=2
inline int passThrough (int argc, char** argv)
{
    if (argc < 5) { std::printf ("uso: pasar entrada.wav salida.wav tipo control=valor ... + tipo ...\n"); return 2; }
    const auto at = [] (const char* s) { return juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (s)); };
    juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (at (argv[2]).createInputStream().release(), true)); if (reader == nullptr) return 1;
    juce::AudioBuffer<float> audio (2, (int) reader->lengthInSamples); reader->read (&audio, 0, audio.getNumSamples(), 0, true, reader->numChannels > 1); if (reader->numChannels < 2) audio.copyFrom (1, 0, audio, 0, 0, audio.getNumSamples());
    std::vector<std::shared_ptr<gsc::Block>> chain; static gsc::Shared shared;
    for (int i = 4; i < argc; ++i)
    {
        const std::string a = argv[i]; if (a == "+") continue; const auto eq = a.find ('=');
        if (eq == std::string::npos) { const auto* t = gsc::findBlockType (a); if (t == nullptr) { std::printf ("no existe %s\n", a.c_str()); return 1; } chain.push_back (t->create (*t)); chain.back()->shared = &shared; continue; }
        const auto& t = chain.back()->type; const int k = t.indexOf (a.substr (0, eq).c_str()); if (k < 0) { std::printf ("%s no tiene %s\n", t.id, a.c_str()); return 1; } chain.back()->param[(size_t) k] = std::strtof (a.c_str() + eq + 1, nullptr);
    }
    for (auto& b : chain) b->prepare (reader->sampleRate, gsc::kMaxBlockSize);
    bool stereo = reader->numChannels > 1;
    for (int p = 0; p < audio.getNumSamples(); p += 128) { gsc::Signal s { audio.getWritePointer (0, p), audio.getWritePointer (1, p), std::min (128, audio.getNumSamples() - p), stereo }; for (auto& b : chain) b->run (s); if (! s.stereo) s.copyLeft(); }
    const auto out = at (argv[3]); out.deleteFile(); std::unique_ptr<juce::OutputStream> stream (out.createOutputStream()); if (stream == nullptr) return 1;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (reader->sampleRate).withNumChannels (2).withBitsPerSample (32)); if (writer == nullptr) return 1;
    return writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()) ? 0 : 1;
}
