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
    ParamKnob (const ParamInfo&, Binding, juce::Colour ink, juce::Colour cap);
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
private:
    struct Dial final : juce::Slider
    {
        using Slider::Slider;
        std::function<void()> onMenu;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else Slider::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); }
    };
    ParamInfo info; Binding bind; juce::Colour ink;
    Dial dial; juce::Label value;
    int shownCc = -1; juce::String shownRule;
};

class ChoiceRow final : public juce::Component
{
public:
    ChoiceRow (const ParamInfo&, Binding, juce::Colour ink);
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
    int naturalWidth() const;
private:
    ParamInfo info; Binding bind; juce::Colour ink; int shown = -1;
    juce::OwnedArray<BarButton> buttons;
};

class Switch final : public juce::Button
{
public:
    Switch (const juce::String& name, Binding, juce::Colour ink);
    void paintButton (juce::Graphics&, bool, bool) override;
    void poll();
    int naturalWidth() const;
private:
    Binding bind; juce::Colour ink;
};

// Vúmetro vertical de segmentos con retención de pico.
class Meter final : public juce::Component
{
public:
    void set (float peak, bool clip = false);
    void paint (juce::Graphics&) override;
    bool horizontal = false;
private:
    float level = 0, held = 0; int hold = 0, clipped = 0;
};
} // namespace gsc
