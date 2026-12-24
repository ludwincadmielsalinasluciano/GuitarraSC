#pragma once
#include "StageStyle.h"

namespace gsc
{
// Luces de GuitarraSC sobre el estilo común de StageStyle.h. Cada luz dice algo: el resplandor de un aparato es que está encendido y crece
// con lo que suena, y el cable brilla con la señal que lleva. Lo demás se queda a oscuras.

bool calm();                                                     // sin luces en movimiento: nada late ni viaja, solo se enciende y se apaga
void setMotion (bool);                                           // se elige en Audio y MIDI
float loudness (float peak) noexcept;                            // de pico lineal a luz, de 0 a 1
float beatLight (float bpm, bool restart = false);               // destello al ritmo; `restart` lo pone en hora al marcar el tempo

void bloom (juce::Graphics&, juce::Point<float> centre, float rx, float ry, juce::Colour, float alpha);                                              // mancha de luz suave
void shine (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Point<float> from, float rx, float ry, juce::Colour, float alpha);          // la misma luz, sin salirse de una tarjeta
void cable (juce::Graphics&, const juce::Path&, float width);                                                                                       // trazo del color actual; recto, sale mucho más barato que un trazo cualquiera
void neon (juce::Graphics&, const juce::Path&, juce::Colour, float width, float level);                                                             // trazo encendido; a 0, gris
void ledBar (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float level);                                                                   // tira de luz: 0 apagada, 1 a tope
void lights (juce::Graphics&, juce::Rectangle<float>, const std::vector<std::pair<juce::Colour, bool>>&, float size);                               // un punto por bloque, encendido o apagado

void inset (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour rim = stage::hairline);                                             // hueco oscuro: valores, listas y campos
void sheet (juce::Graphics&, juce::Rectangle<float>);                                                                                               // hoja de la mitad de abajo
} // namespace gsc
