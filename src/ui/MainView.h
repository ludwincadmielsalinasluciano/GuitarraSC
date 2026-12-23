#pragma once
#include "BlockPanel.h"
#include "Browser.h"
#include "Overlays.h"

namespace gsc
{
// El nombre del preset en grande. Al pulsarlo abre o cierra la biblioteca.
class NameButton final : public juce::Button
{
public:
    explicit NameButton (Rig& r) : Button ("Preset"), rig (r) { setTooltip ("Abre la biblioteca. Tecla B"); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    int naturalWidth() const;
private:
    juce::String shown() const { return rig.name() + (rig.isModified() ? " *" : ""); }
    Rig& rig;
};

// Pantalla principal: la cadena arriba, con sus niveles a los lados, y debajo la pedalera o el panel de lo elegido.
class MainView final : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private RigListener, private juce::Timer
{
public:
    MainView (Rig&, juce::AudioDeviceManager*);        // sin gestor de audio = dentro de un DAW
    ~MainView() override;
    void paint (juce::Graphics&) override; void resized() override; bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override { setKeyboardNavigation (false); }      // también los clics en los hijos
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;

    enum class Page { rig, tuner, stage, audio };
    void setPage (Page); Page page() const noexcept { return current; }
    void setLibrary (bool open, int tab = -1);
    std::function<void (bool)> onStage;                // la app lo usa para la pantalla completa

    // Para las pruebas de interfaz.
    void selectForTest (Selection s) { choose (s); }
    Selection selected() const noexcept { return selection; }
    void tick() { timerCallback(); }
    void dropForTest (const juce::StringArray& f, juce::Point<int> p) { filesDropped (f, p.x, p.y); }
    ChainView& chainForTest() noexcept { return chain; } Board& boardForTest() noexcept { return board; } void foldForTest() { fold.onClick(); }
private:
    void chainChanged() override; void presetChanged() override; void libraryChanged() override { browser.refresh(); } void rigMessage (const juce::String& s) override { say (s); }
    void timerCallback() override; void say (const juce::String&); void askSave(); void askSceneName (int); void sceneMenu (int, juce::Rectangle<int>); void toggleRecord(); void useFile (FileKind, const juce::File&);
    void choose (Selection); bool boardOpen() const noexcept { return boardShown && selection.kind == Selection::Kind::none; }
    bool remembered (const char* key, bool fallback) const { return rig.settings() == nullptr ? fallback : rig.settings()->getBoolValue (key, fallback); }

    juce::Colour ambientFill() const;                  // la luz de relleno: lo elegido o, si no hay nada, el modo de la pedalera

    Look look; Backdrop backdrop; juce::Colour key, fill; Rig& rig; juce::AudioDeviceManager* devices; TunerFeed feed { rig }; Page current = Page::rig; Selection selection; bool libraryOpen = false, boardShown = true;
    Browser browser; ChainView chain; BlockPanel panel; Board board; LevelCard inCard, outCard; ModeSwitch modes; TunerPanel tuner; StageView stage; std::unique_ptr<AudioPanel> audio; NameButton name;
    BarButton library { "Biblioteca", "Presets, capturas, IR y bloques. Tecla B", Icon::library }, save { {}, "Guardar. Ctrl+S, o Ctrl+Mayús+S con otro nombre", Icon::save }, tune { {}, "Afinador. Tecla T", Icon::tuner }, record { {}, "Grabar la salida en Documentos/GuitarraSC/Grabaciones", Icon::record }, audioButton { {}, "Audio y MIDI", Icon::audio }, tempo { "120 BPM" },
              previous { {}, "Preset anterior. Re Pág", Icon::left }, next { {}, "Preset siguiente. Av Pág", Icon::right }, live { "En vivo", "Vista grande para tocar. F11", Icon::live }, fold { "Ocultar", {}, Icon::chevronDown }, enable { "Activar entrada" };
    std::array<std::unique_ptr<SceneButton>, kScenes> scenes; juce::Rectangle<int> logo, headerBox, loadBox, banner, boardHead; juce::String message; double latency = 0; int messageTicks = 0, ticks = 0, recordTicks = 0, shownCpu = 0; std::unique_ptr<juce::AlertWindow> dialog; std::unique_ptr<juce::TooltipWindow> tips;
};
} // namespace gsc
