#include "Theme.h"

namespace gsc
{
using namespace juce;

Font label (float h, bool bold) { return Font (FontOptions ("Bahnschrift", h, bold ? Font::bold : Font::plain)); }
Font text (float h, bool bold)  { return Font (FontOptions ("Segoe UI", h, bold ? Font::bold : Font::plain)); }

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

void drawKnob (Graphics& g, Rectangle<float> r, float t, Colour cap, Colour mark, float origin, Colour arc, bool enabled)
{
    const float d = std::min (r.getWidth(), r.getHeight()), radius = d * 0.5f; const auto c = r.getCentre();
    constexpr float from = -2.36f, to = 2.36f; const float angle = from + t * (to - from);
    const bool large = d > 40;
    if (large)
    {
        const float ringR = radius - 3; const PathStrokeType stroke (std::max (2.5f, d * 0.042f), PathStrokeType::curved, PathStrokeType::rounded);
        Path track; track.addCentredArc (c.x, c.y, ringR, ringR, 0, from, to, true); g.setColour (Colours::black.withAlpha (0.38f)); g.strokePath (track, stroke);
        const float start = from + origin * (to - from);     // el arco nace en el cero del parámetro
        if (std::abs (angle - start) > 0.02f) { Path lit; lit.addCentredArc (c.x, c.y, ringR, ringR, 0, std::min (start, angle), std::max (start, angle), true); g.setColour (enabled ? arc : arc.withAlpha (0.35f)); g.strokePath (lit, stroke); }
    }
    const float body = large ? radius * 0.76f : radius * 0.94f; const auto b = Rectangle<float> (body * 2, body * 2).withCentre (c);
    if (large) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (b.translated (0, d * 0.035f).expanded (1)); }
    g.setGradientFill (ColourGradient (cap.brighter (0.35f), b.getX(), b.getY(), cap.darker (0.55f), b.getRight(), b.getBottom(), false)); g.fillEllipse (b);
    if (large)
    {
        // Moleteado del borde y tapa superior.
        g.setColour (Colours::black.withAlpha (0.22f));
        for (int i = 0; i < 28; ++i) { const float a = angle + (float) i * MathConstants<float>::twoPi / 28; g.drawLine ({ c.getPointOnCircumference (body * 0.86f, a), c.getPointOnCircumference (body * 0.99f, a) }, 1.2f); }
        const auto top = b.reduced (body * 0.2f); g.setGradientFill (ColourGradient (cap.brighter (0.22f), top.getX(), top.getY(), cap.darker (0.3f), top.getRight(), top.getBottom(), false)); g.fillEllipse (top);
    }
    g.setColour (enabled ? mark : mark.withAlpha (0.5f));
    g.drawLine ({ c.getPointOnCircumference (body * (large ? 0.35f : 0.15f), angle), c.getPointOnCircumference (body * 0.9f, angle) }, std::max (1.4f, d * 0.042f));
}

// ------------------------------------------------------------------------------------------------
Look::Look()
{
    auto scheme = getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, colours::stage); scheme.setUIColour (ColourScheme::widgetBackground, colours::raised);
    scheme.setUIColour (ColourScheme::menuBackground, colours::panel); scheme.setUIColour (ColourScheme::outline, colours::line);
    scheme.setUIColour (ColourScheme::defaultText, colours::ivory); scheme.setUIColour (ColourScheme::defaultFill, colours::lamp);
    scheme.setUIColour (ColourScheme::highlightedText, colours::deck); scheme.setUIColour (ColourScheme::highlightedFill, colours::lamp); scheme.setUIColour (ColourScheme::menuText, colours::ivory);
    setColourScheme (scheme);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::lamp); setColour (PopupMenu::highlightedTextColourId, colours::deck); setColour (PopupMenu::headerTextColourId, colours::dim);
    setColour (TextButton::textColourOffId, colours::ivory); setColour (TextButton::textColourOnId, colours::deck); setColour (TextButton::buttonOnColourId, colours::lamp);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack); setColour (ListBox::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::highlightColourId, colours::lamp.withAlpha (0.35f)); setColour (TextEditor::highlightedTextColourId, colours::ivory); setColour (CaretComponent::caretColourId, colours::lamp);
    setColour (TooltipWindow::backgroundColourId, colours::ivory); setColour (TooltipWindow::textColourId, colours::deck); setColour (TooltipWindow::outlineColourId, colours::deck);
    setColour (ToggleButton::tickColourId, colours::lamp); setColour (ToggleButton::tickDisabledColourId, colours::faint);
    setColour (Label::textColourId, colours::ivory);
}

Typeface::Ptr Look::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName()) { auto g = f; g.setTypefaceName ("Segoe UI"); return Font::getDefaultTypefaceForFont (g); }
    return Font::getDefaultTypefaceForFont (f);
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float t, float, float, Slider& s)
{
    const auto cap = s.findColour (Slider::thumbColourId, true), mark = s.findColour (Slider::rotarySliderOutlineColourId, true), arc = s.findColour (Slider::rotarySliderFillColourId, true);
    const auto r = Rectangle<int> (x, y, w, h).toFloat().reduced (2);
    drawKnob (g, r, t, cap, mark, s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.0f, arc, s.isEnabled());
    if (s.hasKeyboardFocus (true)) { g.setColour (colours::ivory.withAlpha (0.8f)); g.drawEllipse (r.withSizeKeepingCentre (std::min (r.getWidth(), r.getHeight()), std::min (r.getWidth(), r.getHeight())).expanded (1), 1.2f); }
}

void Look::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto base = b.getToggleState() ? colours::lamp : colours::raised;
    g.setColour (down ? base.darker (0.2f) : over ? base.brighter (0.12f) : base); g.fillRoundedRectangle (r, 5);
    if (b.hasKeyboardFocus (true)) { g.setColour (colours::lamp); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1.4f); }
}
void Look::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (text (14.0f, true)); g.setColour ((b.getToggleState() ? colours::deck : colours::ivory).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 0), Justification::centred, 1, 0.8f);
}
void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& c)
{
    const auto r = Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (colours::raised); g.fillRoundedRectangle (r, 5);
    if (c.hasKeyboardFocus (true)) { g.setColour (colours::lamp); g.drawRoundedRectangle (r, 5, 1.2f); }
    Path p; const float x = (float) w - 16, y = (float) h * 0.5f; p.startNewSubPath (x - 4, y - 2); p.lineTo (x, y + 2.5f); p.lineTo (x + 4, y - 2);
    g.setColour (colours::dim); g.strokePath (p, PathStrokeType (1.6f));
}
void Look::drawPopupMenuBackground (Graphics& g, int w, int h) { g.fillAll (colours::panel); g.setColour (colours::line); g.drawRect (0, 0, w, h); }
void Look::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&) { g.setColour (colours::deck); g.fillRoundedRectangle (Rectangle<int> (w, h).toFloat(), 5); }
void Look::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& e)
{ g.setColour (e.hasKeyboardFocus (true) ? colours::lamp : colours::line); g.drawRoundedRectangle (Rectangle<int> (w, h).toFloat().reduced (0.5f), 5, 1); }
void Look::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down)
{
    const auto r = (vertical ? Rectangle<int> (x, start, w, size) : Rectangle<int> (start, y, size, h)).toFloat().reduced (3);
    g.setColour (over || down ? colours::faint : colours::line); g.fillRoundedRectangle (r, 2);
}

void BarButton::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool on = getToggleState();
    if (on || ! quiet || over || down) { const auto c = on ? lit : colours::raised; g.setColour (down ? c.darker (0.2f) : over ? c.brighter (0.12f) : c); g.fillRoundedRectangle (r, 5); }
    if (hasKeyboardFocus (true)) { g.setColour (on ? colours::ivory : colours::lamp); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1.4f); }
    g.setColour ((on ? colours::deck : colours::ivory).withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f)); g.setFont (gsc::text (size, true));
    g.drawFittedText (getButtonText(), getLocalBounds().reduced (6, 0), Justification::centred, 1, 0.8f);
}
} // namespace gsc
