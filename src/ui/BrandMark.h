#pragma once
#include "StageStyle.h"
// Logo de GuitarraSC sin la placa: la púa con el monograma, con los mismos trazos que packaging/GuitarraSC.svg, en una
// cuadrícula de 100 x 100. Salen de Prueba/marca/marca.py; si el logo cambia, hay que copiarlos otra vez de ahí.
namespace gsc::brand
{
inline void draw (juce::Graphics& g, juce::Rectangle<float> area)
{
    static const auto pick = juce::Drawable::parseSVGPath ("M50,13C64.44,13 77.36,15.31 83.44,20.32C90.28,26.09 88,39.18 80.78,52.66C72.8,67.67 63.68,80.38 56.84,86.53C52.66,90.38 47.34,90.38 43.16,86.53C36.32,80.38 27.2,67.67 19.22,52.66C12,39.18 9.72,26.09 16.56,20.32C22.64,15.31 35.56,13 50,13Z");
    static const auto letters = juce::Drawable::parseSVGPath ("M50.13,27L36.03,27A8.12,8.12 0 0 0 36.03,43.25L40.58,43.25A1.62,1.62 0 0 1 40.58,46.5L29.33,46.5L26.47,53L40.58,53A8.12,8.12 0 0 0 40.58,36.75L36.03,36.75A1.62,1.62 0 0 1 36.03,33.5L47.27,33.5ZM73.53,27L64.82,27A13,13 0 0 0 51.82,40A13,13 0 0 0 64.82,53L73.53,53L70.67,46.5L64.82,46.5A6.5,6.5 0 0 1 58.32,40A6.5,6.5 0 0 1 64.82,33.5L70.67,33.5Z");
    // El dibujo va de 12 a 88 a lo ancho y de 13 a 90 a lo alto.
    const auto fit = juce::AffineTransform::translation (-50, -51.5f).scaled (juce::jmin (area.getWidth() / 76.0f, area.getHeight() / 77.0f)).translated (area.getCentre());
    g.setColour (juce::Colour (0xffaeea00)); g.fillPath (pick, fit); g.setColour (stage::canvas); g.fillPath (letters, fit);
}
}
