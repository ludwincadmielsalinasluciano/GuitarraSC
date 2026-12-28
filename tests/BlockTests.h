#pragma once
#include <set>
#include "TestKit.h"

inline void blockTests()
{
    using namespace kit;
    for (auto& t : gsc::blockTypes())
    {
        const std::string id = t.id;
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            const auto in = guitar (1.2, sr);
            auto a = make (t.id, sr), b = make (t.id, sr);
            const auto one = run (*a, in, [] (size_t) { return 128; });
            std::mt19937 rng (5);
            const auto two = run (*b, in, [&] (size_t) { return 1 + (int) (rng() % 511); });
            check (finite (one.L) && finite (one.R) && peak (one.L) < 4.0f, id + ": salida acotada a " + num (sr));
            check (rms (one.L) > 0.002, id + ": deja pasar señal a " + num (sr));
            // El sonido no debe depender del tamaño de bloque de la interfaz. LFO y filtros de control van por tramos cortos.
            double diff = 0; for (size_t i = 0; i < in.size(); ++i) diff = std::max (diff, (double) std::abs (one.L[i] - two.L[i]));
            check (diff < (id == "wah" || id == "phaser" ? 0.03 : 2e-3), id + ": igual con otro tamaño de bloque a " + num (sr) + " (dif " + num (diff) + ")");
        }
        // Silencio: sin ruido propio ni desplazamiento continuo.
        { auto b = make (t.id); const auto o = run (*b, Audio (48000, 0.0f)); check (peak (o.L) < 1e-4f && peak (o.R) < 1e-4f, id + ": silencio con entrada en silencio (pico " + num (peak (o.L)) + ")"); }
        // Apagado: la señal pasa idéntica.
        { auto b = make (t.id); b->on = false; b->reset(); const auto in = guitar (0.4, 48000); const auto o = run (*b, in); double d = 0; for (size_t i = 0; i < in.size(); ++i) d = std::max (d, (double) std::abs (o.L[i] - in[i])); check (d < 1e-6, id + ": apagado no altera la señal (dif " + num (d) + ")"); }
        // Parámetros al azar, también mientras suena, incluidos los extremos.
        {
            std::mt19937 rng (11); auto b = make (t.id); const auto in = guitar (0.35, 48000, 0.9f); float worst = 0; bool ok = true;
            for (int round = 0; round < 24; ++round)
            {
                for (size_t i = 0; i < t.params.size(); ++i)
                { const auto& p = t.params[i]; const int r = (int) (rng() % 4); const float x = r == 0 ? p.min : r == 1 ? p.max : p.min + (p.max - p.min) * (float) (rng() % 1000) / 999.0f; b->param[i] = p.stepped() ? std::round (x) : x; }
                if (round % 5 == 4) b->on = ! b->on;
                const auto o = run (*b, in); ok &= finite (o.L) && finite (o.R); worst = std::max ({ worst, peak (o.L), peak (o.R) });
            }
            check (ok && worst < 40.0f, id + ": estable con parámetros al azar (pico " + num (worst) + ")");
        }
        // Encender y apagar con un seno grave no debe dar chasquidos: se mide el salto entre muestras.
        if (t.group != gsc::Group::gain && t.group != gsc::Group::amp && t.group != gsc::Group::pitch)
        {
            auto b = make (t.id); const auto in = sine (110, 0.25, 1.0, 48000); Audio out; const float natural = 0.25f * 2 * (float) gsc::kPi * 110 / 48000;
            for (size_t p = 0; p < in.size(); p += 128) { if (p % (128 * 60) == 0) b->on = ! b->on; Audio l (in.begin() + (long) p, in.begin() + (long) std::min (p + 128, in.size())), r = l; gsc::Signal s { l.data(), r.data(), (int) l.size(), false }; b->run (s); out.insert (out.end(), l.begin(), l.end()); }
            float jump = 0; for (size_t i = 4801; i < out.size(); ++i) jump = std::max (jump, std::abs (out[i] - out[i - 1]));
            check (jump < natural * 4.0f, id + ": sin chasquido al encender o apagar (salto " + num (jump / natural) + " veces el normal)");
        }
    }
    // Comportamientos concretos.
    { auto b = make ("delay", 48000, { { "tiempo", 250 }, { "repeticiones", 0 }, { "mezcla", 50 } }); Audio in (48000, 0.0f); in[100] = 1; const auto o = run (*b, in); size_t at = 0; for (size_t i = 200; i < o.L.size(); ++i) if (std::abs (o.L[i]) > std::abs (o.L[at == 0 ? 200 : at])) at = i; check (std::abs ((int) at - 100 - 12000) < 6, "delay de 250 ms cae en " + num ((double) (at - 100) / 48.0) + " ms"); }
    {   // Con figura manda el tempo, también en los lentos: una blanca a 40 BPM dura 3 s.
        gsc::Shared slow; slow.bpm = 40; auto b = make ("delay", 48000, { { "figura", 1 }, { "repeticiones", 0 }, { "mezcla", 50 } }); b->shared = &slow; b->reset(); Audio in (48000 * 4, 0.0f); in[100] = 1; const auto o = run (*b, in);
        size_t at = 200; for (size_t i = 200; i < o.L.size(); ++i) if (std::abs (o.L[i]) > std::abs (o.L[at])) at = i; check (std::abs ((int) at - 100 - 144000) < 6, "delay de blanca a 40 BPM cae en " + num ((double) (at - 100) / 48.0) + " ms");
    }
    { auto b = make ("delay", 48000, { { "repeticiones", 100 }, { "mezcla", 100 }, { "modulacion", 10 } }); bool ok = true; for (int i = 0; i < 12; ++i) { const auto o = run (*b, guitar (2, 48000, 0.9f)); ok &= finite (o.L) && peak (o.L) < 4; } check (ok, "delay al 100 % de repeticiones no se dispara"); }
    for (float space : { 0.0f, 1.0f, 2.0f, 3.0f })
    {
        auto b = make ("reverb", 48000, { { "tipo", space }, { "decaimiento", 2.0f }, { "mezcla", 100 }, { "tono", 10 }, { "modulacion", 0 }, { "predelay", 0 } });
        Audio in (48000 * 3, 0.0f); std::mt19937 rng (2); for (int i = 0; i < 4800; ++i) in[(size_t) i] = (float) (rng() % 2000) / 4000.0f - 0.25f;
        const auto o = run (*b, in); const double e1 = db (rms (o.L, 14400, 24000)), e2 = db (rms (o.L, 62400, 72000)), t60 = 60.0 * 1.0 / (e1 - e2);
        check (t60 > 1.2 && t60 < 2.6, "reverb " + num (space) + ": decae en " + num (t60) + " s de 2 pedidos");
    }
    { auto b = make ("reverb", 48000, { { "tipo", 3 }, { "decaimiento", 20 }, { "brillo", 100 }, { "mezcla", 100 }, { "modulacion", 10 } }); float p = 0; bool ok = true; for (int i = 0; i < 12; ++i) { const auto o = run (*b, guitar (2, 48000, 0.9f)); ok &= finite (o.L); p = std::max (p, peak (o.L)); } check (ok && p < 8, "reverb con brillo al máximo no se dispara (pico " + num (p) + ")"); }
    for (float semis : { -12.0f, -5.0f, 7.0f, 12.0f })
    {
        auto b = make ("tono", 48000, { { "semitonos", semis }, { "mezcla", 100 } }); const auto o = run (*b, sine (196, 0.3, 1.5, 48000)); const double f = 196 * std::pow (2.0, semis / 12.0);
        const double wanted = tone (o.L, f, 48000, 24000), total = rms (o.L, 24000) * std::sqrt (2.0);
        check (wanted > 0.75 * total && wanted > 0.2, "transpositor " + num (semis) + ": " + num (100 * wanted / total) + " % de la energía en la nota correcta");
    }
    { auto b = make ("compresor", 48000, { { "umbral", -30 }, { "relacion", 4 }, { "nivel", 0 } }); const auto o = run (*b, sine (400, 1.0, 1, 48000)); const double g = db (rms (o.L, 24000) * std::sqrt (2.0)); check (std::abs (g + 22.5) < 1.5, "compresor 4:1 a 30 dB sobre el umbral: " + num (g) + " dB (teórico −22.5)"); }
    { auto b = make ("volumen", 48000, { { "posicion", 0 } }); check (peak (run (*b, guitar (0.5, 48000)).L) < 1e-5f, "volumen en cero silencia"); }
    // Espejos de la saturación: un seno agudo con mucha ganancia no debe llenar los graves.
    for (const char* id : { "overdrive", "distorsion", "fuzz", "amp" })
    {
        auto b = make (id, 48000, {}); const int g = b->type.indexOf (std::string (id) == "amp" ? "ganancia" : std::string (id) == "fuzz" ? "fuzz" : "drive"); b->param[(size_t) g] = 8; b->reset();
        const auto o = run (*b, sine (4987, 0.25, 1, 48000)); const double main = tone (o.L, 4987, 48000, 12000); double alias = 0;
        for (int k = 3; k < 16; ++k) { double f = std::fmod (4987.0 * k, 48000.0); if (f > 24000) f = 48000 - f; if (std::fmod (f, 4987.0) < 60 || f < 60) continue; alias = std::max (alias, tone (o.L, f, 48000, 12000)); }
        check (db (alias / main) < -40, std::string (id) + ": espejos a " + num (db (alias / main)) + " dB de la nota");
    }
    // El catálogo: cada aparato dice cómo se llama aquí y de qué marca y modelo real toma la idea.
    int devices = 0;
    for (auto& t : gsc::blockTypes()) if (t.role == gsc::Role::normal)
    {
        const std::string id = t.id; std::set<std::string> names, gear; check (! t.models.empty(), id + ": tiene al menos un aparato"); devices += (int) t.models.size();
        for (auto& m : t.models)
        {
            check (*m.name != 0 && *m.maker != 0 && *m.gear != 0 && *m.note != 0, id + " «" + m.name + "»: nombre, marca, modelo y descripción"); check (names.insert (m.name).second, id + " «" + m.name + "»: nombre repetido"); check (gear.insert (std::string (m.maker) + m.gear).second, id + " «" + m.name + "»: inspiración repetida");
            if (t.models.size() > 1) check (m.body != 0 && m.light != 0, id + " «" + m.name + "»: colores propios");
        }
        if (const int at = t.modelParam(); t.models.size() > 1) { check (at >= 0 && t.params[(size_t) at].choices.size() == t.models.size() && t.params[(size_t) at].max == (float) t.models.size() - 1, id + ": el control elige entre todos sus aparatos"); auto b = make (t.id, 48000, {}); b->param[(size_t) at] = (float) t.models.size() - 1; check (b->model() == &t.models.back(), id + ": el bloque sabe cuál lleva puesto"); }
    }
    check (devices >= 120, "el catálogo tiene " + std::to_string (devices) + " aparatos");
}
