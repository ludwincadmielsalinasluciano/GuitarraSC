#pragma once
#include "PresetTests.h"
#include <thread>

// Lo que trajo la 0.2: dos caminos, ocho escenas con nombre, pedalera, Igualador, Sostener y altavoz giratorio.
using Blocks = std::vector<std::shared_ptr<gsc::Block>>;
inline std::unique_ptr<gsc::Chain> forkOf (gsc::Engine& e, Blocks a, Blocks b, std::shared_ptr<gsc::Block> split = nullptr, std::shared_ptr<gsc::Block> join = nullptr, Blocks after = {})
{
    auto c = std::make_unique<gsc::Chain>(); const auto add = [&] (std::shared_ptr<gsc::Block> x, char lower) { x->shared = &e.shared; c->blocks.push_back (std::move (x)); c->lower.push_back (lower); };
    add (split ? split : kit::make ("separar"), 0); for (auto& x : a) add (x, 0); for (auto& x : b) add (x, 1); add (join ? join : kit::make ("unir"), 0); for (auto& x : after) add (x, 0); return c;
}
inline double worst (const kit::Audio& a, const kit::Audio& b, size_t from = 0) { double d = 0; for (size_t i = from; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); return d; }
inline float jumpOf (const kit::Audio& a, size_t from, size_t to) { float j = 0; for (size_t i = from + 1; i < std::min (to, a.size()); ++i) j = std::max (j, std::abs (a[i] - a[i - 1])); return j; }
inline kit::Audio joined (std::initializer_list<kit::Audio> parts) { kit::Audio o; for (auto& p : parts) o.insert (o.end(), p.begin(), p.end()); return o; }

inline void pathTests()
{
    using namespace kit; using namespace gsc; const double sr = 48000; const auto in = guitar (1.5, sr);
    const auto play = [&] (std::function<std::unique_ptr<Chain> (Engine&)> build, const Audio& x) { Engine e; e.prepare (sr, 128); e.gateOn = false; e.limiterOn = false; e.publish (build (e)); return drive (e, x); };
    const auto wire = play ([] (Engine&) { return std::make_unique<Chain>(); }, in);
    const auto mute = [&] { return make ("volumen", sr, { { "posicion", 0 } }); };

    { const auto o = play ([&] (Engine& e) { return forkOf (e, {}, {}); }, in); check (worst (o.L, wire.L) < 1e-5 && worst (o.R, wire.R) < 1e-5, "dos caminos vacíos equivalen a un cable (dif " + num (worst (o.L, wire.L)) + ")"); }
    for (double hz : { 60.0, 180.0, 250.0, 340.0, 1200.0, 6000.0 })         // el cruce vuelve a sumar plano
    { const auto o = play ([&] (Engine& e) { return forkOf (e, {}, {}, make ("separar", sr, { { "modo", 1 }, { "corte", 250 } }), make ("unir", sr, { { "nivel_a", 6.0206f }, { "nivel_b", 6.0206f } })); }, sine (hz, 0.1, 1, sr)); const double g = db (tone (o.L, hz, sr, 24000) / 0.1); check (std::abs (g) < 0.1, "cruce plano a " + num (hz) + " Hz: " + num (g) + " dB"); }
    { const auto o = play ([&] (Engine& e) { return forkOf (e, {}, { mute() }, make ("separar", sr, { { "modo", 1 }, { "corte", 250 } })); }, sine (2000, 0.1, 1, sr)); check (db (tone (o.L, 2000, sr, 24000) / 0.05) < -60, "el camino de graves no lleva agudos"); }
    { const auto o = play ([&] (Engine& e) { return forkOf (e, {}, { mute() }, {}, make ("unir", sr, { { "pan_a", -100 }, { "pan_b", 100 } })); }, in); check (rms (o.L) > 0.005 && peak (o.R) < 1e-5f, "A a la izquierda, B en silencio a la derecha"); }
    { const auto o = play ([&] (Engine& e) { auto j = make ("unir", sr, { { "pan_a", -100 }, { "pan_b", 100 } }); j->on = false; j->reset(); return forkOf (e, {}, { make ("fuzz") }, {}, j); }, in); check (worst (o.L, wire.L, 4800) < 1e-5 && worst (o.R, wire.R, 4800) < 1e-5, "unir apagado: solo el camino A, intacto"); }
    { const auto o = play ([&] (Engine& e) { return forkOf (e, {}, {}, {}, make ("unir", sr, { { "retardo_b", 1 } })); }, sine (500, 0.1, 1, sr)); check (db (tone (o.L, 500, sr, 24000) / 0.1) < -45, "retardo B de 1 ms cancela 500 Hz"); }
    { const auto o = play ([&] (Engine& e) { return forkOf (e, {}, {}, {}, make ("unir", sr, { { "fase_b", 1 } })); }, in); check (peak (o.L) < 1e-5f, "B invertido cancela a A"); }
    {   // Dos secciones seguidas, y el mismo resultado con cualquier tamaño de bloque.
        const auto two = [&] (int block) { Engine e; e.prepare (sr, 512); e.gateOn = false; auto c = forkOf (e, { make ("overdrive") }, { make ("eq") }), d = forkOf (e, { make ("cabina") }, { make ("compresor") }); for (size_t i = 0; i < d->blocks.size(); ++i) { c->blocks.push_back (d->blocks[i]); c->lower.push_back (d->lower[i]); } e.publish (std::move (c)); return drive (e, in, block); };
        const auto a = two (128), b = two (47); check (finite (a.L) && rms (a.L) > 0.003 && worst (a.L, b.L) < 3e-3, "dos secciones en fila, igual con otro tamaño de bloque (dif " + num (worst (a.L, b.L)) + ")");
    }
    for (bool inB : { false, true })
    {   // La cola de un delay en cualquiera de los caminos sobrevive al cambio de preset; el camino sin cola se apaga sin chasquido.
        Engine e; e.prepare (sr, 128); e.gateOn = false; const auto delay = make ("delay", sr, { { "tiempo", 400 }, { "repeticiones", 60 }, { "mezcla", 50 } });
        e.publish (inB ? forkOf (e, { make ("eq") }, { delay }) : forkOf (e, { delay }, { make ("eq") })); auto x = joined ({ Audio (4800, 0.0f), sine (440, 0.3, 1.5, sr), Audio (72000, 0.0f) }); for (int i = 0; i < 2400; ++i) { x[(size_t) (4800 + i)] *= (float) i / 2400; x[(size_t) (76800 - 1 - i)] *= (float) i / 2400; }
        const auto o = drive (e, x, 128, [&] (size_t p) { if (p == 128 * 300) e.publish (chainOf (e, { make ("eq") })); });
        const std::string where = inB ? "B" : "A"; check (rms (o.L, 90000, 110000) > 0.004, "cola del camino " + where + " viva tras el cambio (" + num (db (rms (o.L, 90000, 110000))) + " dB)"); check (jumpOf (o.L, 38000, 42000) < 0.045f, "cambio de preset con caminos sin chasquido, " + where + " (salto " + num (jumpOf (o.L, 38000, 42000)) + ")");
    }
    {   // Nada de esto reserva memoria en el hilo de audio.
        Engine e; e.prepare (sr, 128); alloc::count = 0; const auto hold = make ("sostener"), turn = make ("rotatorio"), match = make ("igualar"); std::vector<float> flat (25, 0.0f); flat.back() = 15; const auto long_ = guitar (5, sr);
        const auto o = drive (e, long_, 128, [&] (size_t p)
        {
            if (p % (128 * 75) != 0) return; const size_t k = p / (128 * 75) % 5;
            if (k == 0) e.publish (forkOf (e, { make ("amp"), make ("cabina") }, { make ("fuzz"), make ("cabina"), turn }, make ("separar", sr, { { "modo", 1 } }), {}, { hold, match }));
            if (k == 1) { hold->param[0] = 1; turn->param[0] = 2; match->param[0] = 1; } if (k == 2) { hold->param[0] = 0; turn->param[0] = 1; } if (k == 3) { hold->param[0] = 1; e.publish (chainOf (e, { make ("tremolo", sr, { { "figura", 5 } }), make ("reverb") })); }
        });
        check (alloc::count == 0, "caminos y efectos nuevos: " + std::to_string (alloc::count.load()) + " reservas de memoria"); check (finite (o.L) && peak (o.L) <= 1.0f, "salida limitada");
    }
}

inline void newBlockTests()
{
    using namespace kit; using namespace gsc; const double sr = 48000;
    {   // Sostener: el acorde se queda, no crece ni se apaga, y al soltar cae en el tiempo pedido.
        auto b = make ("sostener", sr, { { "nivel", 0 }, { "caida", 2 }, { "entrada", 50 } }); const auto chord = guitar (0.95, sr); run (*b, chord); b->param[0] = 1; run (*b, chord); const double played = db (rms (chord));
        const auto o = run (*b, Audio ((size_t) sr * 20, 0.0f)); const double early = db (rms (o.L, 48000, 96000)), late = db (rms (o.L, 18 * 48000, 19 * 48000)); check (std::abs (early - late) < 1.0, "sostenido estable 18 s: " + num (early) + " → " + num (late) + " dB"); check (std::abs (early - played) < 5, "sostenido a un nivel parecido al tocado: " + num (early) + " frente a " + num (played) + " dB");
        check (worst (o.L, o.R) > 0.01, "el sostenido es estéreo"); b->param[0] = 0; const auto r = run (*b, Audio ((size_t) sr * 3, 0.0f)); const double t60 = 60.0 / (db (rms (r.L, 4800, 14400)) - db (rms (r.L, 52800, 62400))); check (std::abs (t60 - 2) < 0.5, "al soltar cae en " + num (t60) + " s de 2 pedidos");
        // El sostenido suena a lo que se tocó: La, no otra nota.
        auto c = make ("sostener", sr, { { "nivel", 0 }, { "movimiento", 0 }, { "tono", 10 } }); run (*c, sine (220, 0.2, 1, sr)); c->param[0] = 1; run (*c, sine (220, 0.2, 0.5, sr)); const auto s = run (*c, Audio ((size_t) sr * 4, 0.0f)); double other = 0; for (double hz : { 150.0, 185.0, 262.0, 330.0, 440.0 }) other = std::max (other, tone (s.L, hz, sr, 48000)); check (db (other / rms (s.L, 48000)) < -25, "retiene la nota tocada (lo demás a " + num (db (other / rms (s.L, 48000))) + " dB)");
        // Otra pisada cambia el acorde sin chasquido.
        auto d = make ("sostener", sr, { { "nivel", 0 } }); run (*d, sine (110, 0.2, 1, sr)); d->param[0] = 1; run (*d, sine (110, 0.2, 1, sr)); d->param[0] = 0; auto x = run (*d, sine (147, 0.2, 0.3, sr)).L; d->param[0] = 1; const auto y = run (*d, sine (147, 0.2, 1, sr)).L; x.insert (x.end(), y.begin(), y.end()); check (jumpOf (x, 1, 14000) < 0.02f && finite (x), "cambiar de acorde sin chasquido (salto " + num (jumpOf (x, 1, 14000)) + ")");
    }
    for (int speed : { 1, 2 })
    {   // Giratorio: la trompeta modula a la velocidad elegida. Con ruido y no con un seno, porque el rebote del mueble hace batir a una nota sola.
        auto b = make ("rotatorio", sr, { { "velocidad", (float) speed }, { "equilibrio", 100 }, { "saturacion", 0 } }); Audio noise ((size_t) sr * 8); std::mt19937 rng (4); for (auto& x : noise) x = (float) (rng() % 2000) / 5000.0f - 0.2f;
        const auto o = run (*b, noise); std::vector<double> env; for (size_t i = 48000; i + 240 < o.L.size(); i += 240) env.push_back (rms (o.L, i, i + 240)); double mean = 0; for (double e : env) mean += e / (double) env.size();
        double hz = 0, best = 0; for (double f = 0.4; f < 12; f += 0.05) { double re = 0, im = 0; for (size_t i = 0; i < env.size(); ++i) { const double w = 2 * gsc::kPi * f * (double) i / 200.0; re += (env[i] - mean) * std::cos (w); im += (env[i] - mean) * std::sin (w); } if (const double m = re * re + im * im; m > best) { best = m; hz = f; } }
        const double want = speed == 1 ? 0.8 : 6.7; check (std::abs (hz - want) < 0.25, "giratorio a " + num (hz) + " vueltas por segundo (se piden " + num (want) + ")");
    }
    {   // Trémolo con figura: negras a 90 BPM son 1.5 pulsos por segundo.
        gsc::Shared tempo; tempo.bpm = 90; auto b = make ("tremolo", sr, { { "figura", 3 }, { "profundidad", 100 } }); b->shared = &tempo; b->reset(); const auto o = run (*b, sine (1000, 0.2, 8, sr)); std::vector<double> env; for (size_t i = 0; i + 240 < o.L.size(); i += 240) env.push_back (rms (o.L, i, i + 240)); double mean = 0; for (double e : env) mean += e / (double) env.size(); int turns = 0; for (size_t i = 1; i < env.size(); ++i) if (env[i - 1] < mean && env[i] >= mean) ++turns; check (std::abs (turns / 8.0 - 1.5) < 0.15, "trémolo al tempo: " + num (turns / 8.0) + " pulsos por segundo");
    }
    {   // Igualador: con la guitarra en otro color, la corrección debe llevarla al de la referencia.
        const auto dry = guitar (20, sr); auto colour = make ("eq", sr, { { "f1", 110 }, { "g1", 5 }, { "f2", 500 }, { "g2", -6 }, { "f3", 2500 }, { "g3", 5 } }); const auto wet = run (*colour, dry).L;
        const auto f = juce::File::createTempFile (".wav"); { std::unique_ptr<juce::OutputStream> s (f.createOutputStream().release()); juce::WavAudioFormat wav; auto w = wav.createWriterFor (s, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24)); const float* ch[] { wet.data() }; w->writeFromFloatArrays (ch, 1, (int) wet.size()); }
        const std::string path = f.getFullPathName().toStdString(); const auto far = [] (gsc::Block& b, int from, int to) { gsc::Spectra s; b.spectra (s); double d = 0; for (int k = from; k < to; ++k) d = std::max (d, (double) std::abs (s.mine[(size_t) k] - s.reference[(size_t) k])); return d; };
        auto a = make ("igualar", sr, { { "medir", 1 }, { "cantidad", 100 }, { "limite", 18 } }, path); check (a->status().find ("Toca") == 0 || a->status().find ("segundos") != std::string::npos, "pide tocar mientras mide"); run (*a, dry); const double before = far (*a, 1, 20); check (a->status().find ("Listo") == 0, "medición terminada: " + a->status());
        const auto fixed = run (*a, dry).L; auto c = make ("igualar", sr, { { "medir", 1 }, { "cantidad", 0 } }, path); run (*c, fixed); const double after = far (*c, 1, 20); check (before > 4 && after < 1.6, "el Igualador reduce la diferencia de " + num (before) + " a " + num (after) + " dB");
        // Lo medido se guarda con el preset.
        auto g = make ("igualar", sr, { { "medir", 1 }, { "cantidad", 100 }, { "limite", 18 } }, path); g->restore (a->memory()); g->reset(); const auto again = run (*g, dry).L; check (worst (again, fixed, 48000) < 2e-3, "al recuperar la memoria suena igual (dif " + num (worst (again, fixed, 48000)) + ")");
        g->restore ({ 1, 2, 3 }); auto broken = a->memory(); broken[3] = std::nanf (""); g->restore (broken); check (finite (run (*g, dry).L), "una memoria dañada se ignora"); f.deleteFile();
        std::string error; auto z = make ("igualar"); check (! z->load (std::filesystem::path (std::string (GSC_NAM_MODELS) + "/A2.nam"), error) && ! error.empty(), "un archivo que no es audio da un error claro");
    }
    { auto b = make ("volumen", sr, { { "posicion", 50 } }); std::array<double, 4> level; for (int k = 0; k < 4; ++k) { b->param[3] = (float) k; b->reset(); level[(size_t) k] = rms (run (*b, sine (300, 0.2, 0.5, sr)).L, 12000); } check (level[3] > level[1] && level[1] > level[0] && level[0] > level[2], "respuestas del pedal de volumen en orden"); }
}

inline void boardTests()
{
    using namespace kit; using namespace gsc; const auto root = juce::File::createTempFile ("gsc_pedalera"); root.createDirectory();
    {
        Engine e; e.prepare (48000, 128); Rig r (e, root, nullptr); const auto order = [&] { juce::String s; for (auto& x : r.slots()) s << (x.lower ? "b:" : "") << x.type->id << " "; return s.trim(); };
        const auto load = [&] (const char* json) { r.loadJson (juce::String::fromUTF8 (json), true); }; const auto uidOf = [&] (const char* id) { for (auto& s : r.slots()) if (std::strcmp (s.type->id, id) == 0) return s.uid; return 0u; };
        // Caminos: se ponen y se quitan por parejas y el teclado los recorre.
        load (R"({"nombre":"x","bloques":[{"tipo":"amp"},{"tipo":"cabina"}]})"); r.addBlock ("separar", 1); check (order() == "amp separar unir cabina", "separar trae su unir: " + order().toStdString());
        const auto fz = r.addBlock ("fuzz", 2, {}, true), eq = r.addBlock ("eq", 2, {}, false); check (order() == "amp separar eq b:fuzz unir cabina", "A y B en orden: " + order().toStdString());
        check (r.addBlock ("separar", 3) == 0, "no se anidan caminos"); check (r.duplicateBlock (uidOf ("separar")) == 0, "separar no se duplica");
        r.moveBlock (uidOf ("unir"), 0); check (order() == "amp separar eq b:fuzz unir cabina", "unir no puede quedar antes que separar"); r.moveBlock (eq, 2, true); check (order().contains ("b:eq") && ! order().contains (" eq"), "pasa al camino B: " + order().toStdString()); r.moveBlock (eq, 2, false);
        const auto amp = uidOf ("amp"); juce::StringArray seen; for (int i = 0; i < 6; ++i) { r.nudgeBlock (amp, 1); seen.add (order()); } check (seen[0] == "separar amp eq b:fuzz unir cabina" && seen[2] == "separar eq b:fuzz unir amp cabina" && seen[5] == "separar eq b:fuzz unir cabina amp", "Alt+derecha atraviesa el camino A: " + seen.joinIntoString (" | ").toStdString());
        for (int i = 0; i < 8; ++i) r.nudgeBlock (amp, -1); check (order() == "amp separar eq b:fuzz unir cabina", "Alt+izquierda vuelve al principio: " + order().toStdString());
        const auto json = r.toJson(); r.loadJson (json, true); check (r.toJson() == json && order() == "amp separar eq b:fuzz unir cabina", "los caminos se guardan"); check (finite (drive (e, guitar (0.5, 48000)).L), "y suenan");
        r.setOn (uidOf ("separar"), false); check (r.find (uidOf ("separar"))->block->on, "separar no se apaga"); r.removeBlock (uidOf ("unir")); check (order() == "amp eq fuzz cabina", "al quitar unir se va separar y lo de dentro queda en fila: " + order().toStdString()); juce::ignoreUnused (fz);
        check (r.addInParallel (uidOf ("amp")) != 0 && order() == "separar amp b:amp unir eq fuzz cabina", "copia en paralelo: " + order().toStdString());
        load (R"({"bloques":[{"tipo":"unir"},{"tipo":"amp","camino":"B"},{"tipo":"separar"}]})"); check (order() == "amp", "un reparto imposible en el archivo se descarta: " + order().toStdString()); while (r.canAdd()) r.addBlock ("eq", 0); check (r.addBlock ("separar", 0) == 0, "sin sitio para la pareja no se agrega"); r.removeBlock (r.slots()[0].uid); check (r.addBlock ("separar", 0) == 0 && (int) r.slots().size() == kMaxBlocks - 1, "con un solo hueco tampoco");

        // Ocho escenas con nombre.
        load (R"({"nombre":"x","nombres_escena":["Verso"],"bloques":[{"tipo":"overdrive"},{"tipo":"amp"},{"tipo":"cabina"},{"tipo":"delay"},{"tipo":"sostener"}]})"); const auto od = uidOf ("overdrive"), hold = uidOf ("sostener"); check (r.sceneName (0) == "Verso", "nombre de escena del archivo");
        for (int i = 1; i < kScenes; ++i) { check (! r.sceneUsed (i), "escena sin usar"); r.selectScene (i); r.setParam (od, 0, (float) i); } r.setSceneName (7, juce::String::fromUTF8 ("  Puente ñ ")); for (int i = 1; i < kScenes; ++i) { r.selectScene (i); check (r.find (od)->block->param[0] == (float) i, "la escena " + std::to_string (i + 1) + " guarda lo suyo"); }
        const auto all = r.toJson(); r.loadJson (all, true); check (r.toJson() == all && r.sceneName (7) == juce::String::fromUTF8 ("Puente ñ") && r.scene() == 7, "ocho escenas y nombres, ida y vuelta"); r.selectScene (2); r.copySceneTo (5); r.clearScene (6); check (! r.sceneUsed (6), "vaciar escena"); r.selectScene (5); check (r.find (uidOf ("overdrive"))->block->param[0] == 2.0f, "copiar escena");
        // Lo retenido con Sostener sigue al cambiar de escena, y no se guarda.
        juce::ignoreUnused (hold); const auto h = uidOf ("sostener"); r.pressBlock (h); check (r.find (h)->block->engaged(), "pisar Sostener retiene"); r.selectScene (1); check (r.find (h)->block->engaged(), "el acorde sigue al cambiar de escena"); const auto held = r.toJson(); r.loadJson (held, true); check (! r.find (uidOf ("sostener"))->block->engaged() && r.find (uidOf ("sostener"))->block->on, "un acorde retenido no se guarda");
        // Un pedal de expresión manda sobre la escena.
        const auto dl = uidOf ("delay"); const int mix = findBlockType ("delay")->indexOf ("mezcla"); const auto cc = [&] (int c, int v) { r.midiIn (juce::MidiMessage::controllerEvent (1, c, v)); r.flushMidi(); }; r.learn (dl, mix, MidiMap::Kind::value); cc (11, 0); cc (11, 127); r.selectScene (3); check (r.find (dl)->block->param[(size_t) mix] == 100.0f, "el pedal de expresión no salta al cambiar de escena");

        // Pulsadores: tres modos, y MIDI por nota y por cambio de programa.
        load (R"({"nombre":"x","bloques":[{"tipo":"overdrive"},{"tipo":"amp"},{"tipo":"cabina"},{"tipo":"rotatorio"}]})"); check (r.onFoot (0)->uid == uidOf ("overdrive") && r.onFoot (1)->uid == uidOf ("rotatorio") && r.onFoot (2) == nullptr, "pulsadores por defecto sin ampli ni cabina");
        r.setFootMode (FootMode::pedals); r.pressFoot (0); check (! r.onFoot (0)->block->on, "modo Pedales apaga"); r.pressFoot (1); check (r.onFoot (1)->block->on && r.onFoot (1)->block->param[0] == 2.0f, "el giratorio pasa a rápido"); r.pressFoot (1); check (r.onFoot (1)->block->param[0] == 1.0f, "y vuelve a lento");
        r.setFoot (uidOf ("amp"), 1); check (r.onFoot (1)->uid == uidOf ("amp") && r.find (uidOf ("rotatorio"))->foot < 0, "un pulsador, un bloque"); const auto feet = r.toJson(); r.loadJson (feet, true); check (r.toJson() == feet && r.onFoot (1)->uid == uidOf ("amp"), "la asignación se guarda"); r.pressFoot (6); r.pressFoot (99);
        const auto note = [&] (int n, bool on) { r.midiIn (on ? juce::MidiMessage::noteOn (1, n, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, n)); r.flushMidi(); }; const auto pc = [&] (int n) { r.midiIn (juce::MidiMessage::programChange (1, n)); r.flushMidi(); };
        r.learn (GlobalAction::footMode); note (60, true); note (60, false); check (r.actionCc (GlobalAction::footMode) == 188 && Rig::midiName (188) == "Nota 60", "aprende una nota"); note (60, true); note (60, false); check (r.footMode() == FootMode::scenes, "la nota cambia de modo una vez por pisada");
        r.learn (GlobalAction::foot6); pc (5); check (r.actionCc (GlobalAction::foot6) == 261 && Rig::midiName (261) == "PC 5", "aprende un cambio de programa"); pc (5); check (r.scene() == 5 && ! r.isLoading(), "ese PC es ahora el pulsador 6, no un preset"); pc (4); check (waitFor ([&] { return ! r.isLoading(); }) && r.currentIndex() == 4, "los demás PC siguen eligiendo preset");
        r.setFootMode (FootMode::presets); check (r.presetOnFoot (3) == 3, "banco de presets"); r.pressFoot (3); check (waitFor ([&] { return ! r.isLoading(); }) && r.currentIndex() == 3, "modo Presets carga el del pulsador"); r.loadPreset (9); waitFor ([&] { return ! r.isLoading(); }); check (r.presetOnFoot (0) == 8, "el banco sigue al preset actual");
        const auto drv = r.slots()[0].uid; r.learn (drv, -1, MidiMap::Kind::press); note (40, true); const bool was = r.find (drv)->block->on; note (40, false); note (40, true); check (r.find (drv)->block->on != was, "una nota enciende y apaga un bloque"); const auto midi = r.toJson(); r.loadJson (midi, true); check (r.mapping (r.slots()[0].uid, -1) != nullptr && r.mapping (r.slots()[0].uid, -1)->cc == 168, "el MIDI por nota se guarda");
        // Un preset de la 0.1, con cuatro escenas y sin nada de lo nuevo.
        load (R"({"formato":1,"nombre":"Antiguo","escena":1,"bloques":[{"tipo":"overdrive","escenas":[{"activo":false,"valores":{"drive":1}},{"activo":true,"valores":{"drive":2}},null,null]},{"tipo":"volumen","escenas":[{"activo":true,"valores":{"posicion":50}},null,null,null]},{"tipo":"tremolo"}],"midi":[{"cc":11,"bloque":0,"modo":"valor","parametro":"drive"}]})");
        check (r.scene() == 1 && r.slots().size() == 3 && r.slots()[0].block->param[0] == 2.0f && r.slots()[1].block->param[3] == 0.0f && r.onFoot (0) != nullptr && r.mapping (r.slots()[0].uid, 0) != nullptr, "un preset de la 0.1 se abre igual");
    }
    {   // Ediciones al azar con el audio corriendo en otro hilo: ni valores inválidos ni caminos mal cerrados.
        Engine e; e.prepare (48000, 128); Rig r (e, root, nullptr); r.loadJson (r.presets()[12].factoryJson, true); std::atomic<bool> stop { false }, ok { true }; std::atomic<int> blocks { 0 };
        std::thread audio ([&] { const auto in = guitar (2, 48000); std::vector<float> l (128), rr (128); for (size_t p = 0; ! stop; p = (p + 128) % (in.size() - 128)) { const float* i[] { in.data() + p }; float* o[] { l.data(), rr.data() }; e.process (i, 1, o, 2, 128); for (int k = 0; k < 128; ++k) if (! std::isfinite (l[(size_t) k]) || std::abs (l[(size_t) k]) > 1.0f || ! std::isfinite (rr[(size_t) k])) ok = false; if (++blocks % 8 == 0) std::this_thread::yield(); } });
        std::mt19937 rng (21); const auto& types = blockTypes(); int bad = 0; const auto closed = [&] { bool open = false; for (auto& s : r.slots()) { if (s.type->role == Role::split) { if (open) return false; open = true; } else if (s.type->role == Role::join) { if (! open) return false; open = false; } else if (s.lower && ! open) return false; } return ! open; };
        for (int k = 0; k < 600; ++k)
        {
            const int n = (int) r.slots().size(); const auto any = n > 0 ? r.slots()[rng() % (size_t) n].uid : 0u; const auto& t = types[rng() % types.size()]; const int at = (int) (rng() % (unsigned) (n + 1)); const bool low = rng() % 2 != 0;
            switch (rng() % 12)
            {
                case 0: case 1: if (n < 14) r.addBlock (t.id, at, {}, low); break; case 2: case 3: r.removeBlock (any); break; case 4: case 5: r.moveBlock (any, at, low); break; case 6: r.nudgeBlock (any, low ? 1 : -1); break;
                case 7: r.addInParallel (any); break; case 8: r.selectScene ((int) (rng() % 8)); break; case 9: r.pressBlock (any); break; case 10: r.duplicateBlock (any); break; default: if (rng() % 4 == 0) r.loadJson (r.presets()[rng() % r.presets().size()].factoryJson, true); break;
            }
            if (! closed() || (int) r.slots().size() > kMaxBlocks) ++bad; if (k % 10 == 0) { pump (1); const auto j = r.toJson(); Engine f; f.prepare (48000, 128); Rig q (f, root, nullptr); q.loadJson (j, true); if (q.toJson().length() < 10 || q.slots().size() != r.slots().size()) ++bad; }
        }
        const int done = blocks; stop = true; audio.join(); check (ok, "salida válida durante 600 ediciones (" + std::to_string (done) + " bloques de audio)"); check (bad == 0, "los caminos quedan siempre bien cerrados (" + std::to_string (bad) + " casos malos)"); check (done > 200, "el audio siguió corriendo");
    }
    root.deleteRecursively();
}
