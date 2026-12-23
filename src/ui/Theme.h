#pragma once
#include "engine/Rig.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace gsc
{
namespace colours
{
const juce::Colour stage   { 0xff17191d },   // fondo general, grafito frío
                   deck    { 0xff0e1013 },   // tablero de la pedalera
                   rail    { 0xff24282e },
                   panel   { 0xff1f2227 },
                   raised  { 0xff2b2f36 },
                   line    { 0xff363b43 },
                   ivory   { 0xffefe9db },   // texto y serigrafía
                   dim     { 0xffa19d92 },
                   faint   { 0xff6d6b66 },
                   lamp    { 0xffffb03a },   // piloto ámbar: lo seleccionado o activo
                   good    { 0xff63c98a },
                   danger  { 0xffef5b4c };
}

juce::Font label (float height, bool bold = false);    // serigrafía de equipo
juce::Font text (float height, bool bold = false);     // textos de lectura
juce::Colour enamel (const BlockType&);                // color de carcasa de cada bloque
juce::String formatValue (const ParamInfo&, float);
double parseValue (const ParamInfo&, const juce::String&);
void fitText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification, int lines = 1);

class Look final : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return text (14.0f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return text (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    juce::Font getPopupMenuFont() override { return text (15.0f); }
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override;
    void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    int getDefaultScrollbarWidth() override { return 10; }
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
};

// Perilla dibujada: `t` de 0 a 1. Se usa igual en miniatura y en grande.
void drawKnob (juce::Graphics&, juce::Rectangle<float>, float t, juce::Colour cap, juce::Colour mark, float origin, juce::Colour arc, bool enabled = true);

// Botón de texto con estado encendido (piloto ámbar) para barras.
class BarButton : public juce::Button
{
public:
    explicit BarButton (const juce::String& textToShow, const juce::String& help = {}) : Button (textToShow) { setTooltip (help); setTitle (textToShow); }
    juce::Colour lit { colours::lamp };
    bool quiet = false;                     // sin fondo mientras no se use
    float size = 14.0f;
    void paintButton (juce::Graphics&, bool, bool) override;
};
} // namespace gsc
