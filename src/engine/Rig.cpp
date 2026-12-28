#include "Rig.h"

namespace gsc
{
namespace
{
std::atomic<std::uint32_t> nextUid { 1 };
constexpr const char* kindNames[] = { "valor", "pulsar", "interruptor" };

float clampParam (const ParamInfo& p, double v)
{
    if (! std::isfinite (v)) return p.def;
    const auto x = std::clamp ((float) v, p.min, p.max);
    return p.stepped() ? std::round (x) : x;
}
SceneState snapshot (const Block& b)
{
    SceneState s; s.on = b.on.load();
    for (size_t i = 0; i < s.values.size(); ++i) s.values[i] = b.param[i].load();
    return s;
}
void apply (Block& b, const SceneState& s)
{
    for (size_t i = 0; i < b.type.params.size(); ++i) b.param[i] = s.values[i];
    b.on = s.on;
}

// Cada separar tiene su unir y no se anidan.
bool routed (const std::vector<Slot>& c)
{
    bool open = false;
    for (auto& s : c)
    {
        if (s.type->role == Role::split) { if (open) return false; open = true; }
        if (s.type->role == Role::join) { if (! open) return false; open = false; }
    }
    return ! open;
}
// Orden único entre separar y unir: primero el camino A, después el B. Fuera de ahí no hay camino B.
void tidy (std::vector<Slot>& c)
{
    for (size_t i = 0; i < c.size(); ++i)
    {
        c[i].lower = false; if (c[i].type->role != Role::split) continue;
        size_t j = i + 1; while (j < c.size() && c[j].type->role != Role::join) ++j;
        std::stable_partition (c.begin() + (long) i + 1, c.begin() + (long) j, [] (auto& s) { return ! s.lower; });
        if (j < c.size()) c[j].lower = false; i = j;
    }
}
// Un acorde sostenido o una medición no deben perderse al cambiar de escena.
bool startsFixed (const BlockType& t) { return std::strcmp (t.id, "sostener") == 0 || std::strcmp (t.id, "igualar") == 0; }
bool wantsFoot (const BlockType& t) { return t.group != Group::amp && t.group != Group::cab && t.role != Role::split; }
} // namespace

static juce::String dataOverride() { return juce::SystemStats::getEnvironmentVariable ("GUITARRASC_DATOS", {}); }
juce::File defaultLibrary()
{
    const auto other = dataOverride(); if (juce::File::isAbsolutePath (other)) return juce::File (other).getChildFile ("Biblioteca");
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("GuitarraSC");
}
juce::PropertiesFile::Options settingsOptions (const juce::String& name)
{
    const auto other = dataOverride(); juce::PropertiesFile::Options o; o.applicationName = name; o.folderName = juce::File::isAbsolutePath (other) ? other : juce::String ("GuitarraSC");
    o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support"; o.millisecondsBeforeSaving = 1500; return o;
}

Rig::Rig (Engine& e, juce::File library, juce::PropertiesFile* settingsFile) : engine (e), root (std::move (library)), props (settingsFile)
{
    for (auto* sub : { "Presets", "NAM", "IR", "Referencias", "Grabaciones" }) root.getChildFile (sub).createDirectory();
    actions.fill (-1);
    if (props != nullptr)
        for (size_t i = 0; i < actions.size(); ++i) actions[i] = props->getIntValue ("midi_accion_" + juce::String ((int) i), -1);
    if (props != nullptr) feet = (FootMode) std::clamp (props->getIntValue ("modo_pedalera", (int) FootMode::scenes), 0, 2);
    reloadList();
    startTimer (10);
}

Rig::~Rig() { *alive = false; stopTimer(); pool.removeAllJobs (true, 10000); }

// ----------------------------------------------------------------------------- Presets
void Rig::reloadList()
{
    juce::File keep = juce::isPositiveAndBelow (index, (int) list.size()) ? list[(size_t) index].file : juce::File();
    const auto keepName = juce::isPositiveAndBelow (index, (int) list.size()) ? list[(size_t) index].name : juce::String();
    const bool keepFactory = juce::isPositiveAndBelow (index, (int) list.size()) && list[(size_t) index].isFactory();

    list.clear();
    auto found = root.getChildFile ("Presets").findChildFiles (juce::File::findFiles, true, "*.gsc");
    for (auto& f : found)
    {
        const auto j = juce::JSON::parse (f);
        if (j.isObject()) list.push_back ({ j.getProperty ("nombre", f.getFileNameWithoutExtension()).toString(), j.getProperty ("grupo", "").toString(), f, {} });
    }
    std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
    for (auto& [name, json] : factoryPresets())
    {
        const auto text = u8 (json);
        list.push_back ({ u8 (name), juce::JSON::parse (text).getProperty ("grupo", "").toString(), {}, text });
    }
    index = -1;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].isFactory() == keepFactory && (keepFactory ? list[(size_t) i].name == keepName : keep != juce::File() && list[(size_t) i].file == keep)) index = i;
    notify ([] (auto& l) { l.presetChanged(); });
}

void Rig::loadPreset (int newIndex)
{
    if (! juce::isPositiveAndBelow (newIndex, (int) list.size())) return;
    const auto& entry = list[(size_t) newIndex];
    const auto json = entry.isFactory() ? entry.factoryJson : entry.file.loadFileAsString();
    if (! juce::JSON::parse (json).isObject())
    {
        notify ([&] (auto& l) { l.rigMessage (u8 ("No se pudo leer el preset ") + entry.name); });
        return;
    }
    index = newIndex;
    if (props != nullptr) props->setValue ("ultimo_preset", entry.name);
    loadJson (json, false);
}

void Rig::step (int delta)
{
    if (list.empty()) return;
    const int n = (int) list.size();
    loadPreset (index < 0 ? 0 : (index + delta + n) % n);
}

void Rig::newPreset()
{
    index = -1;
    loadJson (u8 (R"({"nombre":"Preset nuevo","grupo":"","bloques":[{"tipo":"amp"},{"tipo":"cabina"}]})"), false);
}

Rig::Draft Rig::parse (const juce::String& json, double sr, const juce::File& root, const Shared* shared)
{
    Draft d;
    const auto j = juce::JSON::parse (json);
    if (! j.isObject()) return d;
    d.name = j.getProperty ("nombre", "Sin nombre").toString();
    d.group = j.getProperty ("grupo", "").toString();
    d.bpm = std::clamp ((float) (double) j.getProperty ("bpm", 120.0), 30.0f, 300.0f);
    d.level = std::clamp ((float) (double) j.getProperty ("volumen", 0.0), -40.0f, 12.0f);
    d.scene = std::clamp ((int) j.getProperty ("escena", 0), 0, kScenes - 1);

    if (const auto* names = j.getProperty ("nombres_escena", {}).getArray())
        for (int i = 0; i < std::min (kScenes, names->size()); ++i) d.sceneNames[(size_t) i] = names->getReference (i).toString().substring (0, 24);

    bool feetGiven = false;
    std::vector<std::uint32_t> uids;                    // un bloque desconocido deja un hueco para no descolocar el MIDI
    if (const auto* blocks = j.getProperty ("bloques", {}).getArray())
        for (const auto& b : *blocks)
        {
            uids.push_back (0);
            const auto* type = findBlockType (b.getProperty ("tipo", "").toString().toStdString());
            if (type == nullptr || (int) d.slots.size() >= kMaxBlocks) continue;
            Slot s; s.uid = nextUid++; s.type = type; s.file = b.getProperty ("archivo", "").toString(); s.lower = b.getProperty ("camino", "").toString() == "B"; s.fixed = (bool) b.getProperty ("fijo", startsFixed (*type));
            if (b.hasProperty ("pulsador")) { feetGiven = true; const int foot = (int) b["pulsador"] - 1; if (juce::isPositiveAndBelow (foot, kFeet) && std::none_of (d.slots.begin(), d.slots.end(), [&] (auto& o) { return o.foot == foot; })) s.foot = foot; }
            uids.back() = s.uid;
            const auto file = s.file.isEmpty() ? juce::File() : juce::File::isAbsolutePath (s.file) ? juce::File (s.file) : root.getChildFile (s.file);
            s.block = build (*type, file, sr, shared, s.problem);
            s.block->uid = s.uid;
            if (const auto* memory = b.getProperty ("memoria", {}).getArray()) { std::vector<float> m; for (auto& x : *memory) m.push_back ((float) (double) x); s.block->restore (m); }

            const auto base = snapshot (*s.block);
            const auto read = [&] (const juce::var& v)
            {
                SceneState st = base; st.on = type->role == Role::split || (bool) v.getProperty ("activo", true);
                const auto values = v.getProperty ("valores", {});
                for (size_t i = 0; i < type->params.size(); ++i)
                    if (values.hasProperty (type->params[i].id)) st.values[i] = clampParam (type->params[i], (double) values[type->params[i].id]);
                if (std::strcmp (type->id, "sostener") == 0) st.values[(size_t) type->stompParam()] = type->rest;      // el acorde retenido no se guarda: al cargar no habría nada que sostener
                return st;
            };
            if (const auto* scenes = b.getProperty ("escenas", {}).getArray())
                for (int i = 0; i < std::min (kScenes, scenes->size()); ++i)
                    if (scenes->getReference (i).isObject()) s.scenes[(size_t) i] = read (scenes->getReference (i));
            if (! s.scenes[(size_t) d.scene]) s.scenes[(size_t) d.scene] = read (b);        // forma corta: valores en el propio bloque
            apply (*s.block, *s.scenes[(size_t) d.scene]);
            s.block->reset();
            d.slots.push_back (std::move (s));
        }
    if (! routed (d.slots)) d.slots.erase (std::remove_if (d.slots.begin(), d.slots.end(), [] (auto& s) { return s.type->role != Role::normal; }), d.slots.end());
    tidy (d.slots);
    if (! feetGiven) { int next = 0; for (auto& s : d.slots) if (next < kFeet && wantsFoot (*s.type)) s.foot = next++; }
    if (const auto* midi = j.getProperty ("midi", {}).getArray())
        for (const auto& m : *midi)
        {
            const int at = m.getProperty ("bloque", -1), cc = m.getProperty ("cc", -1);
            if (! juce::isPositiveAndBelow (at, (int) uids.size()) || uids[(size_t) at] == 0 || ! juce::isPositiveAndBelow (cc, 384)) continue;
            MidiMap map; map.cc = cc; map.uid = uids[(size_t) at];
            const auto id = m.getProperty ("parametro", "").toString();
            for (auto& s : d.slots) if (s.uid == map.uid) map.param = id.isEmpty() ? -1 : s.type->indexOf (id.toRawUTF8());
            if (id.isNotEmpty() && map.param < 0) continue;
            for (int k = 0; k < 3; ++k) if (m.getProperty ("modo", "valor").toString() == kindNames[k]) map.kind = (MidiMap::Kind) k;
            d.maps.push_back (map);
        }
    d.ok = true;
    return d;
}

std::shared_ptr<Block> Rig::build (const BlockType& type, const juce::File& file, double sr, const Shared* shared, juce::String& problem)
{
    auto b = type.create (type);
    b->shared = shared;
    problem = {};
    if (type.file != FileKind::none && file != juce::File())
    {
        std::string error;
        if (! file.existsAsFile()) problem = u8 ("Falta el archivo ") + file.getFileName();
        else if (! b->load (std::filesystem::path (file.getFullPathName().toWideCharPointer()), error)) problem = u8 (error);
        if (b->file.title.empty()) b->file.title = file.getFileNameWithoutExtension().toStdString();
    }
    b->prepare (sr, kMaxBlockSize);
    return b;
}

bool Rig::loadJson (const juce::String& json, bool wait)
{
    const int mine = ++ticket;
    const double sr = engine.sampleRate();
    if (wait)
    {
        auto d = parse (json, sr, root, &engine.shared);
        if (! d.ok) return false;
        install (std::move (d));
        return true;
    }
    loading = true;
    auto* self = this;
    pool.removeAllJobs (false, 0);                      // los presets que aún no empezaron a cargar ya no interesan
    pool.addJob ([self, json, sr, mine, ok = std::weak_ptr<bool> (alive), folder = root, shared = &engine.shared]
    {
        auto d = std::make_shared<Draft> (parse (json, sr, folder, shared));
        juce::MessageManager::callAsync ([self, d, mine, ok]
        {
            const auto living = ok.lock();
            if (living == nullptr || ! *living || self->ticket != mine) return;
            self->loading = false;
            if (d->ok) self->install (std::move (*d));
        });
    });
    return true;
}

void Rig::install (Draft&& d)
{
    loading = false;
    chain = std::move (d.slots); maps = std::move (d.maps);
    presetName = d.name; presetGroup = d.group; levelDb = d.level; sceneIndex = d.scene; sceneNames = d.sceneNames;
    engine.shared.bpm = d.bpm;
    for (auto& s : chain) if (std::abs (s.block->sampleRate() - engine.sampleRate()) > 0.5) s.block->prepare (engine.sampleRate(), kMaxBlockSize);
    modified = false;
    publish();
    notify ([] (auto& l) { l.chainChanged(); });
    notify ([] (auto& l) { l.presetChanged(); });
    for (auto& s : chain) if (s.problem.isNotEmpty()) { const auto text = s.problem; notify ([&] (auto& l) { l.rigMessage (text); }); break; }
}

void Rig::publish()
{
    auto c = std::make_unique<Chain>();
    for (auto& s : chain) { c->blocks.push_back (s.block); c->lower.push_back (s.lower ? 1 : 0); }
    c->level = dbToGain (levelDb);
    engine.publish (std::move (c));
}

void Rig::reprepare (double sampleRate, int blockSize)
{
    engine.prepare (sampleRate, blockSize);
    for (auto& s : chain) if (std::abs (s.block->sampleRate() - sampleRate) > 0.5) s.block->prepare (sampleRate, kMaxBlockSize);
}

juce::String Rig::toJson() const
{
    const auto object = [] { return new juce::DynamicObject(); };
    auto* o = object();
    o->setProperty ("formato", 1); o->setProperty ("nombre", presetName); o->setProperty ("grupo", presetGroup);
    o->setProperty ("bpm", std::round (bpm() * 10.0) / 10.0); o->setProperty ("volumen", std::round (levelDb * 100.0) / 100.0); o->setProperty ("escena", sceneIndex);
    if (std::any_of (sceneNames.begin(), sceneNames.end(), [] (auto& n) { return n.isNotEmpty(); })) { juce::Array<juce::var> names; for (auto& n : sceneNames) names.add (n); o->setProperty ("nombres_escena", names); }
    juce::Array<juce::var> blocks;
    for (auto& s : chain)
    {
        auto* b = object(); b->setProperty ("tipo", u8 (s.type->id)); if (s.file.isNotEmpty()) b->setProperty ("archivo", s.file);
        if (s.lower) b->setProperty ("camino", "B"); b->setProperty ("pulsador", s.foot + 1); if (s.fixed != startsFixed (*s.type)) b->setProperty ("fijo", s.fixed);
        if (const auto memory = s.block->memory(); ! memory.empty()) { juce::Array<juce::var> m; for (float x : memory) m.add (std::round (x * 100.0) / 100.0); b->setProperty ("memoria", m); }
        juce::Array<juce::var> scenes;
        for (int i = 0; i < kScenes; ++i)
        {
            const auto st = i == sceneIndex ? std::optional<SceneState> (snapshot (*s.block)) : s.scenes[(size_t) i];
            if (! st) { scenes.add (juce::var()); continue; }
            auto* sc = object(); auto* v = object();
            for (size_t k = 0; k < s.type->params.size(); ++k) v->setProperty (s.type->params[k].id, std::round (st->values[k] * 1000.0) / 1000.0);
            sc->setProperty ("activo", st->on); sc->setProperty ("valores", juce::var (v)); scenes.add (juce::var (sc));
        }
        b->setProperty ("escenas", scenes); blocks.add (juce::var (b));
    }
    o->setProperty ("bloques", blocks);
    juce::Array<juce::var> midi;
    for (auto& m : maps)
    {
        const int at = position (m.uid); if (at < 0) continue;
        auto* e = object(); e->setProperty ("cc", m.cc); e->setProperty ("bloque", at); e->setProperty ("modo", kindNames[(int) m.kind]);
        if (m.param >= 0) e->setProperty ("parametro", chain[(size_t) at].type->params[(size_t) m.param].id);
        midi.add (juce::var (e));
    }
    if (! midi.isEmpty()) o->setProperty ("midi", midi);
    return juce::JSON::toString (juce::var (o));
}

bool Rig::save()
{
    if (! juce::isPositiveAndBelow (index, (int) list.size()) || list[(size_t) index].isFactory()) return false;
    if (! list[(size_t) index].file.replaceWithText (toJson())) { notify ([] (auto& l) { l.rigMessage (u8 ("No se pudo guardar el preset")); }); return true; }
    modified = false;
    notify ([] (auto& l) { l.presetChanged(); });
    return true;
}

bool Rig::saveAs (const juce::String& newName, const juce::String& newGroup)
{
    const auto clean = newName.trim();
    if (clean.isEmpty()) return false;
    presetName = clean; presetGroup = newGroup.trim();
    const auto f = root.getChildFile ("Presets").getChildFile (juce::File::createLegalFileName (clean) + ".gsc").getNonexistentSibling();
    if (! f.replaceWithText (toJson())) { notify ([] (auto& l) { l.rigMessage (u8 ("No se pudo guardar el preset")); }); return false; }
    modified = false;
    reloadList();
    for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].file == f) index = i;
    if (props != nullptr) props->setValue ("ultimo_preset", presetName);
    notify ([] (auto& l) { l.presetChanged(); });
    return true;
}

bool Rig::deletePreset (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) list.size()) || list[(size_t) i].isFactory()) return false;
    if (! list[(size_t) i].file.moveToTrash()) return false;
    if (i == index) { index = -1; modified = true; }
    reloadList();
    return true;
}

bool Rig::importPreset (const juce::File& f)
{
    if (! juce::JSON::parse (f).isObject()) return false;
    auto target = root.getChildFile ("Presets").getChildFile (f.getFileName());
    if (target == f) return true;
    target = target.getNonexistentSibling();
    if (! f.copyFileTo (target)) return false;
    reloadList();
    for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].file == target) loadPreset (i);
    return true;
}

juce::String Rig::stateToSave() const { return toJson(); }
void Rig::restoreState (const juce::String& json) { index = -1; const auto j = juce::JSON::parse (json).getProperty ("nombre", "").toString(); for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i].name == j) { index = i; break; } loadJson (json, true); }

// ----------------------------------------------------------------------------- Cadena
int Rig::position (std::uint32_t uid) const noexcept { for (size_t i = 0; i < chain.size(); ++i) if (chain[i].uid == uid) return (int) i; return -1; }
Slot* Rig::find (std::uint32_t uid) noexcept { const int i = position (uid); return i < 0 ? nullptr : &chain[(size_t) i]; }

void Rig::touch() { if (! modified) { modified = true; notify ([] (auto& l) { l.presetChanged(); }); } }

int Rig::freeFoot (const BlockType& t) const noexcept
{
    if (wantsFoot (t)) for (int i = 0; i < kFeet; ++i) if (onFoot (i) == nullptr) return i;
    return -1;
}

std::pair<int, int> Rig::section (int at) const noexcept
{
    int open = -1; for (int i = 0; i < std::min (at, (int) chain.size()); ++i) { if (chain[(size_t) i].type->role == Role::split) open = i; if (chain[(size_t) i].type->role == Role::join) open = -1; }
    if (open >= 0) for (int i = at; i < (int) chain.size(); ++i) if (chain[(size_t) i].type->role == Role::join) return { open, i };
    return { -1, -1 };
}

std::uint32_t Rig::addBlock (const juce::String& typeId, int at, const juce::File& file, bool lower)
{
    const auto* type = findBlockType (typeId.upToFirstOccurrenceOf ("#", false, false).toStdString()); const int model = typeId.contains ("#") ? typeId.fromFirstOccurrenceOf ("#", false, false).getIntValue() : -1; const bool pair = type != nullptr && type->role != Role::normal;
    if (type == nullptr || ! canAdd (pair ? 2 : 1)) return 0;
    at = std::clamp (at, 0, (int) chain.size());
    if (pair && section (at).first >= 0) { notify ([] (auto& l) { l.rigMessage (u8 ("Dentro de un camino no se puede abrir otro")); }); return 0; }
    std::uint32_t uid = 0;
    const auto insert = [&] (const BlockType& t, int where)
    {
        Slot s; s.uid = nextUid++; s.type = &t; s.lower = lower; s.foot = freeFoot (t); s.fixed = startsFixed (t);
        s.block = build (t, {}, engine.sampleRate(), &engine.shared, s.problem); s.block->uid = s.uid;
        if (const int p = t.modelParam(); p >= 0 && model >= 0) { s.block->param[(size_t) p] = clampParam (t.params[(size_t) p], (float) model); s.block->prepare (engine.sampleRate(), kMaxBlockSize); }      // ya en su modelo, sin deslizarse desde otro
        for (int i = 0; i < kScenes; ++i) if (sceneUsed (i)) s.scenes[(size_t) i] = snapshot (*s.block);
        if (uid == 0) uid = s.uid;
        chain.insert (chain.begin() + where, std::move (s));
    };
    if (pair) { insert (*findBlockType ("separar"), at); insert (*findBlockType ("unir"), at + 1); } else insert (*type, at);
    tidy (chain);
    if (file != juce::File()) setFile (uid, file);
    publish(); touch();
    notify ([] (auto& l) { l.chainChanged(); });
    return uid;
}

std::uint32_t Rig::addInParallel (std::uint32_t uid)
{
    const int at = position (uid); if (at < 0 || ! canAdd (3) || section (at).first >= 0 || chain[(size_t) at].type->role != Role::normal) return 0;
    if (addBlock ("separar", at) == 0) return 0;
    moveBlock (uid, at + 1);                    // queda separar, bloque, unir
    const auto copy = duplicateBlock (uid); if (copy != 0) moveBlock (copy, at + 2, true);
    return copy;
}

void Rig::removeBlock (std::uint32_t uid)
{
    const int at = position (uid); if (at < 0) return;
    std::vector<std::uint32_t> gone { uid };
    if (const auto role = chain[(size_t) at].type->role; role != Role::normal)       // separar y unir se van juntos; lo de dentro se queda en fila
        for (int i = at, d = role == Role::split ? 1 : -1; juce::isPositiveAndBelow (i, (int) chain.size()); i += d)
            if (i != at && chain[(size_t) i].type->role != Role::normal) { gone.push_back (chain[(size_t) i].uid); break; }
    const auto isGone = [&] (std::uint32_t id) { return std::find (gone.begin(), gone.end(), id) != gone.end(); };
    chain.erase (std::remove_if (chain.begin(), chain.end(), [&] (auto& s) { return isGone (s.uid); }), chain.end());
    maps.erase (std::remove_if (maps.begin(), maps.end(), [&] (auto& m) { return isGone (m.uid); }), maps.end());
    tidy (chain); publish(); touch();
    notify ([] (auto& l) { l.chainChanged(); });
}

bool Rig::commitOrder (std::vector<Slot>&& before)
{
    if (! routed (chain)) { chain = std::move (before); return false; }
    tidy (chain);
    if (std::equal (chain.begin(), chain.end(), before.begin(), before.end(), [] (auto& a, auto& b) { return a.uid == b.uid && a.lower == b.lower; })) return false;
    publish(); touch();
    notify ([] (auto& l) { l.chainChanged(); });
    return true;
}

void Rig::moveBlock (std::uint32_t uid, int to, bool lower)
{
    const int from = position (uid); to = std::clamp (to, 0, (int) chain.size() - 1);
    if (from < 0) return;
    auto before = chain;
    chain[(size_t) from].lower = lower;
    if (from < to) std::rotate (chain.begin() + from, chain.begin() + from + 1, chain.begin() + to + 1);
    else           std::rotate (chain.begin() + to, chain.begin() + from, chain.begin() + from + 1);
    commitOrder (std::move (before));
}

void Rig::nudgeBlock (std::uint32_t uid, int dir)
{
    const int at = position (uid); if (at < 0 || ! juce::isPositiveAndBelow (at + dir, (int) chain.size())) return;
    const auto& s = chain[(size_t) at]; const auto [open, close] = section (at);
    if (s.type->role != Role::normal || open < 0) { moveBlock (uid, at + dir); return; }
    const auto& other = chain[(size_t) (at + dir)];
    if (other.type->role == Role::normal && other.lower == s.lower) moveBlock (uid, at + dir, s.lower);
    else moveBlock (uid, dir > 0 ? close : open);           // último o primero de su camino: sale
}

std::uint32_t Rig::duplicateBlock (std::uint32_t uid)
{
    const int at = position (uid); if (at < 0 || ! canAdd() || chain[(size_t) at].type->role != Role::normal) return 0;
    const auto original = chain[(size_t) at];
    const auto copy = addBlock (u8 (original.type->id), at + 1, original.file.isEmpty() ? juce::File() : resolve (original.file), original.lower);
    if (auto* s = find (copy)) { s->scenes = original.scenes; apply (*s->block, snapshot (*original.block)); s->block->restore (original.block->memory()); }
    return copy;
}

void Rig::setFile (std::uint32_t uid, const juce::File& file)
{
    auto* s = find (uid); if (s == nullptr || s->type->file == FileKind::none) return;
    s->file = file == juce::File() ? juce::String() : stored (file);
    touch();
    // Se construye un bloque nuevo aparte y sustituye al anterior cuando está listo; mientras tanto sigue sonando el de antes.
    auto* self = this; const auto* type = s->type; const double sr = engine.sampleRate(); const auto wanted = s->file;
    pool.addJob ([self, uid, file, type, sr, wanted, ok = std::weak_ptr<bool> (alive), shared = &engine.shared]
    {
        auto problem = std::make_shared<juce::String>();
        auto b = build (*type, file, sr, shared, *problem);
        juce::MessageManager::callAsync ([self, uid, b, problem, wanted, ok]
        {
            const auto living = ok.lock(); if (living == nullptr || ! *living) return;
            auto* slot = self->find (uid); if (slot == nullptr || slot->file != wanted) return;
            apply (*b, snapshot (*slot->block)); b->restore (slot->block->memory()); b->uid = uid;
            if (std::abs (b->sampleRate() - self->engine.sampleRate()) > 0.5) b->prepare (self->engine.sampleRate(), kMaxBlockSize); else b->reset();
            slot->block = b; slot->problem = *problem;
            self->publish();
            self->notify ([] (auto& l) { l.chainChanged(); });
            if (problem->isNotEmpty()) self->notify ([&] (auto& l) { l.rigMessage (*problem); });
        });
    });
}

void Rig::setParam (std::uint32_t uid, int param, float value)
{
    if (auto* s = find (uid); s != nullptr && juce::isPositiveAndBelow (param, (int) s->type->params.size()))
    { s->block->param[(size_t) param] = clampParam (s->type->params[(size_t) param], value); touch(); }
}
void Rig::setOn (std::uint32_t uid, bool on) { if (auto* s = find (uid); s != nullptr && s->type->role != Role::split) { s->block->on = on; touch(); } }

// ----------------------------------------------------------------------------- Escenas y tempo
void Rig::storeScene() { for (auto& s : chain) s.scenes[(size_t) sceneIndex] = snapshot (*s.block); }

void Rig::selectScene (int i)
{
    if (! juce::isPositiveAndBelow (i, kScenes) || i == sceneIndex) return;
    storeScene();
    sceneIndex = i;
    // Una escena sin estrenar empieza como copia de la que estaba sonando.
    for (auto& s : chain)
    {
        auto& st = s.scenes[(size_t) i]; const auto before = snapshot (*s.block);
        if (! st || s.fixed) { st = before; continue; }
        for (auto& m : maps) if (m.uid == s.uid && m.param >= 0 && m.moved) st->values[(size_t) m.param] = before.values[(size_t) m.param];
        apply (*s.block, *st);
    }
    notify ([] (auto& l) { l.presetChanged(); });
}

void Rig::setSceneName (int i, const juce::String& n) { if (! juce::isPositiveAndBelow (i, kScenes)) return; sceneNames[(size_t) i] = n.trim().substring (0, 24); touch(); notify ([] (auto& l) { l.presetChanged(); }); }
void Rig::copySceneTo (int i)
{
    if (! juce::isPositiveAndBelow (i, kScenes) || i == sceneIndex) return;
    for (auto& s : chain) s.scenes[(size_t) i] = snapshot (*s.block);
    touch(); notify ([] (auto& l) { l.presetChanged(); });
}
void Rig::clearScene (int i)
{
    if (! juce::isPositiveAndBelow (i, kScenes) || i == sceneIndex) return;
    for (auto& s : chain) s.scenes[(size_t) i].reset(); sceneNames[(size_t) i] = {};
    touch(); notify ([] (auto& l) { l.presetChanged(); });
}

// ----------------------------------------------------------------------------- Pedalera
void Rig::setFootMode (FootMode m) { if (m == feet) return; feet = m; if (props != nullptr) props->setValue ("modo_pedalera", (int) m); notify ([] (auto& l) { l.presetChanged(); }); }
void Rig::setFoot (std::uint32_t uid, int foot)
{
    auto* s = find (uid); if (s == nullptr || foot >= kFeet) return;
    if (foot >= 0) for (auto& o : chain) if (o.foot == foot) o.foot = -1;
    s->foot = foot; touch(); notify ([] (auto& l) { l.presetChanged(); });
}
void Rig::setFixed (std::uint32_t uid, bool f) { if (auto* s = find (uid)) { s->fixed = f; touch(); } }
void Rig::pressFoot (int i)
{
    if (! juce::isPositiveAndBelow (i, kFeet)) return;
    if (feet == FootMode::scenes) selectScene (i);
    else if (feet == FootMode::presets) { if (const int p = presetOnFoot (i); p >= 0) loadPreset (p); }
    else if (const auto* s = onFoot (i)) pressBlock (s->uid);
}
void Rig::pressBlock (std::uint32_t uid)
{
    auto* s = find (uid); if (s == nullptr) return; const int i = s->type->stompParam();
    if (i < 0) { setOn (uid, ! s->block->on.load()); return; }
    setParam (uid, i, s->block->engaged() ? s->type->rest : s->type->held); setOn (uid, true);
}

void Rig::setBpm (float b) { engine.shared.bpm = std::clamp (b, 30.0f, 300.0f); touch(); notify ([] (auto& l) { l.presetChanged(); }); }

void Rig::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! taps.empty() && now - taps.back() > 2200) taps.clear();
    taps.push_back (now); if (taps.size() > 6) taps.erase (taps.begin());
    if (taps.size() >= 2) setBpm ((float) std::round (60000.0 * (double) (taps.size() - 1) / (taps.back() - taps.front())));
}

void Rig::setPresetLevelDb (float db) { levelDb = std::clamp (db, -40.0f, 12.0f); touch(); publish(); }

// ----------------------------------------------------------------------------- Biblioteca
juce::File Rig::folder (FileKind k) const { return root.getChildFile (k == FileKind::nam ? "NAM" : k == FileKind::reference ? "Referencias" : "IR"); }
juce::Array<juce::File> Rig::files (FileKind k) const
{
    auto a = folder (k).findChildFiles (juce::File::findFiles, true, k == FileKind::nam ? "*.nam" : k == FileKind::reference ? "*.wav;*.aif;*.aiff;*.flac;*.mp3" : "*.wav;*.aif;*.aiff;*.flac");
    struct { static int compareElements (const juce::File& x, const juce::File& y) { return x.getFileName().compareNatural (y.getFileName()); } } order;
    a.sort (order);
    return a;
}
juce::File Rig::resolve (const juce::String& s) const { return juce::File::isAbsolutePath (s) ? juce::File (s) : root.getChildFile (s); }
juce::String Rig::stored (const juce::File& f) const { return f.isAChildOf (root) ? f.getRelativePathFrom (root).replaceCharacter ('\\', '/') : f.getFullPathName(); }

std::optional<FileKind> Rig::kindOf (const juce::File& f)
{
    if (f.hasFileExtension ("nam")) return FileKind::nam;
    if (f.hasFileExtension ("wav;aif;aiff;flac")) return FileKind::ir;
    if (f.hasFileExtension ("mp3")) return FileKind::reference;
    return {};
}

int Rig::importFiles (const juce::StringArray& paths, juce::Array<juce::File>* imported, FileKind audioAs)
{
    int count = 0;
    const auto one = [&] (const juce::File& f, const juce::String& sub)
    {
        if (f.hasFileExtension ("gsc")) { count += importPreset (f) ? 1 : 0; return; }
        auto kind = kindOf (f); if (! kind) return; if (*kind == FileKind::ir) kind = audioAs;
        juce::File target = f;
        if (! f.isAChildOf (root))
        {
            auto dir = folder (*kind); if (sub.isNotEmpty()) dir = dir.getChildFile (juce::File::createLegalFileName (sub));
            dir.createDirectory(); target = dir.getChildFile (f.getFileName());
            if (target.existsAsFile() && ! target.hasIdenticalContentTo (f)) target = target.getNonexistentSibling();
            if (! target.existsAsFile() && ! f.copyFileTo (target)) return;
        }
        ++count; if (imported != nullptr) imported->add (target);
    };
    for (auto& p : paths)
    {
        const juce::File f (p);
        if (f.isDirectory()) { for (auto& c : f.findChildFiles (juce::File::findFiles, true, "*.nam;*.wav;*.aif;*.aiff;*.flac;*.mp3;*.gsc")) one (c, f.getFileName()); }
        else one (f, {});
    }
    if (count > 0) notify ([] (auto& l) { l.libraryChanged(); });
    return count;
}

// ----------------------------------------------------------------------------- MIDI
const char* Rig::actionName (GlobalAction a)
{
    static constexpr const char* names[] = { "Pulsador 1", "Pulsador 2", "Pulsador 3", "Pulsador 4", "Preset anterior", "Preset siguiente", "Afinador", "Marcar tempo", "Pulsador 5", "Pulsador 6", "Pulsador 7", "Pulsador 8", "Cambiar de modo" };
    return names[(size_t) a];
}

void Rig::midiIn (const juce::MidiMessage& m) noexcept
{
    std::uint32_t packed = 0;
    if (m.isProgramChange()) packed = 1u << 24 | (std::uint32_t) m.getProgramChangeNumber() << 8;
    else if (m.isController() && m.getControllerNumber() < 120) packed = 2u << 24 | (std::uint32_t) m.getControllerNumber() << 8 | (std::uint32_t) m.getControllerValue();
    else if (m.isNoteOnOrOff()) packed = 3u << 24 | (std::uint32_t) m.getNoteNumber() << 8 | (m.isNoteOn() ? 127u : 0u);
    else return;
    const juce::SpinLock::ScopedTryLockType lock (midiLock);
    if (! lock.isLocked()) return;
    const auto scope = midiFifo.write (1);
    scope.forEach ([&] (int i) { midiData[(size_t) i] = packed; });
}

void Rig::timerCallback()
{
    engine.collectGarbage();
    std::array<std::uint32_t, 512> batch; int n = 0;
    { const auto scope = midiFifo.read (midiFifo.getNumReady()); scope.forEach ([&] (int i) { batch[(size_t) n++] = midiData[(size_t) i]; }); }
    for (int i = 0; i < n; ++i)
    {
        const auto kind = batch[(size_t) i] >> 24; const int number = (int) (batch[(size_t) i] >> 8 & 127), value = (int) (batch[(size_t) i] & 127);
        if (kind != 1) { applyCode (kind == 3 ? 128 + number : number, value); continue; }
        // Un cambio de programa elige preset, salvo que se haya enseñado como pulsador: así lo mandan de fábrica muchas pedaleras.
        const int code = 256 + number; const bool taught = std::find (actions.begin(), actions.end(), code) != actions.end() || std::any_of (maps.begin(), maps.end(), [&] (auto& m) { return m.cc == code; });
        if (taught || isLearning()) applyCode (code, 127); else loadPreset (number);
    }
}

void Rig::applyCode (int cc, int value)
{
    seenCc = cc;
    if (learning)
    {
        auto m = *learning; learning.reset(); m.cc = cc;
        forget (m.uid, m.param); maps.push_back (m); touch();
        notify ([] (auto& l) { l.presetChanged(); });
        return;                                 // el movimiento que enseña el control no mueve nada todavía
    }
    if (learningAction)
    {
        const auto a = *learningAction; learningAction.reset(); actions[(size_t) a] = cc;
        if (props != nullptr) props->setValue ("midi_accion_" + juce::String ((int) a), cc);
        notify ([] (auto& l) { l.presetChanged(); });
        return;
    }
    if (value >= 64) for (size_t i = 0; i < actions.size(); ++i) if (actions[i] == cc) { run ((GlobalAction) i); return; }
    for (auto& m : maps)
    {
        if (m.cc != cc) continue;
        auto* s = find (m.uid); if (s == nullptr) continue;
        if (m.param < 0)
        {
            if (m.kind == MidiMap::Kind::latch && s->type->stomp != nullptr) { if (s->block->engaged() != (value >= 64)) pressBlock (m.uid); }
            else if (m.kind == MidiMap::Kind::latch) setOn (m.uid, value >= 64);
            else if (value >= 64) pressBlock (m.uid);
        }
        else
        {
            const auto& p = s->type->params[(size_t) m.param]; m.moved = true;
            if (p.unit == Unit::toggle) { if (m.kind == MidiMap::Kind::press) { if (value >= 64) setParam (m.uid, m.param, s->block->param[(size_t) m.param] > 0.5f ? 0.0f : 1.0f); } else setParam (m.uid, m.param, value >= 64 ? 1.0f : 0.0f); continue; }
            setParam (m.uid, m.param, p.min + (p.max - p.min) * (float) value / 127.0f);
        }
    }
}

void Rig::run (GlobalAction a)
{
    switch (a)
    {
        case GlobalAction::foot1: case GlobalAction::foot2: case GlobalAction::foot3: case GlobalAction::foot4: pressFoot ((int) a); break;
        case GlobalAction::foot5: case GlobalAction::foot6: case GlobalAction::foot7: case GlobalAction::foot8: pressFoot (4 + (int) a - (int) GlobalAction::foot5); break;
        case GlobalAction::footMode: setFootMode ((FootMode) (((int) feet + 1) % 3)); break;
        case GlobalAction::previous: step (-1); break;
        case GlobalAction::next: step (1); break;
        case GlobalAction::tuner: if (onTunerToggle) onTunerToggle(); break;
        case GlobalAction::tap: tap(); break;
        case GlobalAction::count: break;
    }
}

void Rig::learn (std::uint32_t uid, int param, MidiMap::Kind kind) { learningAction.reset(); learning = MidiMap { 0, uid, param, kind }; }
void Rig::learn (GlobalAction a) { learning.reset(); learningAction = a; }
void Rig::forget (std::uint32_t uid, int param) { maps.erase (std::remove_if (maps.begin(), maps.end(), [&] (auto& m) { return m.uid == uid && m.param == param; }), maps.end()); }
void Rig::forget (GlobalAction a) { actions[(size_t) a] = -1; if (props != nullptr) props->removeValue ("midi_accion_" + juce::String ((int) a)); }
const MidiMap* Rig::mapping (std::uint32_t uid, int param) const noexcept { for (auto& m : maps) if (m.uid == uid && m.param == param) return &m; return nullptr; }
} // namespace gsc
