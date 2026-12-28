#include "Device.h"

namespace gsc
{
using namespace juce;

namespace
{
bool isCab (const BlockType& t) { return t.group == Group::cab; }
bool isHead (const BlockType& t) { return std::strcmp (t.id, "amp") == 0; }
bool isCapture (const BlockType& t) { return t.file == FileKind::nam; }
bool isRack (const BlockType& t) { return std::strncmp (t.id, "eq", 2) == 0 && t.id[2] != 0 && ! isGraphicEq (t); }
// Los cabezales llevan el nombre arriba y el panel de perillas abajo; los combos, al revés, con los altavoces tras la tela.
struct Speakers { int across, down; };
Speakers combo (int voice) { switch (voice) { case 0: case 1: case 6: case 10: return { 2, 1 }; case 4: return { 1, 1 }; case 5: return { 2, 2 }; default: return { 0, 0 }; } }
Speakers cabinet (int model) { switch (model) { case 0: case 10: return { 1, 1 }; case 1: case 4: case 6: case 9: return { 2, 1 }; case 11: return { 2, 4 }; default: return { 2, 2 }; } }
int modelOf (const Block& b) { const int i = b.type.modelParam(); return i < 0 ? 0 : (int) std::lround (b.param[(size_t) i].load()); }
// De noche, la carcasa es casi negra y solo conserva el tono de su color; la luz la ponen el piloto, el nombre y el filo.
Colour night (Colour c, float keep) { const float bright = c.getPerceivedBrightness(); return stage::mix (Colour (0xff050608), c.withMultipliedSaturation (1.15f), bright > 0.36f ? keep * 0.36f / bright : keep); }      // ni los blancos ni los grises claros pasan de penumbra

void cones (Graphics& g, Rectangle<float> area, Speakers n, bool on, Colour light, float strength)
{
    const float cw = area.getWidth() / (float) n.across, ch = area.getHeight() / (float) n.down, d = std::min (cw, ch) * 0.88f;
    for (int y = 0; y < n.down; ++y) for (int x = 0; x < n.across; ++x)
    {
        const auto cone = Rectangle<float> (d, d).withCentre ({ area.getX() + cw * ((float) x + 0.5f), area.getY() + ch * ((float) y + 0.5f) }); const auto c = cone.getCentre();
        ColourGradient paper (Colour (0xff1b1a1a).withAlpha (strength), c, Colours::black.withAlpha (strength), c.translated (d * 0.5f, 0), true); paper.addColour (0.72, Colour (0xff0d0d0e).withAlpha (strength)); g.setGradientFill (paper); g.fillEllipse (cone);
        g.setColour (Colours::black.withAlpha (0.55f * strength)); for (float k : { 0.08f, 0.15f, 0.22f }) g.drawEllipse (cone.reduced (d * k), 0.9f);
        g.setGradientFill (ColourGradient (stage::mix (light, Colours::white, 0.4f).withAlpha ((on ? 0.34f : 0.10f) * strength), 0, cone.getY(), Colours::transparentWhite, 0, c.y, false)); g.drawEllipse (cone.reduced (0.6f), 1.1f);
        const auto cap = cone.reduced (d * 0.34f); g.setGradientFill (ColourGradient (Colours::white.withAlpha ((on ? 0.16f : 0.06f) * strength), cap.getX(), cap.getY(), Colours::black.withAlpha (0.45f * strength), cap.getRight(), cap.getBottom(), false)); g.fillEllipse (cap);
    }
}
}

bool isGraphicEq (const BlockType& t) { return t.group == Group::tone && ! t.params.empty() && std::strcmp (t.params[0].id, "b1") == 0; }
bool hasCurve (const BlockType& t) { return std::strncmp (t.id, "eq", 2) == 0 || t.file == FileKind::reference; }

float DeviceArt::width (const BlockType& t, float h) { return t.role != Role::normal ? 38.0f : isHead (t) ? h * 0.98f : isCab (t) ? h * 0.86f : isCapture (t) || isRack (t) ? h * 0.80f : isGraphicEq (t) && t.params.size() > 9 ? h * 0.72f : h * 0.60f; }

Rectangle<float> DeviceArt::cloth (Rectangle<float> r, const Slot& s)
{
    const auto in = r.reduced (r.getWidth() * 0.06f); return combo (modelOf (*s.block)).across > 0 ? in.withTrimmedTop (in.getHeight() * 0.40f) : in.withTrimmedBottom (in.getHeight() * 0.44f);
}
Rectangle<float> DeviceArt::footswitch (Rectangle<float> r, const BlockType& t)
{
    if (t.role == Role::split) return {};
    if (t.role == Role::join) return r.withTop (r.getCentreY() + r.getWidth() * 0.5f);
    if (isHead (t) || isCapture (t)) return Rectangle<float> (r.getWidth() * 0.2f, r.getWidth() * 0.2f).withCentre ({ r.getRight() - r.getWidth() * 0.13f, r.getY() + r.getHeight() * (isHead (t) ? 0.13f : 0.15f) });
    if (isCab (t)) return Rectangle<float> (r.getWidth() * 0.22f, r.getWidth() * 0.22f).withCentre ({ r.getRight() - r.getWidth() * 0.13f, r.getY() + r.getWidth() * 0.13f });
    const float d = r.getHeight() * 0.30f; return Rectangle<float> (d, d).withCentre ({ r.getCentreX(), r.getBottom() - r.getHeight() * 0.17f });
}

void DeviceArt::lampLight (Graphics& g, Point<float> c, float rad, bool on, Colour colour)
{
    if (on) bloom (g, c, rad * 5.0f, rad * 5.0f, colour, 0.80f);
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
    const auto light = glow (b); const auto body = night (enamel (b), on ? 0.40f : 0.13f);      // apagado queda en penumbra
    const auto ink = on ? stage::mix (light, Colours::white, 0.55f) : colours::silk.withAlpha (0.36f);
    const float w = r.getWidth(), h = r.getHeight(), corner = w * 0.055f;
    const auto value = [&] (int i) { return b.param[(size_t) i].load(); };

    if (t.role == Role::normal) { if (on) halo (g, r, corner, light.withAlpha (0.62f), 11); g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.translated (0, h * 0.02f).expanded (1.5f, 1), corner + 1); }
    if (selected && t.role == Role::normal) { stage::glow (g, r.expanded (4), corner + 4, colours::accent, 0.9f, 10); g.setColour (colours::accent); g.drawRoundedRectangle (r.expanded (3.4f), corner + 3, 2.2f); }
    // La luz cae desde arriba y se queda en el canto: es lo que da volumen a la carcasa.
    const auto gloss = [&] { g.setGradientFill (ColourGradient ((on ? stage::mix (light, Colours::white, 0.45f) : Colours::white).withAlpha (on ? 0.62f : 0.13f), 0, r.getY(), (on ? light : Colours::white).withAlpha (on ? 0.16f : 0.05f), 0, r.getY() + h * 0.7f, false)); g.drawRoundedRectangle (r.reduced (0.8f), corner, 1.3f); shine (g, r, corner, { r.getX() + w * 0.28f, r.getY() }, w * 0.95f, h * 0.55f, Colours::white, on ? 0.10f : 0.03f); };

    if (t.role != Role::normal)
    {
        // Nodo redondo: dibuja cómo se abre o se cierra la señal.
        const auto ring = Rectangle<float> (w, w).withCentre (r.getCentre()).reduced (1.5f); const auto c = ring.getCentre(); const float a = w * 0.24f, d = t.role == Role::split ? 1.0f : -1.0f; const auto tint = on ? colours::accent : colours::faint;
        if (selected) stage::glow (g, ring, w * 0.5f, colours::accent, 0.9f, 10); stage::body (g, ring, ring.getWidth() * 0.5f, stage::control, false, tint, 1.0f); if (selected) { g.setColour (colours::accent); g.drawEllipse (ring, 2.2f); }
        Path p; p.startNewSubPath (c.x - a * d, c.y); p.lineTo (c.x - a * 0.2f * d, c.y); p.lineTo (c.x + a * d, c.y - a); p.startNewSubPath (c.x - a * 0.2f * d, c.y); p.lineTo (c.x + a * d, c.y + a);
        g.setColour (on ? colours::ivory : colours::faint); g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        if (t.role == Role::join) lampLight (g, { r.getCentreX(), r.getBottom() - w * 0.16f }, std::max (2.4f, w * 0.075f), on, colours::accent);
        return;
    }

    if (isHead (t) || isCab (t))
    {
        // Mueble forrado, con un vivo de su color y tela.
        const auto skin = night (enamel (b), on ? 0.17f : 0.07f), weave = night (enamel (b), on ? 0.30f : 0.10f);
        g.setGradientFill (ColourGradient (skin.brighter (0.12f), r.getX(), r.getY(), skin.darker (0.35f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, corner);
        g.setColour (stage::mix (light, colours::silk, 0.4f).withAlpha (on ? 0.34f : 0.13f)); g.drawRoundedRectangle (r.reduced (w * 0.035f), corner * 0.6f, 1.1f);
        const auto in = r.reduced (w * 0.06f); const int model = modelOf (b);
        if (isHead (t))
        {
            const auto speakers = combo (model); const bool isCombo = speakers.across > 0; const auto front = cloth (r, slot); auto plate = isCombo ? in.withHeight (in.getHeight() * 0.36f) : in.withTop (in.getBottom() - in.getHeight() * 0.40f);
            grille (g, front, weave);
            if (isCombo) cones (g, front.reduced (front.getWidth() * 0.03f, front.getHeight() * 0.05f), speakers, on, light, 0.55f);
            if (on) { shine (g, front, 3, { front.getCentreX(), front.getBottom() }, front.getWidth() * 0.62f, front.getHeight() * 0.95f, stage::mix (light, Colour (0xffff8a34), 0.35f), 0.30f); shine (g, front, 3, { front.getCentreX(), front.getY() }, front.getWidth() * 0.6f, front.getHeight() * 0.4f, Colours::black, 0.45f); }      // las válvulas se ven tras la tela
            const auto metal = night (enamel (b), on ? 0.62f : 0.18f); g.setGradientFill (ColourGradient (metal.brighter (0.12f), plate.getX(), plate.getY(), metal.darker (0.35f), plate.getX(), plate.getBottom(), false)); g.fillRoundedRectangle (plate, 3); g.setColour (Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (plate, 3, 1);
            const float kd = std::min (plate.getHeight() * 0.46f, plate.getWidth() / 6.9f); const auto row = isCombo ? plate.withTrimmedRight (plate.getWidth() * 0.17f).withTrimmedLeft (plate.getWidth() * 0.025f) : plate.reduced (plate.getWidth() * 0.02f, 0);
            for (int i = 0; i < 5; ++i) drawKnob (g, Rectangle<float> (kd, kd).withCentre ({ row.getX() + row.getWidth() * ((float) i + 0.5f) / 5, plate.getCentreY() }), proportion (t.params[(size_t) i + 1], value (i + 1)), Colour (0xff141416), on ? colours::silk : colours::silk.withAlpha (0.4f));
            g.setColour (Colours::black.withAlpha (0.55f)); g.setFont (label (h * 0.125f, true)); const auto words = front.reduced (4, 0).withTrimmedRight (isCombo ? 0.0f : front.getWidth() * 0.10f).withX (front.getX() + 4); fitText (g, faceName (b), words.translated (0, 1.5f), Justification::centred); g.setColour (ink); fitText (g, faceName (b), words, Justification::centred);
        }
        else
        {
            grille (g, in, weave);
            cones (g, in.withTrimmedBottom (in.getHeight() * 0.2f).reduced (2), b.file.loaded ? Speakers { 2, 2 } : cabinet (model), on, light, 1.0f);
            g.setColour (ink); g.setFont (label (h * 0.092f, true));
            fitText (g, faceName (b), in.withTop (in.getBottom() - in.getHeight() * 0.2f).reduced (2, 0), Justification::centred);
        }
        gloss(); const auto f = footswitch (r, t); lampLight (g, f.getCentre(), std::max (2.6f, w * 0.030f), on, stage::mix (light, colours::lamp, 0.4f));
        return;
    }

    g.setGradientFill (ColourGradient (body.brighter (0.10f), r.getX(), r.getY(), body.darker (0.65f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, corner);
    gloss();

    if (isCapture (t))
    {
        // La captura se muestra como un equipo sellado con una traza propia de su nombre.
        const auto window = r.reduced (w * 0.08f).withTrimmedTop (h * 0.20f).withTrimmedBottom (h * 0.26f);
        g.setColour (Colour (0xff071414)); g.fillRoundedRectangle (window, 3); if (on && b.file.loaded) shine (g, window, 3, window.getCentre(), window.getWidth() * 0.6f, window.getHeight() * 0.9f, light, 0.28f);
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
    const auto cap = Colour (0xff131417); const auto mark = on ? colours::silk : colours::silk.withAlpha (0.4f);
    const auto top = r.reduced (w * 0.09f, 0).withTrimmedTop (h * 0.04f).withHeight (h * 0.39f);
    if (isGraphicEq (t))
    {
        // Un deslizador por banda; el último, el nivel, algo apartado.
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (top, 3); const int n = (int) t.params.size() - 1; const float each = top.getWidth() / ((float) n + 1.5f), rail = top.getHeight() * 0.80f;      // el último control es el nivel
        g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (top.getX() + 3, top.getCentreY(), top.getWidth() - 6, 1.0f);
        for (int i = 0; i <= n; ++i)
        {
            const float x = top.getX() + each * ((float) i + (i == n ? 1.0f : 0.5f)), y = top.getCentreY() + rail * (0.5f - proportion (t.params[(size_t) i], value (i))); g.setColour (Colours::white.withAlpha (on ? 0.16f : 0.07f)); g.fillRect (x - 0.6f, top.getCentreY() - rail * 0.5f, 1.2f, rail);
            const auto tab = Rectangle<float> (std::max (3.0f, each * 0.62f), std::max (3.0f, h * 0.030f)).withCentre ({ x, y }); if (on) { g.setColour (light.withAlpha (0.25f)); g.fillRoundedRectangle (tab.expanded (1.6f), 2); } g.setColour (on ? stage::mix (light, Colours::white, i == n ? 0.75f : 0.25f) : colours::silk.withAlpha (0.35f)); g.fillRoundedRectangle (tab, 1.2f);
        }
    }
    else if (hasCurve (t))
    {
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (top, 3);
        std::vector<float> hz, gain; for (int i = 0; i < 40; ++i) hz.push_back (30.0f * std::pow (600.0f, (float) i / 39)); b.response (hz, gain);
        Path p; for (size_t i = 0; i < hz.size(); ++i) { const Point<float> q (top.getX() + top.getWidth() * (float) i / 39, top.getCentreY() - std::clamp (gainToDb (gain[i]) / 15.0f, -1.0f, 1.0f) * top.getHeight() * 0.44f); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); }
        if (on) { shine (g, top, 3, top.getCentre(), top.getWidth() * 0.7f, top.getHeight() * 0.8f, light, 0.25f); neon (g, p, light, 1.7f, 1); } else { g.setColour (colours::silk.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (1.6f)); }
    }
    else
    {
        const int cols = (int) knobs.size() <= 1 ? 1 : 2, rows = ((int) knobs.size() + cols - 1) / cols; const float kd = std::min (top.getWidth() / (float) cols * 0.82f, top.getHeight() / (float) rows * 0.86f);
        for (int i = 0; i < (int) knobs.size(); ++i)
        {
            const bool alone = i == (int) knobs.size() - 1 && (int) knobs.size() % cols == 1 && cols == 2;
            const float cx = alone ? top.getCentreX() : top.getX() + top.getWidth() * ((float) (i % cols) + 0.5f) / (float) cols, cy = top.getY() + top.getHeight() * ((float) (i / cols) + 0.5f) / (float) rows;
            const auto& p = t.params[(size_t) knobs[(size_t) i]]; drawKnob (g, Rectangle<float> (kd, kd).withCentre ({ cx, cy }), proportion (p, value (knobs[(size_t) i])), cap, mark);
        }
    }
    // El nombre del aparato y, si es uno entre varios, debajo qué clase de pedal es.
    const bool kind = t.models.size() > 1 && h > 122; g.setColour (ink); g.setFont (label (h * 0.108f, true)); fitText (g, faceName (b), r.withTop (r.getY() + h * (kind ? 0.447f : 0.50f)).withHeight (h * 0.125f).reduced (4, 0), Justification::centred);
    if (kind) { g.setColour (on ? light.withAlpha (0.80f) : colours::silk.withAlpha (0.28f)); g.setFont (label (h * 0.052f, true).withExtraKerningFactor (0.14f)); fitText (g, upper (u8 (t.shortName)), r.withTop (r.getY() + h * 0.583f).withHeight (h * 0.06f).reduced (4, 0), Justification::centred); }
    const auto f = footswitch (r, t); const float sw = f.getWidth() * 0.62f; const auto metal = Rectangle<float> (sw, sw).withCentre (f.getCentre());
    const auto ring = metal.expanded (sw * 0.15f); const float edge = std::max (1.3f, sw * 0.075f); if (b.engaged()) { const auto lit = light.interpolatedWith (Colours::white, 0.25f); bloom (g, ring.getCentre(), sw * 1.15f, sw * 1.15f, lit, 0.50f); g.setColour (Colours::black.withAlpha (0.55f)); g.fillEllipse (ring); g.setColour (lit); g.drawEllipse (ring.reduced (edge * 0.5f), edge); } else { g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (ring); }
    const float dull = on ? 0.0f : 0.9f; g.setGradientFill (ColourGradient (Colour (0xffb9bec5).darker (dull), metal.getX(), metal.getY(), Colour (0xff3b4046).darker (dull), metal.getRight(), metal.getBottom(), false)); g.fillEllipse (metal);
    { const auto cap = metal.reduced (sw * 0.17f); g.setGradientFill (ColourGradient (Colour (0xff555b63).darker (dull), cap.getX(), cap.getY(), Colour (0xff9fa5ad).darker (dull), cap.getRight(), cap.getBottom(), false)); g.fillEllipse (cap); g.setColour (Colours::black.withAlpha (0.22f)); g.drawEllipse (cap, 1); }
    const int hold = t.stompParam(); if (hold >= 0) lampLight (g, { r.getCentreX() + w * 0.16f, r.getY() + h * 0.680f }, std::max (2.3f, w * 0.042f), on && value (hold) == t.held, Colour (0xffe9f6ff));
    lampLight (g, { r.getCentreX() - (hold >= 0 ? w * 0.16f : 0.0f), r.getY() + h * 0.680f }, std::max (2.3f, w * 0.042f), on, light);
}
} // namespace gsc
