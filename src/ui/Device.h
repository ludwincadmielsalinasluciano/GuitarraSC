#pragma once
#include "Theme.h"

namespace gsc
{
bool isGraphicEq (const BlockType&);        // un deslizador por banda
bool hasCurve (const BlockType&);           // ecualizadores e igualador: se dibuja su respuesta

// Dibuja un bloque como aparato en miniatura para la pedalera.
struct DeviceArt
{
    static float width (const BlockType&, float height);                                   // ancho natural para esa altura
    static void draw (juce::Graphics&, juce::Rectangle<float>, const Slot&, bool selected);
    static juce::Rectangle<float> footswitch (juce::Rectangle<float>, const BlockType&);   // zona que enciende y apaga
    static juce::Rectangle<float> cloth (juce::Rectangle<float>, const Slot&);             // la tela de un amplificador, por donde asoman las válvulas
    static void lampLight (juce::Graphics&, juce::Point<float>, float radius, bool on, juce::Colour = colours::danger);
    static void grille (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
};
} // namespace gsc
