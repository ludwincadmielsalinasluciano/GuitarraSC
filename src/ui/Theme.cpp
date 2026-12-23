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
Font caps (float h) { return text (h, true).withExtraKerningFactor (0.11f); }
static bool keyboardNavigation = false;
bool showsFocus (const Component& c) { return keyboardNavigation && c.hasKeyboardFocus (true); }
void setKeyboardNavigation (bool on) { keyboardNavigation = on; }
String upper (const String& s) { return s.toUpperCase().replaceCharacters (u8 ("áéíóúüñ"), u8 ("ÁÉÍÓÚÜÑ")); }

Colour enamel (const BlockType& t)
{
    static const std::map<std::string, uint32> table {
        { "compresor", 0xff3d8f93 }, { "volumen", 0xff5a6069 }, { "wah", 0xff3a3d44 }, { "eq", 0xff51657d },
        { "boost", 0xffd9b23c }, { "overdrive", 0xff4e9a5b }, { "distorsion", 0xffd8692b }, { "fuzz", 0xffa93b45 },
        { "amp", 0xff2a2522 }, { "nam", 0xff1c3a3a }, { "cabina", 0xff2a2522 },
        { "chorus", 0xff3f78b8 }, { "flanger", 0xff7a5aa6 }, { "phaser", 0xffcf8a35 }, { "tremolo", 0xff8a5a44 },
        { "delay", 0xffc9c2b0 }, { "reverb", 0xff33508f }, { "tono", 0xffb84f86 },
        { "sostener", 0xff6fb4c9 }, { "rotatorio", 0xff6b4630 }, { "igualar", 0xff7f8c4a }, { "separar", 0xff4a5059 }, { "unir", 0xff4a5059 } };
    const auto it = table.find (t.id);
    return Colour (it != table.end() ? it->second : 0xff555555u);
}

Colour glow (const BlockType& t)
{
    static const std::map<std::string, uint32> table {
        { "compresor", 0xff62cfc4 }, { "volumen", 0xffa9aec4 }, { "wah", 0xffb7b1d6 }, { "eq", 0xff7fb0f2 },
        { "boost", 0xffecc954 }, { "overdrive", 0xff74cf86 }, { "distorsion", 0xfff08b4c }, { "fuzz", 0xffe8707c },
        { "amp", 0xfff0a350 }, { "nam", 0xff5fd6c0 }, { "cabina", 0xffd6a677 },
        { "chorus", 0xff68aef0 }, { "flanger", 0xffb08ce6 }, { "phaser", 0xfff0b25c }, { "tremolo", 0xffd99478 },
        { "delay", 0xffddd4bd }, { "reverb", 0xff7e9df5 }, { "tono", 0xffec86ba },
        { "sostener", 0xff80cfe6 }, { "rotatorio", 0xffcf9870 }, { "igualar", 0xffb9cb72 } };
    const auto it = table.find (t.id); return it != table.end() ? Colour (it->second) : colours::accent;
}
Colour sceneColour (int i) { static constexpr uint32 c[] { 0xff62cfc4, 0xff68aef0, 0xffb08ce6, 0xffecc954, 0xff86dca0, 0xffec86ba, 0xfff08b4c, 0xffe8707c }; return Colour (c[(size_t) std::clamp (i, 0, 7)]); }
Colour modeColour (FootMode m) { return m == FootMode::pedals ? colours::good : m == FootMode::scenes ? colours::accent : Colour (0xff6cbcf0); }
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
void card (Graphics& g, Rectangle<float> r, Colour fill, Colour border, float radius) { g.setColour (fill); g.fillRoundedRectangle (r, radius); g.setColour (border); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f); }
void halo (Graphics& g, Rectangle<float> r, float radius, Colour c, float reach) { for (float d = reach; d > 0; d -= 1.5f) { const float t = 1 - d / (reach + 1); g.setColour (c.withMultipliedAlpha (0.16f * t * t)); g.fillRoundedRectangle (r.expanded (d), radius + d); } }
void dashed (Graphics& g, Rectangle<float> r, float radius, Colour c)
{ Path p, d; p.addRoundedRectangle (r, radius); const float dash[] { 3.0f, 4.0f }; PathStrokeType (1.0f).createDashedStroke (d, p, dash, 2); g.setColour (c); g.fillPath (d); }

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
    const PathStrokeType stroke (thick, PathStrokeType::curved, PathStrokeType::rounded); Path track; track.addCentredArc (c.x, c.y, ring, ring, 0, kFrom, kTo, true); g.setColour (Colours::white.withAlpha (0.08f)); g.strokePath (track, stroke);
    if (std::abs (angle - start) > 0.02f) { Path lit; lit.addCentredArc (c.x, c.y, ring, ring, 0, std::min (start, angle), std::max (start, angle), true); g.setColour (enabled ? arc : arc.withAlpha (0.35f)); g.strokePath (lit, stroke); }
    const float body = ring - thick * 1.25f; const auto b = Rectangle<float> (body * 2, body * 2).withCentre (c); g.setGradientFill (ColourGradient (Colour (0xff24242f), b.getX(), b.getY(), Colour (0xff101017), b.getX(), b.getBottom(), false)); g.fillEllipse (b); g.setColour (Colours::white.withAlpha (0.07f)); g.drawEllipse (b.reduced (0.5f), 1);
    g.setColour (enabled ? colours::ivory : colours::faint); g.drawLine ({ c.getPointOnCircumference (body * 0.28f, angle), c.getPointOnCircumference (body * 0.84f, angle) }, std::max (2.0f, d * 0.038f));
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
    scheme.setUIColour (ColourScheme::highlightedText, colours::ivory); scheme.setUIColour (ColourScheme::highlightedFill, colours::chosen); scheme.setUIColour (ColourScheme::menuText, colours::ivory);
    setColourScheme (scheme);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::chosen); setColour (PopupMenu::highlightedTextColourId, colours::ivory); setColour (PopupMenu::headerTextColourId, colours::faint);
    setColour (TextButton::textColourOffId, colours::ivory); setColour (TextButton::textColourOnId, colours::ivory); setColour (TextButton::buttonOnColourId, colours::chosen);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack); setColour (ListBox::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::highlightColourId, colours::accent.withAlpha (0.35f)); setColour (TextEditor::highlightedTextColourId, colours::ivory); setColour (CaretComponent::caretColourId, colours::accent);
    setColour (TooltipWindow::backgroundColourId, colours::raised); setColour (TooltipWindow::textColourId, colours::ivory); setColour (TooltipWindow::outlineColourId, colours::line);
    setColour (ToggleButton::tickColourId, colours::accent); setColour (ToggleButton::tickDisabledColourId, colours::faint);
    setColour (Label::textColourId, colours::ivory);
}

Typeface::Ptr Look::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName()) { auto g = f; g.setTypefaceName ("Segoe UI"); return Font::getDefaultTypefaceForFont (g); }
    return Font::getDefaultTypefaceForFont (f);
}

// Una sola caja para todos los botones: oscura con borde fino; activada, rellena y con el borde de color.
static void drawBox (Graphics& g, Rectangle<float> r, bool on, bool outlined, bool over, bool down, bool focus, Colour lit)
{
    const float radius = std::min (8.0f, r.getHeight() * 0.3f); auto fill = on ? colours::stage.interpolatedWith (lit, 0.24f) : colours::panel; if (down) fill = fill.darker (0.3f); else if (over) fill = fill.brighter (0.10f);
    card (g, r.reduced (0.5f), fill, on || outlined ? lit : over ? colours::faint : colours::line, radius); if (focus) { g.setColour (colours::ivory.withAlpha (0.75f)); g.drawRoundedRectangle (r.reduced (2.5f), radius - 2, 1.0f); }
}
void Look::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) { drawBox (g, b.getLocalBounds().toFloat(), b.getToggleState(), false, over, down, showsFocus (b), colours::accent); }
void Look::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (text (14.0f, true)); g.setColour (colours::ivory.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred, 1, 0.8f);
}
void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c)
{
    const auto r = Rectangle<int> (w, h).toFloat(); card (g, r.reduced (0.5f), colours::deck, showsFocus (c) ? colours::accent : colours::line, 7);
    g.setColour (colours::dim); g.strokePath (iconPath (Icon::chevronDown, Rectangle<float> (12, 12).withCentre ({ r.getRight() - 16, r.getCentreY() })), PathStrokeType (1.5f));
}
void Look::drawPopupMenuBackground (Graphics& g, int w, int h) { g.fillAll (colours::panel); g.setColour (colours::line.brighter (0.15f)); g.drawRect (0, 0, w, h); }
void Look::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& r, const String& s) { g.setFont (caps (11.5f)); g.setColour (colours::faint.brighter (0.25f)); g.drawFittedText (upper (s), r.reduced (12, 0).withTrimmedTop (4), Justification::centredLeft, 1); }
void Look::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&) { g.setColour (colours::deck); g.fillRoundedRectangle (Rectangle<int> (w, h).toFloat(), 7); }
void Look::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& e)
{ g.setColour (e.hasKeyboardFocus (true) ? colours::accent : colours::line); g.drawRoundedRectangle (Rectangle<int> (w, h).toFloat().reduced (0.5f), 7, 1); }
void Look::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down)
{
    const auto r = (vertical ? Rectangle<int> (x, start, w, size) : Rectangle<int> (start, y, size, h)).toFloat().reduced (3);
    g.setColour (over || down ? colours::faint : colours::line.brighter (0.2f)); g.fillRoundedRectangle (r, 2);
}

void BarButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat(); const bool on = getToggleState(), alone = getButtonText().isEmpty();
    if (on || ! quiet || over || down || showsFocus (*this)) drawBox (g, r, on, outlined, over, down, showsFocus (*this), lit);
    const auto ink = (on || outlined ? lit.interpolatedWith (colours::ivory, on ? 0.45f : 0.0f) : quiet && ! over ? colours::dim : colours::ivory).withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f); g.setColour (ink); g.setFont (gsc::text (size, true));
    auto area = getLocalBounds().reduced (alone ? 0 : 7, 0);
    if (icon != Icon::none)
    {
        const float s = icon == Icon::left || icon == Icon::right ? size : size * 1.12f; const int w = alone ? 0 : std::min (area.getWidth() - (int) s - 7, GlyphArrangement::getStringWidthInt (gsc::text (size, true), getButtonText()) + 4); auto box = alone ? r : area.toFloat().withSizeKeepingCentre ((float) w + s + 7, r.getHeight());
        const auto p = iconPath (icon, (alone ? box : box.removeFromLeft (s)).withSizeKeepingCentre (s, s)); if (icon == Icon::record || icon == Icon::more) g.fillPath (p); else g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded)); if (alone) return; area = box.withTrimmedLeft (7).toNearestInt();
    }
    g.drawFittedText (getButtonText(), area, Justification::centred, 1, 0.8f);
}
} // namespace gsc
