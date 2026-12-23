#pragma once
#include "TestKit.h"

namespace alloc { inline thread_local bool watching = false; inline std::atomic<int> count { 0 }; inline void note() { if (watching) ++count; } }

inline std::unique_ptr<gsc::Chain> chainOf (gsc::Engine& e, std::initializer_list<std::shared_ptr<gsc::Block>> blocks)
{ auto c = std::make_unique<gsc::Chain>(); c->blocks = blocks; for (auto& b : c->blocks) b->shared = &e.shared; return c; }

inline kit::Stereo drive (gsc::Engine& e, const kit::Audio& in, int block = 128, std::function<void (size_t)> at = {})
{
    kit::Stereo o { kit::Audio (in.size()), kit::Audio (in.size()) };
    for (size_t p = 0; p < in.size(); p += (size_t) block)
    {
        if (at) at (p);
        const int n = (int) std::min ((size_t) block, in.size() - p); const float* i[] { in.data() + p }; float* out[] { o.L.data() + p, o.R.data() + p };
        alloc::watching = true; e.process (i, 1, out, 2, n); alloc::watching = false;
    }
    return o;
}

inline void engineTests()
{
    using namespace kit; const double sr = 48000;
    {   // Cambios de preset y ediciones mientras suena, contando reservas de memoria.
        gsc::Engine e; e.prepare (sr, 128); const auto in = guitar (6, sr); alloc::count = 0; std::shared_ptr<gsc::Block> amp;
        const auto o = drive (e, in, 128, [&] (size_t p)
        {
            if (p % (128 * 90) != 0) return; const int k = (int) (p / (128 * 90)) % 4;
            if (k == 0) { amp = make ("amp", sr, { { "voz", 2 } }); e.publish (chainOf (e, { make ("overdrive"), amp, make ("cabina"), make ("delay"), make ("reverb") })); }
            if (k == 1) e.publish (chainOf (e, { amp, make ("cabina"), make ("tono") }));
            if (k == 2) e.publish (chainOf (e, { make ("nam", sr, {}, std::string (GSC_NAM_MODELS) + "/A2.nam"), make ("eq"), make ("chorus"), make ("reverb") }));
            if (k == 3) { amp->on = false; e.publish (chainOf (e, { make ("compresor"), make ("wah"), make ("fuzz"), make ("phaser"), make ("flanger"), make ("tremolo") })); }
        });
        check (alloc::count == 0, "reservas de memoria en el hilo de audio: " + std::to_string (alloc::count.load())); check (finite (o.L) && peak (o.L) <= 1.0f, "salida limitada durante los cambios");
        // NAM a 44.1 kHz pasa por el conversor de frecuencia.
        gsc::Engine f; f.prepare (44100, 128); f.publish (chainOf (f, { make ("nam", 44100, {}, std::string (GSC_NAM_MODELS) + "/A2.nam") })); alloc::count = 0; drive (f, guitar (1, 44100)); check (alloc::count == 0, "reservas con NAM a 44.1 kHz: " + std::to_string (alloc::count.load()));
    }
    {   // La cola del delay sobrevive al cambio de preset.
        gsc::Engine e; e.prepare (sr, 128); e.gateOn = false; e.publish (chainOf (e, { make ("delay", sr, { { "tiempo", 400 }, { "repeticiones", 60 }, { "mezcla", 50 } }) }));
        Audio in ((size_t) (sr * 3), 0.0f); const auto s = sine (440, 0.3, 0.3, sr); std::copy (s.begin(), s.end(), in.begin() + 4800);
        const auto o = drive (e, in, 128, [&] (size_t p) { if (p == 128 * 200) e.publish (chainOf (e, { make ("eq") })); });
        check (rms (o.L, 42000, 60000) > 0.01, "la cola del delay sigue tras cambiar de preset (" + num (db (rms (o.L, 42000, 60000))) + " dB)");
        float jump = 0; for (size_t i = 25000; i < 30000; ++i) jump = std::max (jump, std::abs (o.L[i] - o.L[i - 1])); check (jump < 0.06f, "cambio de preset sin chasquido (salto " + num (jump) + ")");
    }
    {   // Puerta: cierra con ruido, abre con señal.
        gsc::Engine e; e.prepare (sr, 128); e.gateThresholdDb = -55; std::mt19937 rng (1); Audio noise ((size_t) sr); for (auto& x : noise) x = ((float) (rng() % 2000) / 1000.0f - 1.0f) * 0.0008f;
        const auto quiet = drive (e, noise), loud = drive (e, sine (196, 0.1, 1, sr)); check (db (rms (quiet.L, 24000) / rms (noise)) < -20, "puerta cerrada: ruido " + num (db (rms (quiet.L, 24000) / rms (noise))) + " dB"); check (std::abs (db (rms (loud.L, 24000) / rms (sine (196, 0.1, 1, sr)))) < 0.3, "puerta abierta sin tocar la nota");
        e.gateOn = false; drive (e, noise); const auto open = drive (e, noise); check (std::abs (db (rms (open.L) / rms (noise))) < 0.5, "puerta apagada deja pasar todo");
    }
    {   // Entrada apagada, valores no numéricos y buffers grandes.
        gsc::Engine e; e.prepare (sr, 4096); e.inputEnabled = false; check (peak (drive (e, guitar (0.5, sr)).L) < 1e-6f, "entrada apagada: silencio"); e.inputEnabled = true;
        check (peak (drive (e, guitar (0.5, sr)).L) > 0.01f, "entrada encendida: suena"); e.outputMute = true; drive (e, guitar (0.1, sr)); check (peak (drive (e, guitar (0.5, sr)).L) < 1e-6f, "salida silenciada: silencio"); e.outputMute = false; check (peak (drive (e, guitar (0.5, sr)).L) > 0.01f, "y vuelve a sonar");
        Audio bad = guitar (0.5, sr); bad[5000] = std::nanf (""); bad[9000] = INFINITY; const auto o = drive (e, bad, 2048); check (finite (o.L), "un valor no numérico en la entrada no contamina la salida"); check (rms (o.L, 18000) > 0.001, "la señal vuelve después de un valor no numérico");
    }
    {   // Afinador, de un bajo de cinco cuerdas a la nota más aguda.
        for (double rate : { 44100.0, 48000.0, 96000.0 }) for (double hz : { 30.87, 41.2, 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 659.26, 1318.5 })
        {
            auto t = std::make_unique<gsc::Tuner>(); t->prepare (rate); Audio a ((size_t) (rate * 0.35)); for (size_t i = 0; i < a.size(); ++i) { const double w = 2 * gsc::kPi * hz * (double) i / rate; a[i] = (float) (0.05 * std::sin (w) + 0.07 * std::sin (2 * w + 0.4) + 0.03 * std::sin (3 * w + 1)); }
            t->push (a.data(), (int) a.size()); const auto p = t->analyse(); const double cents = p.hz > 0 ? 1200 * std::log2 (p.hz / hz) : 9999; check (std::abs (cents) < 1.5, "afinador " + num (hz) + " Hz a " + num (rate) + ": error " + num (cents) + " cents");
        }
        auto t = std::make_unique<gsc::Tuner>(); t->prepare (sr); const Audio z (16384, 0.0f); t->push (z.data(), (int) z.size()); check (t->analyse().hz == 0, "afinador sin señal no inventa notas");
    }
    {   // Grabación a WAV.
        gsc::Engine e; e.prepare (sr, 128); const auto f = juce::File::createTempFile (".wav"); check (e.startRecording (f), "empieza a grabar"); for (int i = 0; i < 4; ++i) { drive (e, guitar (0.25, sr)); juce::Thread::sleep (30); } e.stopRecording();
        juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true)); check (r != nullptr && r->numChannels == 2 && std::abs ((int) r->lengthInSamples - 48000) < 200, "WAV con 1 s de audio estéreo"); r.reset(); f.deleteFile();
    }
}
