#pragma once
#include "BlockPanel.h"
#include "Browser.h"
#include "Overlays.h"

namespace gsc
{
class MainView final : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private RigListener, private juce::Timer
{
public:
    MainView (Rig&, juce::AudioDeviceManager*);        // sin gestor de audio = dentro de un DAW
    ~MainView() override;
    void paint (juce::Graphics&) override; void resized() override; bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;

    enum class Page { rig, tuner, stage, audio };
    void setPage (Page); Page page() const noexcept { return current; }
    void selectForTest (Selection s) { selection = s; chain.select (s); panel.show (s); }
    void tick() { timerCallback(); }
    void dropForTest (const juce::StringArray& f, juce::Point<int> p) { filesDropped (f, p.x, p.y); }
    std::function<void (bool)> onStage;                // la app lo usa para la pantalla completa
private:
    void chainChanged() override; void presetChanged() override; void libraryChanged() override { browser.refresh(); } void rigMessage (const juce::String& s) override { say (s); }
    void timerCallback() override; void say (const juce::String&); void askSave(); void askSceneName (int); void sceneMenu (int); void toggleRecord(); void useFile (FileKind, const juce::File&);

    Look look; Rig& rig; juce::AudioDeviceManager* devices; TunerFeed feed { rig }; Page current = Page::rig; Selection selection;
    Browser browser; ChainView chain; BlockPanel panel; TunerPanel tuner; StageView stage; std::unique_ptr<AudioPanel> audio;
    BarButton previous { juce::String::fromUTF8 ("‹"), "Preset anterior" }, next { juce::String::fromUTF8 ("›"), "Preset siguiente" }, save { "Guardar" }, tempo { "120 BPM" }, tune { "Afinador" }, onStageButton { "Escenario" }, record { "Grabar" }, audioButton { "Audio" }, enable { "Activar entrada" };
    std::array<std::unique_ptr<SceneButton>, kScenes> scenes; juce::Rectangle<int> nameBox, cpuBox, banner; juce::String message; int messageTicks = 0, ticks = 0, recordTicks = 0, shownCpu = -1; std::unique_ptr<juce::AlertWindow> dialog; std::unique_ptr<juce::TooltipWindow> tips;
};
} // namespace gsc
