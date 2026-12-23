#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace gsc
{
// Luz y cristal. Cada luz dice algo: el ambiente es la escena, el charco bajo un aparato es que suena,
// el cable brilla con la señal que lleva y el foco blanco señala lo que se edita. Lo demás es cristal, para que se vea a través.

bool calm();                                                     // sin luces en movimiento: nada late ni viaja, solo se enciende y se apaga
void setMotion (bool);                                           // se elige en Audio y MIDI
float loudness (float peak) noexcept;                            // de pico lineal a luz, de 0 a 1
float beatLight (float bpm, bool restart = false);               // destello al ritmo; `restart` lo pone en hora al marcar el tempo

void bloom (juce::Graphics&, juce::Point<float> centre, float rx, float ry, juce::Colour, float alpha);                                              // mancha de luz suave
void shine (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Point<float> from, float rx, float ry, juce::Colour, float alpha);          // la misma luz, sin salirse de una tarjeta
juce::Image spotlight (int width, int height, float top, float neck, float alpha);      // haz de un foco, ya dibujado
void neon (juce::Graphics&, const juce::Path&, juce::Colour, float width, float level);                                                             // trazo encendido
void ledBar (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float level);                                                                   // tira de luz: 0 apagada, 1 a tope
void lights (juce::Graphics&, juce::Rectangle<float>, const std::vector<std::pair<juce::Colour, bool>>&, float size);                               // un punto por bloque, encendido o apagado

void glass (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour tint = juce::Colours::white, float amount = 1);                     // tarjeta translúcida con el filo iluminado
void inset (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour rim = juce::Colours::white, float rimAlpha = 0.10f);                 // hueco oscuro: valores, listas y campos
void sheet (juce::Graphics&, juce::Rectangle<float>, juce::Colour tint);                                                                            // hoja ahumada de la mitad de abajo

// El fondo de la ventana. Se guarda ya dibujado: los vúmetros repintan encima muchas veces por segundo.
class Backdrop
{
public:
    void paint (juce::Graphics&, juce::Rectangle<int>, juce::Colour key, juce::Colour fill, float level = 1);
private:
    juce::Image image; juce::Colour shownKey, shownFill; float shownLevel = -1;
};
} // namespace gsc
