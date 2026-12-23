#pragma once
#include "Light.h"
#include "engine/Rig.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace gsc
{
namespace colours
{
const juce::Colour stage   { 0xff0e121b },   // la sala, arriba
                   deck    { 0xff06080d },   // la sala, abajo, y los huecos oscuros
                   panel   { 0xff141925 },   // menús y diálogos, que no tienen luz detrás
                   raised  { 0xff1f2535 },
                   line    { 0xff30374a },
                   ivory   { 0xfff3f5fb },   // texto
                   dim     { 0xffb0b7c8 },
                   faint   { 0xff7c8499 },
                   accent  { 0xffb4caff },   // luz fría: lo activado y lo elegido. El color queda para escenas y bloques
                   chosen  { 0xff2b3550 },   // relleno de lo elegido
                   good    { 0xff86dca0 },
                   warn    { 0xfff0b35a },
                   danger  { 0xffef6a6a },
                   // Solo para los aparatos dibujados.
                   silk    { 0xffefe9db },   // serigrafía
                   lamp    { 0xffffb03a };   // piloto ámbar
}

juce::Font label (float height, bool bold = false);    // serigrafía de equipo, solo en los aparatos
juce::Font text (float height, bool bold = false);     // toda la interfaz
juce::Font title (float height);                       // nombres en grande
juce::Font caps (float height);                        // rótulos en mayúsculas, con aire entre letras
bool showsFocus (const juce::Component&);              // el aro de foco solo se ve al moverse con Tab, no al hacer clic
void setKeyboardNavigation (bool);
juce::String upper (const juce::String&);              // mayúsculas también para á, é, í, ó, ú, ü y ñ
juce::Colour enamel (const BlockType&);                // color de carcasa de cada bloque
juce::Colour glow (const BlockType&);                  // el mismo color, vivo, para usarlo sobre negro
juce::Colour sceneColour (int);
juce::Colour modeColour (FootMode);
const char* modeName (FootMode);
juce::String presetCode (int index);                   // 1A a 1H, 2A…: banco y pulsador
juce::String formatValue (const ParamInfo&, float);
double parseValue (const ParamInfo&, const juce::String&);
float proportion (const ParamInfo&, float value);      // posición de la perilla, de 0 a 1
void fitText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification, int lines = 1);
void card (juce::Graphics&, juce::Rectangle<float>, juce::Colour fill = colours::panel, juce::Colour border = colours::line, float radius = 10);
void halo (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour, float reach = 9);
void dashed (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour);

class Look final : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return text (14.0f, true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return text (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont().getTypefaceName() == juce::Font::getDefaultSansSerifFontName() ? text (14.0f) : l.getFont(); }
    juce::Font getPopupMenuFont() override { return text (15.0f); }
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
    juce::Font getAlertWindowTitleFont() override { return text (19.0f, true); }
    juce::Font getAlertWindowMessageFont() override { return text (15.0f); }
    juce::Font getAlertWindowFont() override { return text (15.0f); }
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool, const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    int getPopupMenuBorderSize() override { return 6; }
    int getMenuWindowFlags() override { return 0; }        // la sombra de Windows es cuadrada y el menú, redondeado
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>&, juce::TextLayout&) override;
    void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    int getDefaultScrollbarWidth() override { return 10; }
};

// Perilla con volumen, para los aparatos. `t` va de 0 a 1.
void drawKnob (juce::Graphics&, juce::Rectangle<float>, float t, juce::Colour cap, juce::Colour mark);
// Perilla plana de los paneles: arco de color desde `origin`, que marca el cero de los valores con signo.
void drawDial (juce::Graphics&, juce::Rectangle<float>, float t, float origin, juce::Colour arc, bool enabled = true);

enum class Icon { none, library, save, tuner, record, audio, live, chevronDown, chevronUp, left, right, more, close, copy, remove, power };
juce::Path iconPath (Icon, juce::Rectangle<float>);

// Botón de cristal, con texto, icono o los dos. Activado se enciende por dentro con su color.
class BarButton final : public juce::Button
{
public:
    explicit BarButton (const juce::String& t, const juce::String& tip = {}, Icon i = Icon::none) : Button (tip.isNotEmpty() ? tip : t), icon (i) { setButtonText (t); setTooltip (tip); setTitle (tip.isNotEmpty() ? tip : t); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool quiet = false, outlined = false;        // sin caja; con el borde de color aunque no esté activado
    juce::Colour lit = colours::accent;
    float size = 14.0f;
    float led = -1.0f;                           // piloto a la izquierda del texto, de 0 a 1; negativo = sin piloto
    Icon icon;
};
} // namespace gsc
