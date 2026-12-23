#pragma once
#include "ChainView.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace gsc
{
struct Note { juce::String name; int octave = 0; float cents = 0; bool valid = false; };
Note nearestNote (float hz, float reference);

// Lectura suavizada del afinador, compartida por el panel y el escenario.
class TunerFeed
{
public:
    explicit TunerFeed (Rig& r) : rig (r) { if (r.settings() != nullptr) reference = (float) r.settings()->getDoubleValue ("la4", 440.0); }
    const Note& read();
    float hz() const noexcept { return shownHz; }
    void setReference (float r) { reference = std::clamp (r, 415.0f, 466.0f); if (rig.settings() != nullptr) rig.settings()->setValue ("la4", reference); }
    float reference = 440.0f;
private:
    Rig& rig; Note note; float shownHz = 0; int missing = 0; std::array<float, 5> recent {}; int count = 0;
};

class TunerPanel final : public juce::Component
{
public:
    TunerPanel (Rig&, TunerFeed&);
    void poll(); void paint (juce::Graphics&) override; void resized() override;
    std::function<void()> onClose;
private:
    Rig& rig; TunerFeed& feed; Note note; float smooth = 0; BarButton down { juce::String::fromUTF8 ("−") }, up { "+" }, close { "Cerrar" }; Switch mute;
};

// Una escena en la barra: letra y nombre. Clic derecho para nombrarla, copiarla o vaciarla.
class SceneButton final : public juce::Button
{
public:
    SceneButton (Rig&, int);
    void paintButton (juce::Graphics&, bool, bool) override;
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else Button::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
    void refresh();
    std::function<void()> onMenu;
private:
    Rig& rig; int index;
};

// Vista grande para tocar: preset y pedalera de ocho pulsadores con tres modos.
class StageView final : public juce::Component
{
public:
    StageView (Rig&, TunerFeed&);
    void refresh(); void poll(); void paint (juce::Graphics&) override; void resized() override; void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onClose;
private:
    void paintPad (juce::Graphics&, int);
    Rig& rig; TunerFeed& feed; Note note; std::array<juce::Rectangle<float>, kFeet> pads; std::vector<std::pair<std::uint32_t, juce::Rectangle<float>>> stomps; std::vector<float> seen;
    BarButton previous { juce::String::fromUTF8 ("‹") }, next { juce::String::fromUTF8 ("›") }, exit { "Salir del escenario" }, tap { "Tempo" }; std::array<std::unique_ptr<BarButton>, 3> modes; Meter in, outL, outR;
};

// Interfaz de audio, MIDI y acciones de pedal. Solo en la aplicación independiente.
class AudioPanel final : public juce::Component
{
public:
    AudioPanel (Rig&, juce::AudioDeviceManager&);
    void poll(); void paint (juce::Graphics&) override; void resized() override;
    std::function<void()> onClose;
private:
    Rig& rig; juce::AudioDeviceManager& devices; juce::AudioDeviceSelectorComponent selector; juce::Viewport view; BarButton close { "Listo" }; juce::OwnedArray<BarButton> actions; juce::String status; int learning = -1;
};
} // namespace gsc
