#pragma once
#include "ChainView.h"

namespace gsc
{
int nextScene (const Rig&);      // la siguiente escena en uso, o -1 si ya no hay más
int nextPreset (const Rig&);     // el preset que viene después; tras el último, el primero

// Los ocho pulsadores, el de modo y el de tempo. Está en la pantalla principal y, en grande, en la vista En vivo.
class Board final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Board (Rig&, bool big);
    void poll();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { if (held >= 0) { held = -1; repaint(); } }
    std::function<void (int scene, juce::Rectangle<int> screenArea)> onSceneMenu;
private:
    static constexpr int modePad = kFeet, tapPad = kFeet + 1;
    struct Pad { juce::String tag, name, note; juce::Colour colour; bool on = false, used = true, next = false; std::vector<std::pair<juce::Colour, bool>> lights; const Slot* slot = nullptr; };
    Pad describe (int) const;
    bool isLit (int) const;
    void paintPad (juce::Graphics&, int);
    void paintSide (juce::Graphics&, int);
    juce::Rectangle<float> dots (int i) const { return pads[(size_t) i].withTrimmedLeft (pads[(size_t) i].getWidth() - 38).withHeight (32); }
    bool hasMenu() const noexcept { return rig.footMode() != FootMode::presets; }
    juce::Rectangle<float> strip (int i) const { return pads[(size_t) i].reduced (3).reduced (big ? 22.0f : 15.0f, big ? 20.0f : 11.0f).removeFromBottom (big ? 6.0f : 4.0f); }      // la franja de luz de un pulsador
    int padAt (juce::Point<float>) const;
    void menu (int);
    Rig& rig; const bool big; std::array<juce::Rectangle<float>, kFeet + 2> pads; int hover = -1, held = -1; std::vector<float> seen;
    std::array<float, kFeet + 2> flash {}; std::array<bool, kFeet> lit {}; float beat = 0;      // destello al pisar, qué estaba encendido y pulso del tempo
};

// Tarjeta lateral de entrada o de salida: valor, fader, vúmetro y un interruptor.
class LevelCard final : public juce::Component
{
public:
    LevelCard (Rig&, bool input);
    void poll();
    void setSelected (bool b) { if (b != selected) { selected = b; repaint(); } }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override { if (onOpen) onOpen(); }
    std::function<void()> onOpen;
private:
    struct Fader final : juce::Slider { using Slider::Slider; void paint (juce::Graphics&) override; float yOf (double v) const { return getPositionOfValue (v); } juce::Colour colour = colours::faint; };
    std::atomic<float>& target() const noexcept { return input ? rig.engine.inputGainDb : rig.engine.outputGainDb; }
    std::atomic<bool>& flag() const noexcept { return input ? rig.engine.gateOn : rig.engine.outputMute; }
    bool isOpen() const noexcept { return input ? rig.engine.inputEnabled.load() : ! rig.engine.outputMute.load(); }      // si deja pasar sonido
    Rig& rig; const bool input; const ParamInfo info; bool selected = false, shownOpen = false;
    Fader fader { juce::Slider::LinearVertical, juce::Slider::NoTextBox }; juce::Label value; Meter left, right; BarButton button;
};

// Una escena en la cabecera: su número en un cuadro. Clic derecho para nombrarla, copiarla o vaciarla.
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

// Pedales, Escenas y Presets en un solo selector.
class ModeSwitch final : public juce::Component
{
public:
    explicit ModeSwitch (Rig&);
    void refresh();
    void paint (juce::Graphics& g) override { inset (g, getLocalBounds().toFloat(), 19, colours::line); }
    void resized() override;
private:
    std::array<std::unique_ptr<BarButton>, 3> modes; Rig& rig;
};
} // namespace gsc
