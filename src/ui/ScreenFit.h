#pragma once
#include "MainView.h"

namespace gsc
{
// La ventana principal a la escala que pide su tamaño. Hasta 1040 x 660 la distribución ya se adapta sola; por debajo se encoge entera
// y por encima de 1480 x 860 crece, así que en las dos pantallas y en un monitor grande se lee igual de bien.
class FittedView final : public juce::Component
{
public:
    static constexpr stage::Fit fit { 1040, 660, 1480, 860 };
    static constexpr int minWidth = 728, minHeight = 462;      // el 70 % de lo anterior
    FittedView (Rig& r, juce::AudioDeviceManager* d) : view (r, d) { setOpaque (true); addAndMakeVisible (view); setSize (view.getWidth(), view.getHeight()); }
    void paint (juce::Graphics& g) override { g.fillAll (colours::canvas); }
    void resized() override
    {
        const float s = stage::scaleFor ((float) getWidth(), (float) getHeight(), fit); view.setTransform (juce::AffineTransform::scale (s));
        view.setBounds (0, 0, juce::roundToInt (std::ceil ((float) getWidth() / s)), juce::roundToInt (std::ceil ((float) getHeight() / s)));
    }
    void focusGained (FocusChangeType) override { view.grabKeyboardFocus(); }
    MainView view;
};
} // namespace gsc
