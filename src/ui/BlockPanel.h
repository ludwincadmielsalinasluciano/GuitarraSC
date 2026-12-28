#pragma once
#include "ChainView.h"

namespace gsc
{
// Curva de respuesta. En el ecualizador los puntos se arrastran; en la cabina solo se muestra.
class CurveView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    CurveView (Rig&, std::uint32_t uid);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void poll();
private:
    struct Node { const char* freq; const char* gain; const char* q; juce::uint32 colour; };
    static const std::array<Node, 6>& nodes();
    float xOf (float hz) const; float hzOf (float x) const; float yOf (float db) const; float dbOf (float y) const;
    juce::Point<float> position (const Node&) const;
    int nodeAt (juce::Point<float>) const;
    int id (const char*) const;
    Rig& rig; std::uint32_t uid; bool editable, centred = false; int active = -1; float range = 18; Spectra spectra; juce::Colour ink = colours::accent;
    std::vector<float> hz, gain, seen;
};

// El aparato en grande, dentro de su panel. Su pulsador se puede pisar.
class DeviceView final : public juce::Component
{
public:
    DeviceView (Rig& r, std::uint32_t u) : rig (r), uid (u) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void poll();
    std::function<void()> onPick;        // clic en el aparato, fuera del pulsador: elegir otro modelo
private:
    juce::Rectangle<float> art() const;
    Rig& rig; std::uint32_t uid; std::vector<float> seen;
};

// Controles de lo elegido: cabecera, aparato y tarjetas por función.
class BlockPanel final : public juce::Component
{
public:
    BlockPanel (Rig&, bool standalone);
    void show (Selection);
    void refresh() { show (selection); }
    void poll();
    void paint (juce::Graphics&) override;
    void resized() override;
    const juce::String& shownTitle() const noexcept { return title; }
    std::function<void()> onOpenAudio, onClose;
    std::function<void (int)> onStep;
private:
    struct Section { juce::String title; juce::Colour tint; std::vector<ParamKnob*> knobs; std::vector<Field*> fields; juce::Rectangle<int> box; bool file = false; };
    void clear();
    void buildBlock (Slot&);
    void buildInput();
    void buildOutput();
    Section& section (const juce::String& title);
    void addKnob (const juce::String& section, const ParamInfo&, Binding);
    void addField (const juce::String& section, std::unique_ptr<Field>);
    Binding bindParam (std::uint32_t, int);
    static Binding bindAtomic (std::atomic<float>&);
    void chooseFile();
    void chooseModel (juce::Component& near);
    void stepFile (int);
    void layoutFields (Section&, juce::Rectangle<int>);
    void layoutKnobs (juce::Rectangle<int>, int maxRows);

    Rig& rig; const bool standalone; Selection selection;
    juce::String title, kind, origin, subtitle, fileLine, warning; juce::Colour tint; const ModelInfo* shownModel = nullptr; bool graphic = false;
    juce::Rectangle<int> nameBox, helpBox, deviceBox, fileBox, strip; bool status = false; Role role = Role::normal; int place = 0, total = 0;
    juce::String powerText (bool on) const { return role == Role::join ? (on ? "A y B" : "Solo A") : on ? "Encendido" : "Apagado"; }
    std::vector<Section> sections;
    juce::OwnedArray<ParamKnob> knobs; juce::OwnedArray<Field> fields; juce::OwnedArray<BarButton> buttons;
    BarButton back { {}, "Bloque anterior", Icon::left }, forward { {}, "Bloque siguiente", Icon::right }, done { "Listo", {}, Icon::none };
    std::unique_ptr<CurveView> curve; std::unique_ptr<DeviceView> device; std::unique_ptr<BarButton> power, remove, copy, filePick, filePrev, fileNext;
    std::unique_ptr<Meter> reduction; std::shared_ptr<Block> shownBlock; std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace gsc
