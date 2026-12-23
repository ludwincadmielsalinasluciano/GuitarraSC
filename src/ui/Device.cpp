#include "Device.h"

namespace gsc
{
using namespace juce;

namespace
{
float normal (const ParamInfo& p, float v)
{
    float t = (v - p.min) / (p.max - p.min);
    if (p.centre > 0) { const float mid = (p.centre - p.min) / (p.max - p.min); t = std::pow (std::max (t, 0.0f), std::log (0.5f) / std::log (mid)); }
    return clamp01 (t);
}
bool isCab (const BlockType& t) { return t.group == Group::cab; }
bool isHead (const BlockType& t) { return std::strcmp (t.id, "amp") == 0; }
bool isCapture (const BlockType& t) { return t.file == FileKind::nam; }
Colour printOn (Colour body) { return body.getPerceivedBrightness() > 0.55f ? Colour (0xff1c1a17) : colours::ivory; }
}

float DeviceArt::width (const BlockType& t, float h) { return t.role != Role::normal ? std::max (30.0f, h * 0.22f) : isHead (t) ? h * 0.98f : isCab (t) ? h * 0.86f : isCapture (t) ? h * 0.80f : h * 0.60f; }

Rectangle<float> DeviceArt::footswitch (Rectangle<float> r, const BlockType& t)
{
    if (t.role == Role::split) return {};
    if (t.role == Role::join) return r.withTop (r.getBottom() - r.getWidth() * 0.9f);
    if (isHead (t) || isCapture (t)) return Rectangle<float> (r.getWidth() * 0.2f, r.getWidth() * 0.2f).withCentre ({ r.getRight() - r.getWidth() * 0.13f, r.getY() + r.getHeight() * (isHead (t) ? 0.36f : 0.15f) });
    if (isCab (t)) return Rectangle<float> (r.getWidth() * 0.22f, r.getWidth() * 0.22f).withCentre ({ r.getRight() - r.getWidth() * 0.13f, r.getY() + r.getWidth() * 0.13f });
    return Rectangle<float> (r.getWidth() * 0.5f, r.getWidth() * 0.5f).withCentre ({ r.getCentreX(), r.getBottom() - r.getHeight() * 0.17f });
}

void DeviceArt::lampLight (Graphics& g, Point<float> c, float rad, bool on, Colour colour)
{
    if (on) { g.setGradientFill (ColourGradient (colour.withAlpha (0.55f), c.x, c.y, colour.withAlpha (0.0f), c.x + rad * 3.2f, c.y, true)); g.fillEllipse (Rectangle<float> (rad * 6.4f, rad * 6.4f).withCentre (c)); }
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillEllipse (Rectangle<float> (rad * 2.6f, rad * 2.6f).withCentre (c));
    g.setColour (on ? colour.brighter (0.35f) : colour.withMultipliedSaturation (0.5f).darker (1.4f)); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (c));
    if (on) { g.setColour (Colours::white.withAlpha (0.8f)); g.fillEllipse (Rectangle<float> (rad * 0.7f, rad * 0.7f).withCentre (c.translated (-rad * 0.3f, -rad * 0.35f))); }
}

void DeviceArt::grille (Graphics& g, Rectangle<float> r, Colour cloth)
{
    g.setColour (cloth); g.fillRoundedRectangle (r, 3);
    const Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.toNearestInt());
    g.setColour (Colours::black.withAlpha (0.20f));
    const float step = std::max (3.0f, r.getWidth() / 34);
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += step) { g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 0.8f); g.drawLine (x, r.getY(), x + r.getHeight(), r.getBottom(), 0.8f); }
}

void DeviceArt::draw (Graphics& g, Rectangle<float> r, const Slot& slot, bool selected)
{
    const auto& t = *slot.type; const auto& b = *slot.block; const bool on = b.on.load();
    auto body = enamel (t); if (! on) body = body.withMultipliedSaturation (0.45f).darker (0.45f);
    const auto ink = printOn (enamel (t)).withAlpha (on ? 1.0f : 0.6f);
    const float w = r.getWidth(), h = r.getHeight(), corner = w * 0.055f;
    const auto value = [&] (int i) { return b.param[(size_t) i].load(); };

    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.translated (0, h * 0.025f).expanded (1.5f, 1), corner + 1);
    if (selected) { g.setColour (colours::lamp); g.fillRoundedRectangle (r.expanded (3), corner + 3); g.setColour (colours::deck); g.fillRoundedRectangle (r.expanded (1), corner + 1); }

    if (t.role != Role::normal)
    {
        // Cajita de conexiones: dibuja cómo se abre o se cierra la señal.
        g.setGradientFill (ColourGradient (body.brighter (0.18f), r.getX(), r.getY(), body.darker (0.25f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, 5);
        g.setColour (Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (r.reduced (0.5f), 5, 1);
        const auto c = r.withTrimmedBottom (t.role == Role::join ? w * 0.8f : 0.0f).getCentre(); const float a = w * 0.30f, d = (t.role == Role::split ? 1.0f : -1.0f); Path p;
        p.startNewSubPath (c.x - a * d, c.y); p.lineTo (c.x - a * 0.2f * d, c.y); p.lineTo (c.x + a * d, c.y - a * 1.2f); p.startNewSubPath (c.x - a * 0.2f * d, c.y); p.lineTo (c.x + a * d, c.y + a * 1.2f);
        g.setColour (ink); g.strokePath (p, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
        if (t.role == Role::join) lampLight (g, { r.getCentreX(), r.getBottom() - w * 0.42f }, std::max (2.6f, w * 0.09f), on, colours::lamp);
        return;
    }

    if (isHead (t) || isCab (t))
    {
        // Mueble forrado, con vivo de marfil y tela.
        g.setGradientFill (ColourGradient (body.brighter (0.18f), r.getX(), r.getY(), body.darker (0.25f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, corner);
        g.setColour (colours::ivory.withAlpha (on ? 0.55f : 0.22f)); g.drawRoundedRectangle (r.reduced (w * 0.035f), corner * 0.6f, 1.2f);
        const auto in = r.reduced (w * 0.06f);
        if (isHead (t))
        {
            static constexpr uint32 plates[] { 0xffb9bfc4, 0xff8e4a35, 0xffc9a24b, 0xff3b3f45 };
            const int voice = std::clamp ((int) value (0), 0, 3);
            auto plate = in.withHeight (in.getHeight() * 0.36f); auto metal = Colour (plates[voice]); if (! on) metal = metal.darker (0.8f).withMultipliedSaturation (0.4f);
            g.setGradientFill (ColourGradient (metal.brighter (0.2f), plate.getX(), plate.getY(), metal.darker (0.15f), plate.getX(), plate.getBottom(), false)); g.fillRoundedRectangle (plate, 2);
            const float kd = std::min (plate.getHeight() * 0.42f, plate.getWidth() / 7.6f); auto row = plate.reduced (kd * 0.25f, 0).withTrimmedRight (plate.getWidth() * 0.18f);
            for (int i = 0; i < 5; ++i) drawKnob (g, Rectangle<float> (kd, kd).withCentre ({ row.getX() + row.getWidth() * ((float) i + 0.5f) / 5, plate.getCentreY() }), normal (t.params[(size_t) i + 1], value (i + 1)), Colour (0xff1b1b1d), colours::ivory, 0.0f, colours::lamp);
            const auto cloth = in.withTrimmedTop (in.getHeight() * 0.42f); grille (g, cloth, (voice == 1 ? Colour (0xff5b3a2c) : voice == 0 ? Colour (0xff767a7d) : Colour (0xff3a332b)).darker (on ? 0.0f : 0.8f));
            g.setColour (colours::ivory.withAlpha (on ? 1.0f : 0.5f)); g.setFont (label (h * 0.115f, true)); fitText (g, formatValue (t.params[0], value (0)), cloth.reduced (4), Justification::centred);
        }
        else
        {
            grille (g, in, Colour (0xff4a4238).darker (on ? 0.0f : 0.7f));
            const int model = b.file.loaded ? 2 : std::clamp ((int) value (0), 0, 3), rows = model >= 2 ? 2 : model == 1 ? 1 : 1, cols = model == 0 ? 1 : 2;
            auto area = in.withTrimmedBottom (in.getHeight() * 0.2f).reduced (2); const float cw = area.getWidth() / (float) cols, ch = area.getHeight() / (float) rows, d = std::min (cw, ch) * 0.86f;
            for (int y = 0; y < rows; ++y) for (int x = 0; x < cols; ++x)
            {
                const auto cone = Rectangle<float> (d, d).withCentre ({ area.getX() + cw * ((float) x + 0.5f), area.getY() + ch * ((float) y + 0.5f) });
                g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (cone); g.setColour (Colours::black.withAlpha (0.35f)); g.drawEllipse (cone.reduced (d * 0.12f), 1); g.setColour (colours::ivory.withAlpha (0.10f)); g.fillEllipse (cone.reduced (d * 0.34f));
            }
            g.setColour (colours::ivory.withAlpha (on ? 1.0f : 0.5f)); g.setFont (label (h * 0.092f, true));
            fitText (g, b.file.loaded ? u8 (b.file.title) : formatValue (t.params[0], value (0)), in.withTop (in.getBottom() - in.getHeight() * 0.2f).reduced (2, 0), Justification::centred);
        }
        const auto f = footswitch (r, t); lampLight (g, f.getCentre(), std::max (2.6f, w * 0.034f), on, colours::lamp);
        return;
    }

    g.setGradientFill (ColourGradient (body.brighter (0.22f), r.getX(), r.getY(), body.darker (0.22f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, corner);
    g.setColour (Colours::white.withAlpha (on ? 0.22f : 0.08f)); g.drawLine (r.getX() + corner, r.getY() + 1, r.getRight() - corner, r.getY() + 1, 1.2f);

    if (isCapture (t))
    {
        // La captura se muestra como un equipo sellado con una traza propia de su nombre.
        const auto window = r.reduced (w * 0.08f).withTrimmedTop (h * 0.20f).withTrimmedBottom (h * 0.26f);
        g.setColour (Colour (0xff0b1a1a)); g.fillRoundedRectangle (window, 3);
        auto seed = (uint32) String (b.file.title).hashCode(); const int bars = 17; const float bw = window.getWidth() / (float) bars;
        for (int i = 0; i < bars; ++i)
        {
            seed = seed * 1664525u + 1013904223u; const float env = std::sin (MathConstants<float>::pi * ((float) i + 0.5f) / (float) bars), a = b.file.loaded ? env * (0.35f + 0.65f * (float) (seed >> 24) / 255.0f) : 0.06f;
            g.setColour (Colour (0xff5fd6c0).withAlpha (on ? 0.95f : 0.35f)); g.fillRoundedRectangle (Rectangle<float> (bw * 0.5f, std::max (2.0f, window.getHeight() * 0.8f * a)).withCentre ({ window.getX() + bw * ((float) i + 0.5f), window.getCentreY() }), 1);
        }
        g.setColour (ink); g.setFont (label (h * 0.12f, true)); g.drawText ("NAM", r.reduced (w * 0.09f, h * 0.05f).withHeight (h * 0.15f), Justification::centredLeft);
        g.setFont (label (h * 0.082f)); fitText (g, slot.problem.isNotEmpty() ? u8 ("Falta el archivo") : b.file.loaded ? u8 (b.file.title) : u8 ("Elige una captura"), r.reduced (w * 0.07f, 0).withTop (r.getBottom() - h * 0.24f).withTrimmedBottom (h * 0.03f), Justification::centred, 2);
        lampLight (g, footswitch (r, t).getCentre(), std::max (2.6f, w * 0.036f), on && b.file.loaded, slot.problem.isNotEmpty() ? colours::danger : Colour (0xff5fd6c0));
        return;
    }

    // Pedal: perillas arriba, nombre al centro, pulsador metálico abajo.
    std::vector<int> knobs; for (size_t i = 0; i < t.params.size() && knobs.size() < 4; ++i) if (! t.params[i].stepped()) knobs.push_back ((int) i);
    const bool dark = enamel (t).getPerceivedBrightness() > 0.5f; const auto cap = Colour (dark ? 0xff25231f : 0xff17181b);
    const auto top = r.reduced (w * 0.09f, 0).withTrimmedTop (h * 0.05f).withHeight (h * 0.40f);
    if (std::strcmp (t.id, "eq") == 0 || std::strcmp (t.id, "igualar") == 0)
    {
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (top, 3);
        std::vector<float> hz, gain; for (int i = 0; i < 40; ++i) hz.push_back (30.0f * std::pow (600.0f, (float) i / 39)); b.response (hz, gain);
        Path p; for (size_t i = 0; i < hz.size(); ++i) { const Point<float> q (top.getX() + top.getWidth() * (float) i / 39, top.getCentreY() - std::clamp (gainToDb (gain[i]) / 15.0f, -1.0f, 1.0f) * top.getHeight() * 0.44f); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
        g.setColour (colours::ivory.withAlpha (on ? 1.0f : 0.4f)); g.strokePath (p, PathStrokeType (1.6f));
    }
    else
    {
        const int cols = (int) knobs.size() <= 1 ? 1 : 2, rows = ((int) knobs.size() + cols - 1) / cols; const float kd = std::min (top.getWidth() / (float) cols * 0.82f, top.getHeight() / (float) rows * 0.86f);
        for (int i = 0; i < (int) knobs.size(); ++i)
        {
            const bool alone = i == (int) knobs.size() - 1 && (int) knobs.size() % cols == 1 && cols == 2;
            const float cx = alone ? top.getCentreX() : top.getX() + top.getWidth() * ((float) (i % cols) + 0.5f) / (float) cols, cy = top.getY() + top.getHeight() * ((float) (i / cols) + 0.5f) / (float) rows;
            const auto& p = t.params[(size_t) knobs[(size_t) i]]; drawKnob (g, Rectangle<float> (kd, kd).withCentre ({ cx, cy }), normal (p, value (knobs[(size_t) i])), cap, colours::ivory, 0.0f, colours::lamp);
        }
    }
    g.setColour (ink); g.setFont (label (h * 0.112f, true)); fitText (g, u8 (t.shortName), r.withTop (r.getY() + h * 0.50f).withHeight (h * 0.13f).reduced (3, 0), Justification::centred);
    const auto f = footswitch (r, t); const float sw = f.getWidth() * 0.62f; const auto metal = Rectangle<float> (sw, sw).withCentre (f.getCentre());
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (metal.expanded (sw * 0.16f));
    g.setGradientFill (ColourGradient (Colour (0xffe2e4e6), metal.getX(), metal.getY(), Colour (0xff7c8187), metal.getRight(), metal.getBottom(), false)); g.fillEllipse (metal);
    g.setColour (Colours::black.withAlpha (0.25f)); g.drawEllipse (metal.reduced (sw * 0.17f), 1);
    const int hold = t.stompParam(); if (hold >= 0) lampLight (g, { r.getCentreX() + w * 0.16f, r.getY() + h * 0.675f }, std::max (2.3f, w * 0.042f), on && value (hold) == t.held, Colour (0xffe9f6ff));
    lampLight (g, { r.getCentreX() - (hold >= 0 ? w * 0.16f : 0.0f), r.getY() + h * 0.675f }, std::max (2.3f, w * 0.042f), on);
}
} // namespace gsc
