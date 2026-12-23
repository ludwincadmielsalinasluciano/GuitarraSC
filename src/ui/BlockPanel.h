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
    Rig& rig; std::uint32_t uid; bool editable, centred = false; int active = -1; float range = 18; Spectra spectra;
    std::vector<float> hz, gain, seen;
};

class BlockPanel final : public juce::Component
{
public:
    BlockPanel (Rig&, bool standalone);
    void show (Selection);
    void refresh() { show (selection); }
    void poll();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onOpenAudio;
private:
    void clear();
    void buildBlock (Slot&);
    void buildInput();
    void buildOutput();
    void addKnob (const ParamInfo&, Binding);
    Binding bindParam (std::uint32_t, int);
    static Binding bindAtomic (std::atomic<float>&);
    void chooseFile();
    void stepFile (int);
    void layoutKnobs (juce::Rectangle<int>);

    Rig& rig; const bool standalone; Selection selection;
    juce::String title, subtitle, fileLine, warning; juce::Colour face, ink, cap;
    juce::Rectangle<int> plate; bool amp = false, status = false; Role role = Role::normal;
    juce::String powerText (bool on) const { return role == Role::join ? (on ? "A y B" : "Solo A") : on ? "Encendido" : "Apagado"; }
    juce::OwnedArray<ParamKnob> knobs; juce::OwnedArray<ChoiceRow> choices; juce::OwnedArray<Switch> switches; juce::OwnedArray<BarButton> buttons;
    std::unique_ptr<CurveView> curve; std::unique_ptr<BarButton> power, remove, copy, filePick, filePrev, fileNext;
    std::unique_ptr<Meter> reduction; std::shared_ptr<Block> shownBlock; std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace gsc
