#pragma once
#include "EngineTests.h"
#include "engine/Rig.h"

inline void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
template <class Fn> bool waitFor (Fn&& f, int ms = 4000) { for (int t = 0; t < ms; t += 10) { if (f()) return true; pump (10); } return f(); }

inline void presetTests()
{
    using namespace kit; using namespace gsc;
    const auto root = juce::File::createTempFile ("gsc_prueba"); root.createDirectory();
    {
        Engine e; e.prepare (48000, 128); Rig r (e, root, nullptr); const auto in = guitar (3, 48000);
        check (r.presets().size() == factoryPresets().size(), "lista de fábrica");
        for (auto& p : r.presets())
        {
            check (r.loadJson (p.factoryJson, true) && ! r.slots().empty(), "carga " + p.name.toStdString()); drive (e, Audio (9600, 0.0f)); const auto o = drive (e, in);
            const double level = db (rms (o.L, 24000)); std::printf ("  %-24s rms %.1f dB  pico %.1f dB\n", p.name.toRawUTF8(), level, db (peak (o.L)));
            if (! p.name.contains ("NAM")) check (std::abs (level + 23) < 1.2, "sonoridad de " + p.name.toStdString() + ": " + num (level) + " dB");
            const auto before = r.toJson(); r.loadJson (before, true); check (r.toJson() == before, "ida y vuelta de " + p.name.toStdString());
        }
        // Todos los identificadores escritos en los presets existen: un error de tecleo se ignoraría en silencio.
        for (auto& p : r.presets()) { const auto j = juce::JSON::parse (p.factoryJson); for (auto& b : *j["bloques"].getArray()) { const auto* t = findBlockType (b["tipo"].toString().toStdString()); check (t != nullptr, "tipo " + b["tipo"].toString().toStdString()); const auto look = [&] (const juce::var& v) { if (auto* o = v.getProperty ("valores", {}).getDynamicObject()) for (auto& x : o->getProperties()) check (t->indexOf (x.name.toString().toRawUTF8()) >= 0, p.name.toStdString() + ": " + x.name.toString().toStdString()); }; look (b); if (auto* s = b["escenas"].getArray()) for (auto& v : *s) if (v.isObject()) look (v); } }
    }
    {
        Engine e; e.prepare (48000, 128); Rig r (e, root, nullptr);
        r.loadJson (r.presets()[2].factoryJson, true); const auto od = r.slots()[1].uid; check (! r.find (od)->block->on, "escena A con el overdrive apagado");
        r.selectScene (1); check (r.find (od)->block->on, "escena B lo enciende"); r.setParam (od, 0, 7); r.selectScene (0); check (std::abs (r.find (od)->block->param[0] - 2.5f) < 1e-3, "la escena A conserva sus valores"); r.selectScene (1); check (std::abs (r.find (od)->block->param[0] - 7) < 1e-3, "la escena B recuerda el cambio");
        r.selectScene (3); check (std::abs (r.find (od)->block->param[0] - 7) < 1e-3, "una escena nueva copia la actual");
        // Editar la cadena.
        const auto n = r.slots().size(); const auto id = r.addBlock ("fuzz", 0); check (r.slots().size() == n + 1 && r.slots()[0].uid == id, "agrega al principio"); r.moveBlock (id, 3); check (r.slots()[3].uid == id, "mueve"); const auto copy = r.duplicateBlock (id); check (r.slots()[4].uid == copy, "duplica"); r.removeBlock (id); r.removeBlock (copy); check (r.slots().size() == n && r.isModified(), "elimina");
        // Un bloque puede pedirse ya con su aparato: «tipo#número».
        const auto fifth = r.addBlock ("overdrive#4", 0); check (fifth != 0 && std::string (r.find (fifth)->block->model()->maker) == "BOSS" && std::string (r.find (fifth)->block->model()->name) == "Amarillo", "overdrive#4 es el quinto"); { const auto twin = r.duplicateBlock (fifth); check (r.find (twin)->block->model() == r.find (fifth)->block->model(), "la copia conserva el aparato"); r.removeBlock (twin); }
        { const auto json = r.toJson(); Rig again (e, root, nullptr); again.loadJson (json, true); check (std::string (again.slots()[0].block->model()->name) == "Amarillo", "el preset recuerda el aparato"); } r.removeBlock (fifth);
        { const auto far = r.addBlock ("fuzz#99", 0); check (r.find (far)->block->model() == &r.find (far)->type->models.back(), "un número de más se queda en el último"); r.removeBlock (far); }
        while (r.canAdd()) r.addBlock ("eq", 0);
        check (r.addBlock ("eq", 0) == 0 && (int) r.slots().size() == kMaxBlocks, "respeta el máximo de bloques");
        // MIDI: aprender, mover, alternar, Program Change.
        r.loadJson (r.presets()[0].factoryJson, true); const auto amp = r.slots()[1].uid; const auto cc = [&] (int c, int v) { r.midiIn (juce::MidiMessage::controllerEvent (1, c, v)); r.flushMidi(); };
        r.learn (amp, 1, MidiMap::Kind::value); cc (11, 64); check (r.mapping (amp, 1) != nullptr && r.mapping (amp, 1)->cc == 11, "aprende el CC 11"); cc (11, 127); check (r.find (amp)->block->param[1] == 10.0f, "CC al máximo"); cc (11, 0); check (r.find (amp)->block->param[1] == 0.0f, "CC al mínimo");
        r.learn (amp, -1, MidiMap::Kind::press); cc (20, 127); cc (20, 0); cc (20, 127); check (! r.find (amp)->block->on, "pulsador apaga"); cc (20, 0); check (! r.find (amp)->block->on, "soltar no cambia"); cc (20, 127); check (r.find (amp)->block->on, "pulsador enciende");
        r.learn (GlobalAction::foot2); cc (30, 127); cc (30, 0); cc (30, 127); check (r.scene() == 1, "acción global cambia de escena");
        // Guardar, listar, volver a cargar con el MIDI incluido y borrar.
        check (! r.save(), "un preset de fábrica no se sobrescribe"); check (r.saveAs (juce::String::fromUTF8 ("Mi señal ñ/1"), "Pruebas") && ! r.isModified(), "guarda con acentos y barra"); const auto saved = r.currentIndex(); check (saved >= 0 && ! r.presets()[(size_t) saved].isFactory(), "queda en la lista");
        r.midiIn (juce::MidiMessage::programChange (1, saved + 1)); r.flushMidi(); check (waitFor ([&] { return ! r.isLoading() && r.name() != juce::String::fromUTF8 ("Mi señal ñ/1"); }), "Program Change cambia de preset");
        r.loadPreset (saved); check (waitFor ([&] { return ! r.isLoading() && r.name() == juce::String::fromUTF8 ("Mi señal ñ/1"); }), "recarga el guardado"); check (r.scene() == 1 && r.mapping (r.slots()[1].uid, 1) != nullptr, "recupera escena y MIDI");
        // Cambios muy rápidos: gana el último y nada se rompe.
        for (int i = 0; i < 40; ++i) { r.loadPreset (i % 12); if (i % 4 == 0) { drive (e, Audio (256, 0.01f)); pump (1); } } check (waitFor ([&] { return ! r.isLoading(); }) && r.name() == r.presets()[3].name, "cambios rápidos: queda el último");
        // Archivos: importar, usar, faltar.
        juce::Array<juce::File> got; check (r.importFiles ({ juce::String (GSC_NAM_MODELS) + "/A2.nam", juce::String (GSC_NAM_MODELS) + "/A2.nam" }, &got) == 2 && r.files (FileKind::nam).size() == 1, "importar dos veces no duplica");
        const auto nam = r.addBlock ("nam", 0, got[0]); check (waitFor ([&] { return r.find (nam)->block->file.loaded; }), "la captura se carga en segundo plano"); check (r.find (nam)->file == "NAM/A2.nam", "ruta relativa a la biblioteca");
        const auto json = r.toJson(); got[0].deleteFile(); r.loadJson (json, true); check (r.slots()[0].problem.contains ("A2.nam"), "avisa del archivo que falta"); check (rms (drive (e, guitar (0.5, 48000)).L) > 0.0005, "y la señal sigue pasando");
        // JSON roto o de otra versión.
        const auto same = r.toJson(); check (! r.loadJson ("{roto", true) && r.toJson() == same, "un JSON roto no toca lo que suena"); r.loadJson (R"({"nombre":"x","bloques":[{"tipo":"futuro"},{"tipo":"amp","valores":{"ganancia":999,"voz":1.4}}]})", true); check (r.slots().size() == 1 && r.slots()[0].block->param[1] == 10.0f && r.slots()[0].block->param[0] == 1.0f, "ignora bloques desconocidos y acota valores");
        r.reprepare (96000, 256); check (finite (drive (e, guitar (0.5, 96000), 256).L), "cambio de frecuencia de muestreo");
    }
    root.deleteRecursively();
}
