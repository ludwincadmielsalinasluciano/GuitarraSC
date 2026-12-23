#pragma once
#include "Engine.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace gsc
{
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
inline juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }

// Biblioteca y ajustes que comparten la app y el plugin. La variable GUITARRASC_DATOS los lleva a otra carpeta: la usan las pruebas.
juce::File defaultLibrary();
juce::PropertiesFile::Options settingsOptions (const juce::String& name);

struct SceneState { bool on = true; std::array<float, kMaxParams> values {}; };

// Un bloque de la cadena tal como lo ve la interfaz.
struct Slot
{
    std::uint32_t uid = 0;
    const BlockType* type = nullptr;
    juce::String file;                      // relativo a la biblioteca si está dentro de ella
    juce::String problem;                   // por qué no se pudo cargar el archivo
    std::shared_ptr<Block> block;
    bool lower = false;                     // camino B, entre separar y unir
    int foot = -1;                          // pulsador que lo enciende en el modo Pedales
    bool fixed = false;                     // no cambia con las escenas
    std::array<std::optional<SceneState>, kScenes> scenes;
};

struct MidiMap
{
    enum class Kind { value, press, latch };
    int cc = 0;                             // código: 0-127 CC, 128-255 nota, 256-383 cambio de programa
    std::uint32_t uid = 0; int param = -1; Kind kind = Kind::value;
    bool moved = false;                     // el pedal ya mandó algo: manda él y no la escena
};
// Los números se guardan en los ajustes: lo nuevo va siempre al final.
enum class GlobalAction { foot1, foot2, foot3, foot4, previous, next, tuner, tap, foot5, foot6, foot7, foot8, footMode, count };
constexpr int kFeet = 8;
enum class FootMode { pedals, scenes, presets };

struct PresetEntry { juce::String name, group; juce::File file; juce::String factoryJson; bool isFactory() const { return factoryJson.isNotEmpty(); } };

struct RigListener
{
    virtual ~RigListener() = default;
    virtual void chainChanged() {}          // cambiaron los bloques, su orden o sus archivos
    virtual void presetChanged() {}         // nombre, escena, tempo, lista o marca de modificado
    virtual void libraryChanged() {}
    virtual void rigMessage (const juce::String&) {}
};

// Estado editable: preset, escenas, biblioteca y MIDI. Vive en el hilo de mensajes y alimenta al motor.
class Rig final : private juce::Timer
{
public:
    Rig (Engine&, juce::File library, juce::PropertiesFile* settings);
    ~Rig() override;

    Engine& engine;

    // --- Presets ---
    const std::vector<PresetEntry>& presets() const noexcept { return list; }
    int currentIndex() const noexcept { return index; }
    const juce::String& name() const noexcept { return presetName; }
    const juce::String& group() const noexcept { return presetGroup; }
    bool isModified() const noexcept { return modified; }
    bool isLoading() const noexcept { return loading; }
    void loadPreset (int newIndex);
    void step (int delta);
    void newPreset();
    bool save();                                                       // falso si es de fábrica: hay que pedir nombre
    bool saveAs (const juce::String& name, const juce::String& group);
    bool deletePreset (int presetIndex);
    bool importPreset (const juce::File&);
    void reloadList();

    juce::String toJson() const;
    bool loadJson (const juce::String&, bool wait);                    // wait = termina antes de volver
    void restoreState (const juce::String&);
    juce::String stateToSave() const;

    // --- Cadena ---
    const std::vector<Slot>& slots() const noexcept { return chain; }
    Slot* find (std::uint32_t uid) noexcept;
    std::uint32_t addBlock (const juce::String& type, int position, const juce::File& file = {}, bool lower = false);
    std::uint32_t addInParallel (std::uint32_t);                       // encierra el bloque en dos caminos y pone una copia en el B
    void removeBlock (std::uint32_t);
    void moveBlock (std::uint32_t, int newPosition, bool lower = false);
    void nudgeBlock (std::uint32_t, int direction);                    // un paso con el teclado, entrando y saliendo de los caminos
    std::pair<int, int> section (int position) const noexcept;         // separar y unir que rodean esa posición, o { -1, -1 }
    std::uint32_t duplicateBlock (std::uint32_t);
    void setFile (std::uint32_t, const juce::File&);
    void setParam (std::uint32_t, int param, float value);
    void setOn (std::uint32_t, bool);
    bool canAdd (int count = 1) const noexcept { return (int) chain.size() + count <= kMaxBlocks; }

    // --- Escenas y tempo ---
    int scene() const noexcept { return sceneIndex; }
    bool sceneUsed (int i) const noexcept { return i == sceneIndex || std::any_of (chain.begin(), chain.end(), [i] (auto& s) { return s.scenes[(size_t) i].has_value(); }); }
    void selectScene (int);
    static juce::String sceneTag (int i) { return juce::String (i + 1); }      // el mismo número que su tecla y su pulsador
    const juce::String& sceneName (int i) const noexcept { return sceneNames[(size_t) i]; }      // vacío si no tiene
    void setSceneName (int, const juce::String&);
    void copySceneTo (int);
    void clearScene (int);

    // --- Pedalera de ocho pulsadores ---
    FootMode footMode() const noexcept { return feet; }
    void setFootMode (FootMode);
    void pressFoot (int);
    void pressBlock (std::uint32_t);                                   // lo mismo que pisarlo: retiene, cambia de velocidad o enciende y apaga
    void setFixed (std::uint32_t uid, bool);
    void setFoot (std::uint32_t uid, int foot);                        // -1 = ninguno
    const Slot* onFoot (int foot) const noexcept { for (auto& s : chain) if (s.foot == foot) return &s; return nullptr; }
    int presetOnFoot (int foot) const noexcept { const int i = std::max (0, index) / kFeet * kFeet + foot; return i < (int) list.size() ? i : -1; }
    float bpm() const noexcept { return engine.shared.bpm.load(); }
    void setBpm (float);
    void tap();
    float presetLevelDb() const noexcept { return levelDb; }
    void setPresetLevelDb (float);

    // --- Biblioteca ---
    juce::File libraryFolder() const { return root; }
    juce::File folder (FileKind) const;
    juce::Array<juce::File> files (FileKind) const;
    juce::File resolve (const juce::String& stored) const;
    int importFiles (const juce::StringArray& paths, juce::Array<juce::File>* imported = nullptr, FileKind audioAs = FileKind::ir);
    static std::optional<FileKind> kindOf (const juce::File&);

    // --- MIDI ---
    void midiIn (const juce::MidiMessage&) noexcept;                   // desde cualquier hilo
    void learn (std::uint32_t uid, int param, MidiMap::Kind);
    void learn (GlobalAction);
    void cancelLearn() { learning.reset(); learningAction.reset(); }
    bool isLearning() const noexcept { return learning.has_value() || learningAction.has_value(); }
    void forget (std::uint32_t uid, int param);
    void forget (GlobalAction);
    const MidiMap* mapping (std::uint32_t uid, int param) const noexcept;
    int actionCc (GlobalAction a) const noexcept { return actions[(size_t) a]; }
    static const char* actionName (GlobalAction);
    static juce::String midiName (int code) { return (code < 128 ? "CC " : code < 256 ? "Nota " : "PC ") + juce::String (code & 127); }
    int lastCc() const noexcept { return seenCc; }

    void addListener (RigListener* l) { listeners.add (l); }
    void removeListener (RigListener* l) { listeners.remove (l); }
    juce::PropertiesFile* settings() const noexcept { return props; }
    void reprepare (double sampleRate, int blockSize);                 // con el audio detenido
    void flushMidi() { timerCallback(); }
    std::function<void()> onTunerToggle;

private:
    struct Draft { std::vector<Slot> slots; juce::String name, group; float bpm = 120, level = 0; int scene = 0; std::array<juce::String, kScenes> sceneNames; std::vector<MidiMap> maps; bool ok = false; };
    static Draft parse (const juce::String& json, double sr, const juce::File& root, const Shared*);
    static std::shared_ptr<Block> build (const BlockType&, const juce::File&, double sr, const Shared*, juce::String& problem);
    void install (Draft&&);
    void publish();
    void storeScene();
    void touch();
    void timerCallback() override;
    void run (GlobalAction);
    void applyCode (int code, int value);
    bool commitOrder (std::vector<Slot>&& before);
    int freeFoot (const BlockType&) const noexcept;
    juce::String stored (const juce::File&) const;
    int position (std::uint32_t) const noexcept;
    template <class Fn> void notify (Fn&& f) { listeners.call (std::forward<Fn> (f)); }

    juce::File root;
    juce::PropertiesFile* props;
    std::vector<PresetEntry> list;
    std::vector<Slot> chain;
    std::vector<MidiMap> maps;
    std::array<int, (size_t) GlobalAction::count> actions;
    juce::String presetName, presetGroup;
    std::array<juce::String, kScenes> sceneNames;
    FootMode feet = FootMode::scenes;
    int index = -1, sceneIndex = 0, seenCc = -1;
    float levelDb = 0;
    bool modified = false, loading = false;
    std::optional<MidiMap> learning; std::optional<GlobalAction> learningAction;
    std::vector<double> taps;

    juce::AbstractFifo midiFifo { 512 };
    std::array<std::atomic<std::uint32_t>, 512> midiData {};
    juce::SpinLock midiLock;                // varios puertos MIDI pueden escribir a la vez; el audio nunca lo espera

    juce::ListenerList<RigListener> listeners;
    juce::ThreadPool pool { juce::ThreadPoolOptions().withNumberOfThreads (1).withThreadName ("Carga de presets") };
    int ticket = 0;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};

const std::vector<std::pair<const char*, const char*>>& factoryPresets();   // nombre, JSON
} // namespace gsc
