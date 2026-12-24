#include "Theme.h"

namespace gsc
{
using namespace juce;

static bool motion = true;
bool calm() { return ! motion; }
void setMotion (bool on) { motion = on; }
float loudness (float peak) noexcept { return clamp01 ((gainToDb (peak) + 54.0f) / 48.0f); }
float beatLight (float bpm, bool restart)
{
    static double origin = 0; static float last = 0; const double now = Time::getMillisecondCounterHiRes(), beat = 60000.0 / std::max (20.0f, bpm);
    if (restart || std::abs (bpm - last) > 0.01f) { origin = now; last = bpm; }
    if (calm()) return 0.0f; const auto t = (float) (std::fmod (now - origin, beat) / 260.0); return t >= 1 ? 0.0f : (1 - t) * (1 - t);
}

// Caída suave, como la de una lámpara de verdad: mucho en el centro y una cola larga.
static FillType lamp (Point<float> c, float rx, float ry, Colour colour, float alpha)
{
    ColourGradient light (colour.withAlpha (alpha), c, colour.withAlpha (0.0f), c.translated (std::max (1.0f, rx), 0), true);
    for (const auto& [at, k] : { std::pair { 0.22f, 0.70f }, { 0.45f, 0.34f }, { 0.70f, 0.10f } }) light.addColour (at, colour.withAlpha (alpha * k));
    FillType f (light); f.transform = AffineTransform::scale (1.0f, ry / std::max (1.0f, rx), c.x, c.y); return f;
}
void bloom (Graphics& g, Point<float> c, float rx, float ry, Colour colour, float alpha)
{ if (alpha < 0.004f || rx < 1 || ry < 1) return; g.setFillType (lamp (c, rx, ry, colour, std::min (1.0f, alpha))); g.fillEllipse (Rectangle<float> (rx * 2, ry * 2).withCentre (c)); }
void shine (Graphics& g, Rectangle<float> r, float radius, Point<float> from, float rx, float ry, Colour colour, float alpha)
{ if (alpha < 0.004f || rx < 1 || ry < 1) return; g.setFillType (lamp (from, rx, ry, colour, std::min (1.0f, alpha))); g.fillRoundedRectangle (r, radius); }

void cable (Graphics& g, const Path& p, float width)
{ const auto r = p.getBounds(); if (r.getHeight() < 0.1f) g.fillRoundedRectangle (r.expanded (width * 0.5f), width * 0.5f); else g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded)); }
void neon (Graphics& g, const Path& p, Colour colour, float width, float level)
{
    level = clamp01 (level); const auto stroke = [&] (float w, Colour c) { g.setColour (c); cable (g, p, w); };
    if (level > 0.02f) stroke (width * 3.0f, colour.withAlpha (0.16f * level));
    stroke (width, stage::mix (stage::controlBorder, colour.interpolatedWith (Colours::white, 0.25f), 0.15f + 0.85f * level));
}
void ledBar (Graphics& g, Rectangle<float> r, Colour colour, float level)
{
    const float radius = std::min (r.getWidth(), r.getHeight()) * 0.5f; level = clamp01 (level); if (level > 0.4f) stage::glow (g, r, radius, colour, 0.7f * level, 5);
    g.setColour (stage::mix (stage::off, colour, level)); g.fillRoundedRectangle (r, radius);
}
void lights (Graphics& g, Rectangle<float> r, const std::vector<std::pair<Colour, bool>>& list, float size)
{
    if (list.empty()) return; const float step = std::min (size * 1.7f, r.getWidth() / (float) list.size()), d = std::min (size, step * 0.8f); float x = r.getX();
    for (auto& [c, on] : list) { const auto dot = Rectangle<float> (x, r.getCentreY() - d * 0.5f, d, d); x += step; g.setColour (on ? c : stage::controlBorder); if (on) g.fillRoundedRectangle (dot, d * 0.32f); else g.drawRoundedRectangle (dot.reduced (0.5f), d * 0.32f, 1.0f); }
}

void inset (Graphics& g, Rectangle<float> r, float radius, Colour rim) { radius = std::min (radius, r.getHeight() * 0.5f); g.setColour (stage::well); g.fillRoundedRectangle (r, radius); g.setColour (rim); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f); }
void sheet (Graphics& g, Rectangle<float> r)
{
    constexpr float radius = 18; const auto whole = r.withBottom (r.getBottom() + radius * 2); const Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.getSmallestIntegerContainer());
    stage::pane (g, whole, radius, stage::controlBorder);
}
} // namespace gsc
