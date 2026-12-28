#include "Theme.h"

namespace gsc
{
using namespace juce;

Font label (float h, bool bold) { return Font (FontOptions ("Bahnschrift", h, bold ? Font::bold : Font::plain)); }
Font text (float h, bool bold)
{
    static const String face = Font::findAllTypefaceNames().contains ("Segoe UI Variable Text") ? "Segoe UI Variable Text" : "Segoe UI";      // la primera solo está en Windows 11
    return Font (FontOptions (face, bold ? "Semibold" : "Regular", h));
}
Font title (float h)
{
    static const String face = Font::findAllTypefaceNames().contains ("Segoe UI Variable Display") ? "Segoe UI Variable Display" : "Segoe UI";
    return Font (FontOptions (face, "Semibold", h));
}
Font caps (float h) { return text (h, true).withExtraKerningFactor (0.11f); }
static bool keyboardNavigation = false;
bool showsFocus (const Component& c) { return keyboardNavigation && c.hasKeyboardFocus (true); }
void setKeyboardNavigation (bool on) { keyboardNavigation = on; }
String upper (const String& s) { return s.toUpperCase().replaceCharacters (u8 ("áéíóúüñ"), u8 ("ÁÉÍÓÚÜÑ")); }

Colour enamel (const BlockType& t, const ModelInfo* m)
{
    if (m != nullptr && m->body != 0) return Colour (m->body);
    static const std::map<std::string, uint32> table {
        { "compresor", 0xff3d8f93 }, { "volumen", 0xff5a6069 }, { "wah", 0xff3a3d44 }, { "eq", 0xff51657d },
        { "boost", 0xffd9b23c }, { "overdrive", 0xff4e9a5b }, { "distorsion", 0xffd8692b }, { "fuzz", 0xffa93b45 },
        { "amp", 0xff2a2522 }, { "nam", 0xff1c3a3a }, { "cabina", 0xff2a2522 },
        { "chorus", 0xff3f78b8 }, { "flanger", 0xff7a5aa6 }, { "phaser", 0xffcf8a35 }, { "tremolo", 0xff8a5a44 },
        { "delay", 0xffc9c2b0 }, { "reverb", 0xff33508f }, { "tono", 0xffb84f86 },
        { "sostener", 0xff6fb4c9 }, { "rotatorio", 0xff6b4630 }, { "igualar", 0xff7f8c4a }, { "puerta", 0xff7b858f }, { "vibrato", 0xff4b9cc0 }, { "octavador", 0xff7a4a2c }, { "eq7", 0xffb9bdc2 }, { "eq10", 0xff8f959c }, { "eq5", 0xff4a4036 }, { "eqpultec", 0xff2f4a78 }, { "eqconsola", 0xff4a5c78 }, { "eqapi", 0xff2b2e33 }, { "separar", 0xff4a5059 }, { "unir", 0xff4a5059 } };
    const auto it = table.find (t.id);
    return Colour (it != table.end() ? it->second : 0xff555555u);
}

Colour glow (const BlockType& t, const ModelInfo* m)
{
    if (m != nullptr && m->light != 0) return Colour (m->light);
    static const std::map<std::string, uint32> table {
        { "compresor", 0xff62cfc4 }, { "volumen", 0xffa9aec4 }, { "wah", 0xffb7b1d6 }, { "eq", 0xff7fb0f2 },
        { "boost", 0xffecc954 }, { "overdrive", 0xff74cf86 }, { "distorsion", 0xfff08b4c }, { "fuzz", 0xffe8707c },
        { "amp", 0xfff0a350 }, { "nam", 0xff5fd6c0 }, { "cabina", 0xffd6a677 },
        { "chorus", 0xff68aef0 }, { "flanger", 0xffb08ce6 }, { "phaser", 0xfff0b25c }, { "tremolo", 0xffd99478 },
        { "delay", 0xffddd4bd }, { "reverb", 0xff7e9df5 }, { "tono", 0xffec86ba },
        { "sostener", 0xff80cfe6 }, { "rotatorio", 0xffcf9870 }, { "igualar", 0xffb9cb72 }, { "puerta", 0xffd7e6f5 }, { "vibrato", 0xff9fe8ff }, { "octavador", 0xffffa66e }, { "eq7", 0xffd7e6f5 }, { "eq10", 0xff9fd0ff }, { "eq5", 0xffffb27a }, { "eqpultec", 0xff9fc4ff }, { "eqconsola", 0xffff9a8a }, { "eqapi", 0xff8fc0ff } };
    const auto it = table.find (t.id); return it != table.end() ? Colour (it->second) : colours::accent;
}
String deviceName (const BlockType& t, const ModelInfo* m) { return u8 (m != nullptr ? m->name : t.name); }
String deviceName (const Block& b) { return b.type.group == Group::cab && b.file.loaded ? u8 (b.file.title) : deviceName (b.type, b.model()); }
String faceName (const Block& b) { return b.type.models.size() > 1 || b.file.loaded ? deviceName (b) : u8 (b.type.shortName); }
String gearName (const ModelInfo& m) { return u8 (m.gear).upToFirstOccurrenceOf (" (", false, false).upToFirstOccurrenceOf (",", false, false); }
String inspiration (const ModelInfo& m, bool whole) { return u8 (m.maker) + " " + (whole ? u8 (m.gear) : gearName (m)); }
String inspiration (const Block& b) { const auto* m = b.model(); return m == nullptr || (b.type.group == Group::cab && b.file.loaded) ? String() : inspiration (*m); }
const char* modeName (FootMode m) { return m == FootMode::pedals ? "Pedales" : m == FootMode::scenes ? "Escenas" : "Presets"; }
String presetCode (int i) { return i < 0 ? String() : String (i / kFeet + 1) + String::charToString ((juce_wchar) ('A' + i % kFeet)); }

String formatValue (const ParamInfo& p, float v)
{
    const auto n = [] (float x, int d) { return String (x, d); };
    switch (p.unit)
    {
        case Unit::ten:       return n (v, 1);
        case Unit::percent:   return String (roundToInt (v)) + " %";
        case Unit::dB:        return v <= p.min && p.min <= -59.0f ? u8 ("−∞") : (std::abs (v) < 0.05f ? String ("0.0") : (v > 0 ? "+" : u8 ("−")) + n (std::abs (v), 1)) + " dB";
        case Unit::hz:        return v >= 1000 ? n (v / 1000, 2) + " kHz" : v < 20 ? n (v, 2) + " Hz" : String (roundToInt (v)) + " Hz";
        case Unit::ms:        return (v < 10 ? n (v, 1) : String (roundToInt (v))) + " ms";
        case Unit::seconds:   return n (v, 1) + " s";
        case Unit::semitones: return (v > 0 ? "+" : v < 0 ? u8 ("−") : String()) + n (std::abs (v), std::abs (v - std::round (v)) < 0.05f ? 0 : 1);
        case Unit::cents:     return String (roundToInt (v)) + " ct";
        case Unit::ratio:     return n (v, 1) + (p.max >= 20 ? ":1" : "");
        case Unit::degrees:   return String (roundToInt (v)) + u8 ("°");
        case Unit::choice:    return u8 (p.choices[(size_t) std::clamp (roundToInt (v), 0, (int) p.choices.size() - 1)]);
        case Unit::dBu:       return n (v, 1) + " dBu";
        case Unit::pan:       return std::abs (v) < 0.5f ? String ("Centro") : (v < 0 ? "Izq. " : "Der. ") + String (roundToInt (std::abs (v)));
        case Unit::toggle:    return v > 0.5f ? u8 ("Sí") : "No";
    }
    return {};
}

double parseValue (const ParamInfo& p, const String& s)
{
    const auto t = s.trim().replaceCharacter (',', '.').replace (u8 ("−"), "-");
    double v = t.retainCharacters ("0123456789.-").getDoubleValue();
    if (p.unit == Unit::hz && t.containsIgnoreCase ("k")) v *= 1000;
    if (p.unit == Unit::pan && t.startsWithIgnoreCase ("i")) v = -std::abs (t.retainCharacters ("0123456789").getDoubleValue());
    else if (p.unit == Unit::pan && t.startsWithIgnoreCase ("d")) v = t.retainCharacters ("0123456789").getDoubleValue();
    return v;
}

void fitText (Graphics& g, const String& s, Rectangle<float> r, Justification j, int lines)
{ g.drawFittedText (s, r.toNearestInt(), j, lines, 0.75f); }

float proportion (const ParamInfo& p, float v)
{
    float t = (v - p.min) / (p.max - p.min);
    if (p.centre > 0) { const float mid = (p.centre - p.min) / (p.max - p.min); t = std::pow (std::max (t, 0.0f), std::log (0.5f) / std::log (mid)); }
    return clamp01 (t);
}
void halo (Graphics& g, Rectangle<float> r, float radius, Colour c, float reach) { const float step = std::max (1.5f, reach / 8); for (float d = reach; d > 0; d -= step) { const float t = 1 - d / (reach + 1); g.setColour (c.withMultipliedAlpha (0.105f * step * t * t)); g.fillRoundedRectangle (r.expanded (d), radius + d); } }

static constexpr float kFrom = -2.36f, kTo = 2.36f;
void drawKnob (Graphics& g, Rectangle<float> r, float t, Colour cap, Colour mark)
{
    const float d = std::min (r.getWidth(), r.getHeight()), body = d * 0.47f, angle = kFrom + t * (kTo - kFrom); const auto c = r.getCentre(); const auto b = Rectangle<float> (body * 2, body * 2).withCentre (c);
    g.setGradientFill (ColourGradient (cap.brighter (0.35f), b.getX(), b.getY(), cap.darker (0.55f), b.getRight(), b.getBottom(), false)); g.fillEllipse (b);
    if (d > 26)
    {
        // Moleteado del borde y tapa superior: solo se aprecian en grande.
        g.setColour (Colours::black.withAlpha (0.22f));
        for (int i = 0; i < 24; ++i) { const float a = angle + (float) i * MathConstants<float>::twoPi / 24; g.drawLine ({ c.getPointOnCircumference (body * 0.86f, a), c.getPointOnCircumference (body * 0.99f, a) }, 1.0f); }
        const auto top = b.reduced (body * 0.2f); g.setGradientFill (ColourGradient (cap.brighter (0.22f), top.getX(), top.getY(), cap.darker (0.3f), top.getRight(), top.getBottom(), false)); g.fillEllipse (top);
    }
    g.setColour (mark); g.drawLine ({ c.getPointOnCircumference (body * 0.15f, angle), c.getPointOnCircumference (body * 0.9f, angle) }, std::max (1.4f, d * 0.05f));
}
void drawDial (Graphics& g, Rectangle<float> r, float t, float origin, Colour arc, bool enabled)
{
    const float d = std::min (r.getWidth(), r.getHeight()), thick = std::max (3.0f, d * 0.062f), ring = d * 0.5f - thick * 0.5f - 1, angle = kFrom + t * (kTo - kFrom), start = kFrom + origin * (kTo - kFrom); const auto c = r.getCentre();
    // El arco es la única luz de la perilla. El cuerpo es una pieza de cristal gris, como los botones.
    const float body = ring - thick * 1.35f; const auto b = Rectangle<float> (body * 2, body * 2).withCentre (c);
    const PathStrokeType stroke (thick, PathStrokeType::curved, PathStrokeType::rounded); Path track; track.addCentredArc (c.x, c.y, ring, ring, 0, kFrom, kTo, true); g.setColour (stage::meterBlack); g.strokePath (track, stroke); g.setColour (stage::off.withAlpha (0.75f)); g.strokePath (track, PathStrokeType (thick * 0.62f, PathStrokeType::curved, PathStrokeType::rounded));
    const auto ink = enabled ? stage::onDark (arc) : colours::faint; if (std::abs (angle - start) > 0.02f) { Path lit; lit.addCentredArc (c.x, c.y, ring, ring, 0, std::min (start, angle), std::max (start, angle), true); if (enabled) { g.setColour (ink.withAlpha (0.16f)); g.strokePath (lit, PathStrokeType (thick * 2.0f, PathStrokeType::curved, PathStrokeType::rounded)); } g.setColour (ink); g.strokePath (lit, stroke); }
    g.setGradientFill (ColourGradient (stage::controlHover, b.getX(), b.getY(), stage::well, b.getX(), b.getBottom(), false)); g.fillEllipse (b); g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.30f), b.getX(), b.getY(), Colours::white.withAlpha (0.05f), b.getRight(), b.getBottom(), false)); g.drawEllipse (b.reduced (0.5f), 1);
    g.setColour (enabled ? Colours::white : colours::faint); g.drawLine ({ c.getPointOnCircumference (body * 0.42f, angle), c.getPointOnCircumference (body * 0.86f, angle) }, std::max (2.0f, d * 0.036f));
}

Path iconPath (Icon i, Rectangle<float> r)
{
    Path p; const auto at = [&] (float x, float y) { return Point<float> (r.getX() + r.getWidth() * x, r.getY() + r.getHeight() * y); }; const auto line = [&] (float a, float b, float c, float d) { p.startNewSubPath (at (a, b)); p.lineTo (at (c, d)); }; const float w = r.getWidth();
    const auto ring = [&] (float x, float y, float rad) { p.addEllipse (Rectangle<float> (rad * 2 * w, rad * 2 * w).withCentre (at (x, y))); };
    switch (i)
    {
        case Icon::library: for (float y : { 0.2f, 0.5f, 0.8f }) { line (0.32f, y, 0.95f, y); line (0.06f, y, 0.12f, y); } break;
        case Icon::save: p.startNewSubPath (at (0.1f, 0.1f)); p.lineTo (at (0.72f, 0.1f)); p.lineTo (at (0.9f, 0.28f)); p.lineTo (at (0.9f, 0.9f)); p.lineTo (at (0.1f, 0.9f)); p.closeSubPath(); p.startNewSubPath (at (0.28f, 0.9f)); p.lineTo (at (0.28f, 0.56f)); p.lineTo (at (0.72f, 0.56f)); p.lineTo (at (0.72f, 0.9f)); line (0.32f, 0.12f, 0.32f, 0.32f); line (0.32f, 0.32f, 0.62f, 0.32f); break;
        case Icon::tuner: p.addCentredArc (at (0.5f, 0.66f).x, at (0.5f, 0.66f).y, w * 0.45f, w * 0.45f, 0, -1.75f, 1.75f, true); line (0.5f, 0.66f, 0.68f, 0.38f); break;
        case Icon::record: ring (0.5f, 0.5f, 0.32f); break;
        case Icon::audio: line (0.2f, 0.08f, 0.2f, 0.92f); line (0.5f, 0.08f, 0.5f, 0.92f); line (0.8f, 0.08f, 0.8f, 0.92f); line (0.08f, 0.62f, 0.32f, 0.62f); line (0.38f, 0.32f, 0.62f, 0.32f); line (0.68f, 0.7f, 0.92f, 0.7f); break;
        case Icon::live: p.addRoundedRectangle (Rectangle<float> (at (0.04f, 0.14f), at (0.96f, 0.78f)), w * 0.1f); line (0.3f, 0.95f, 0.7f, 0.95f); p.addTriangle (at (0.42f, 0.31f), at (0.66f, 0.46f), at (0.42f, 0.61f)); break;
        case Icon::chevronDown: p.startNewSubPath (at (0.2f, 0.36f)); p.lineTo (at (0.5f, 0.66f)); p.lineTo (at (0.8f, 0.36f)); break;
        case Icon::chevronUp: p.startNewSubPath (at (0.2f, 0.64f)); p.lineTo (at (0.5f, 0.34f)); p.lineTo (at (0.8f, 0.64f)); break;
        case Icon::left: p.startNewSubPath (at (0.62f, 0.2f)); p.lineTo (at (0.32f, 0.5f)); p.lineTo (at (0.62f, 0.8f)); break;
        case Icon::right: p.startNewSubPath (at (0.38f, 0.2f)); p.lineTo (at (0.68f, 0.5f)); p.lineTo (at (0.38f, 0.8f)); break;
        case Icon::more: for (float x : { 0.18f, 0.5f, 0.82f }) ring (x, 0.5f, 0.05f); break;
        case Icon::close: line (0.2f, 0.2f, 0.8f, 0.8f); line (0.8f, 0.2f, 0.2f, 0.8f); break;
        case Icon::copy: p.addRoundedRectangle (Rectangle<float> (at (0.32f, 0.32f), at (0.94f, 0.94f)), w * 0.1f); p.startNewSubPath (at (0.2f, 0.68f)); p.lineTo (at (0.06f, 0.68f)); p.lineTo (at (0.06f, 0.06f)); p.lineTo (at (0.68f, 0.06f)); p.lineTo (at (0.68f, 0.2f)); break;
        case Icon::remove: line (0.1f, 0.24f, 0.9f, 0.24f); line (0.38f, 0.1f, 0.62f, 0.1f); p.startNewSubPath (at (0.22f, 0.24f)); p.lineTo (at (0.28f, 0.92f)); p.lineTo (at (0.72f, 0.92f)); p.lineTo (at (0.78f, 0.24f)); break;
        case Icon::power: p.addCentredArc (at (0.5f, 0.56f).x, at (0.5f, 0.56f).y, w * 0.38f, w * 0.38f, 0, 0.6f, MathConstants<float>::twoPi - 0.6f, true); line (0.5f, 0.06f, 0.5f, 0.5f); break;
        case Icon::none: break;
    }
    return p;
}

// ------------------------------------------------------------------------------------------------
Look::Look()
{
    auto scheme = getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, colours::panel); scheme.setUIColour (ColourScheme::widgetBackground, colours::raised);
    scheme.setUIColour (ColourScheme::menuBackground, colours::panel); scheme.setUIColour (ColourScheme::outline, colours::line);
    scheme.setUIColour (ColourScheme::defaultText, colours::ivory); scheme.setUIColour (ColourScheme::defaultFill, colours::accent);
    scheme.setUIColour (ColourScheme::highlightedText, Colours::white); scheme.setUIColour (ColourScheme::highlightedFill, colours::accent); scheme.setUIColour (ColourScheme::menuText, colours::ivory);
    setColourScheme (scheme);
    setColour (PopupMenu::backgroundColourId, colours::panel); setColour (PopupMenu::highlightedBackgroundColourId, stage::controlHover); setColour (PopupMenu::highlightedTextColourId, Colours::white); setColour (PopupMenu::headerTextColourId, colours::dim);
    setColour (TextButton::textColourOffId, colours::ivory); setColour (TextButton::textColourOnId, Colours::white); setColour (TextButton::buttonOnColourId, colours::accent);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack); setColour (ListBox::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::highlightColourId, colours::accent.withAlpha (0.35f)); setColour (TextEditor::highlightedTextColourId, Colours::white); setColour (CaretComponent::caretColourId, colours::accent);
    setColour (TooltipWindow::backgroundColourId, colours::raised); setColour (TooltipWindow::textColourId, colours::ivory); setColour (TooltipWindow::outlineColourId, colours::line);
    setColour (ToggleButton::tickColourId, colours::accent); setColour (ToggleButton::tickDisabledColourId, colours::line);
    setColour (Label::textColourId, colours::ivory);
}

Typeface::Ptr Look::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName()) { auto g = f; g.setTypefaceName ("Segoe UI"); return Font::getDefaultTypefaceForFont (g); }
    return Font::getDefaultTypefaceForFont (f);
}

// Una sola caja para todos los botones: apagada es cristal gris con el borde marcado; encendida se llena de su color.
static void drawBox (Graphics& g, Rectangle<float> r, bool on, bool outlined, bool over, bool down, bool focus, Colour lit)
{
    r = r.reduced (down ? 1.5f : 0.5f); const float radius = std::min (17.0f, r.getHeight() * 0.5f); const auto fill = on ? stage::mix (lit, Colours::white, over ? 0.18f : 0.0f) : over ? stage::controlHover : stage::control;
    stage::body (g, r, radius, down ? fill.darker (0.12f) : fill, on, on || outlined ? lit : over ? stage::mix (colours::line, Colours::white, 0.25f) : colours::line);
    if (focus) { g.setColour (Colours::white); g.drawRoundedRectangle (r.reduced (2.5f), radius - 2, 1.4f); }
}
void Look::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) { drawBox (g, b.getLocalBounds().toFloat(), b.getToggleState(), false, over, down, showsFocus (b), colours::accent); }
void Look::drawButtonText (Graphics& g, TextButton& b, bool over, bool)
{
    g.setFont (text (14.0f, true)); g.setColour ((b.getToggleState() ? stage::inkLit (colours::accent) : over ? Colours::white : colours::ivory).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred, 1, 0.8f);
}
void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c)
{
    const auto r = Rectangle<int> (w, h).toFloat(); inset (g, r, 10, showsFocus (c) ? colours::accent : colours::line);
    g.setColour (colours::dim); g.strokePath (iconPath (Icon::chevronDown, Rectangle<float> (12, 12).withCentre ({ r.getRight() - 16, r.getCentreY() })), PathStrokeType (1.5f));
}
void Look::drawPopupMenuBackground (Graphics& g, int w, int h)
{ const auto r = Rectangle<int> (w, h).toFloat(); const float radius = Desktop::canUseSemiTransparentWindows() ? 12.0f : 0.0f; g.setColour (findColour (PopupMenu::backgroundColourId)); g.fillRoundedRectangle (r, radius); stage::rim (g, r, radius, colours::line, 0.6f); }
void Look::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool separator, bool active, bool highlighted, bool ticked, bool subMenu, const String& s, const String& shortcut, const Drawable* picture, const Colour* colour)
{
    if (separator) { g.setColour (stage::hairline.brighter (0.15f)); g.fillRect (area.reduced (12, 0).withSizeKeepingCentre (area.getWidth() - 24, 1)); return; }
    auto r = area.reduced (6, 1); if (highlighted && active) stage::body (g, r.toFloat(), 9, stage::controlHover, false, colours::accent.withAlpha (0.7f), 1.0f);
    r.reduce (8, 0); auto mark = r.removeFromLeft (16).toFloat(); r.removeFromLeft (8); const auto ink = (colour != nullptr ? *colour : ticked && picture != nullptr ? stage::mix (colours::accent, Colours::white, highlighted ? 0.5f : 0.15f) : highlighted && active ? Colours::white : colours::ivory).withMultipliedAlpha (active ? 1.0f : 0.45f);
    if (picture != nullptr) picture->drawWithin (g, mark.withSizeKeepingCentre (14, 14), RectanglePlacement::centred | RectanglePlacement::onlyReduceInSize, active ? 1.0f : 0.4f); else if (ticked) { const auto dot = Rectangle<float> (7, 7).withCentre (mark.getCentre()); halo (g, dot, 3.5f, colours::accent, 5); g.setColour (colours::accent); g.fillEllipse (dot); }
    g.setColour (ink); if (subMenu) g.strokePath (iconPath (Icon::right, r.removeFromRight (12).toFloat().withSizeKeepingCentre (11, 11)), PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setFont (getPopupMenuFont()); g.drawFittedText (s, r, Justification::centredLeft, 1); if (shortcut.isNotEmpty()) { g.setColour (colours::dim); g.setFont (text (12.5f)); g.drawText (shortcut, r, Justification::centredRight, true); }
}
void Look::drawAlertBox (Graphics& g, AlertWindow& w, const Rectangle<int>&, TextLayout& words)
{
    const auto r = w.getLocalBounds().toFloat(); const auto tint = w.getAlertType() == MessageBoxIconType::WarningIcon ? colours::danger : colours::accent; g.fillAll (colours::panel);
    g.setColour (colours::line); g.drawRect (w.getLocalBounds()); ledBar (g, Rectangle<float> (46, 3).withCentre ({ r.getCentreX(), 14 }), tint, 1); words.draw (g, w.getLocalBounds().withTop (30).withTrimmedBottom (getAlertWindowButtonHeight() - 10).reduced (1, 0).toFloat());
}
void Look::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& r, const String& s) { g.setFont (caps (11.5f)); g.setColour (colours::dim); g.drawFittedText (upper (s), r.reduced (12, 0).withTrimmedTop (4), Justification::centredLeft, 1); }
void Look::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&) { inset (g, Rectangle<int> (w, h).toFloat(), 17, Colours::transparentBlack); }
void Look::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& e)
{ const auto r = Rectangle<int> (w, h).toFloat().reduced (0.5f); g.setColour (e.hasKeyboardFocus (true) ? colours::accent : colours::line); g.drawRoundedRectangle (r, std::min (17.0f, r.getHeight() * 0.5f), 1); }
void Look::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down)
{
    const auto r = (vertical ? Rectangle<int> (x, start, w, size) : Rectangle<int> (start, y, size, h)).toFloat().reduced (3);
    g.setColour (over || down ? colours::faint : colours::line); g.fillRoundedRectangle (r, 2);
}
void Look::drawTickBox (Graphics& g, Component& c, float x, float y, float w, float h, bool ticked, bool enabled, bool over, bool)
{
    const auto r = Rectangle<float> (x, y, w, h).reduced (0.5f); stage::body (g, r, 5, ticked ? colours::accent : over ? stage::controlHover : stage::control, ticked, ticked ? colours::accent : colours::line, enabled ? 0.88f : 0.4f);
    if (ticked) { const auto tick = getTickShape (0.75f); g.setColour (stage::inkLit (colours::accent)); g.fillPath (tick, tick.getTransformToScaleToFit (r.reduced (w * 0.22f, h * 0.26f), true)); } ignoreUnused (c);
}

void BarButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat(); const bool on = getToggleState(), alone = getButtonText().isEmpty();
    if (on || ! quiet || over || down || showsFocus (*this)) drawBox (g, r, on, outlined, over, down, showsFocus (*this), lit);
    const auto ink = (on ? stage::inkLit (lit) : outlined ? stage::onDark (lit) : over ? Colours::white : quiet ? stage::mix (colours::dim, colours::ivory, 0.4f) : colours::ivory).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f); g.setColour (ink); g.setFont (gsc::text (size, true));
    auto area = getLocalBounds().reduced (alone ? 0 : 7, 0);
    if (led >= 0) { const auto dot = area.removeFromLeft (14).toFloat().withSizeKeepingCentre (7, 7); g.setColour (stage::mix (colours::line, lit, led)); g.fillEllipse (dot); if (led > 0.02f) bloom (g, dot.getCentre(), 12, 12, lit, 0.55f * led); g.setColour (ink); }
    if (icon != Icon::none)
    {
        const float s = icon == Icon::left || icon == Icon::right ? size : size * 1.12f; const int w = alone ? 0 : std::min (area.getWidth() - (int) s - 7, GlyphArrangement::getStringWidthInt (gsc::text (size, true), getButtonText()) + 4); auto box = alone ? r : area.toFloat().withSizeKeepingCentre ((float) w + s + 7, r.getHeight());
        const auto p = iconPath (icon, (alone ? box : box.removeFromLeft (s)).withSizeKeepingCentre (s, s)); if (icon == Icon::record || icon == Icon::more) g.fillPath (p); else g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded)); if (alone) return; area = box.withTrimmedLeft (7).toNearestInt();
    }
    g.drawFittedText (getButtonText(), area, Justification::centred, 1, 0.8f);
}
} // namespace gsc
