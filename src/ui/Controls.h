#pragma once
#include "Theme.h"

namespace gsc
{
// Conecta un control con un valor que puede cambiar desde fuera (MIDI, escena, automatización).
struct Binding
{
    std::function<float()> get;
    std::function<void (float)> set;
    std::function<void (juce::Component&)> menu;        // clic derecho
    std::function<int()> cc;                            // CC asignado o -1
    std::function<juce::String()> ruled;                // si otro control manda, el valor que rige
};

class ParamKnob final : public juce::Component
{
public:
    ParamKnob (const ParamInfo&, Binding, juce::Colour tint, bool fader = false);      // `fader`: deslizador vertical, para los ecualizadores gráficos
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
    static constexpr int extra = 44;                    // alto que ocupan el nombre y el valor
    int dialSize = 80;
    const bool fader;
private:
    struct Dial final : juce::Slider
    {
        using Slider::Slider;
        std::function<void()> onMenu; juce::Colour tint; bool fader = false;
        void paintFader (juce::Graphics&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else Slider::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); }
    };
    ParamInfo info; Binding bind;
    Dial dial; juce::Label value;
    int shownCc = -1; juce::String shownRule;
};

// Un campo de panel: nombre arriba y control debajo.
class Field : public juce::Component
{
public:
    Field (const juce::String& n, Binding b) : bind (std::move (b)), name (n) { setTitle (n); }
    void paint (juce::Graphics&) override;
    virtual void poll() = 0;
    static constexpr int height = 50;
protected:
    juce::Rectangle<int> body() const { return getLocalBounds().withTrimmedTop (18).withHeight (30); }
    Binding bind; juce::String name;
};

// Elección entre varias: flechas a los lados y, al pulsar el valor, la lista entera.
class Stepper final : public Field
{
public:
    Stepper (const ParamInfo&, Binding);
    std::function<void (juce::Component&)> onList;      // lista propia al pulsar el valor, en vez de la sencilla
    void resized() override;
    void poll() override;
private:
    void move (int);
    ParamInfo info; int shown = -1;
    BarButton less { {}, "Anterior", Icon::left }, more { {}, "Siguiente", Icon::right }, value { "" };
};

class Switch final : public Field
{
public:
    Switch (const juce::String& name, Binding, juce::Colour tint);
    void resized() override { button.setBounds (body()); }
    void poll() override;
private:
    BarButton button { "" };
};

// Vúmetro de luces: verde, amarillo y rojo sobre negro, con retención de pico.
class Meter final : public juce::Component
{
public:
    Meter() { setOpaque (true); }                                                  // negro entero: al moverse no obliga a repintar lo de detrás
    void set (float peak, bool clip = false);
    void paint (juce::Graphics&) override;
    bool isClipping() const noexcept { return clipped > 0; }
    float shown() const noexcept { return level; }
    bool horizontal = false;
private:
    float level = 0, held = 0; int hold = 0, clipped = 0, drawn = -1; stage::LedStrip leds;
};
// Los colores de los bloques de un preset, para reconocerlo sin abrirlo.
const std::vector<std::pair<juce::Colour, bool>>& presetLights (const PresetEntry&);
} // namespace gsc
