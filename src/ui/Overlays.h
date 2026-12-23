#pragma once
#include "Board.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace gsc
{
struct Note { juce::String name; int octave = 0; float cents = 0; bool valid = false; };
Note nearestNote (float hz, float reference);

// Lectura suavizada del afinador, compartida por su pantalla y la vista En vivo.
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
    Rig& rig; TunerFeed& feed; Note note; float smooth = 0; BarButton down { juce::String::fromUTF8 ("−"), "Bajar la referencia" }, up { "+", "Subir la referencia" }, close { "Cerrar" }, mute { "Silenciar al afinar" };
};

// Vista grande para tocar: lo que suena, lo que sigue y la pedalera a toda la pantalla.
class StageView final : public juce::Component
{
public:
    StageView (Rig&, TunerFeed&);
    void refresh(); void poll(); void paint (juce::Graphics&) override; void resized() override; void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onClose; Board board;
private:
    juce::String following() const; Backdrop backdrop; juce::Colour key;
    Rig& rig; TunerFeed& feed; Note note; std::vector<std::pair<std::uint32_t, juce::Rectangle<float>>> chips; std::vector<float> seen; juce::Rectangle<int> small, large, needle;
    BarButton previous { {}, "Preset anterior", Icon::left }, next { {}, "Preset siguiente", Icon::right }, exit { "Salir", "Volver a la pantalla principal. Tecla Esc", Icon::close }, silent { "Salida en silencio", "Pulsa para volver a sonar" }; ModeSwitch modes; Meter in, outL, outR;
};

// Interfaz de audio, MIDI y acciones de pedal. Solo en la aplicación independiente.
class AudioPanel final : public juce::Component
{
public:
    AudioPanel (Rig&, juce::AudioDeviceManager&);
    void poll(); void paint (juce::Graphics&) override; void resized() override;
    std::function<void()> onClose;
private:
    Rig& rig; juce::AudioDeviceManager& devices; juce::AudioDeviceSelectorComponent selector; juce::Viewport view; BarButton close { "Listo" }, motion { "" }; juce::OwnedArray<BarButton> actions; juce::String status; int learning = -1; juce::Rectangle<int> box, midi, screen;
};
} // namespace gsc
