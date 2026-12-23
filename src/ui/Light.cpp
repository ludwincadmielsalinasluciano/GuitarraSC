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

// El haz de un foco sobre algo que empieza en `top`: nace de la nada arriba, llega entero al aparato y se apaga hacia el suelo.
Image spotlight (int w, int h, float top, float neck, float alpha)
{
    Image out (Image::ARGB, std::max (1, w), std::max (1, h), true, SoftwareImageType()); Image::BitmapData d (out, Image::BitmapData::writeOnly); Random rng (7);
    for (int y = 0; y < out.getHeight(); ++y)
    {
        const float at = (float) y, t = at / (float) h, up = clamp01 (at / std::max (1.0f, top)), rise = up * up * (3 - 2 * up), fall = clamp01 ((1 - t) / std::max (0.05f, 1 - top / (float) h)), half = 0.5f * (float) w * (neck + (1 - neck) * t);
        for (int x = 0; x < out.getWidth(); ++x)
        {
            const float u = std::abs ((float) x + 0.5f - 0.5f * (float) w) / half, side = u >= 1 ? 0.0f : (1 - u * u) * (1 - u * u);
            const auto a = (uint8) std::clamp (255 * alpha * rise * fall * side + rng.nextFloat(), 0.0f, 255.0f); reinterpret_cast<PixelARGB*> (d.getPixelPointer (x, y))->setARGB (a, a, a, a);
        }
    }
    return NativeImageType().convert (out);
}
void neon (Graphics& g, const Path& p, Colour colour, float width, float level)
{
    level = clamp01 (level); const auto stroke = [&] (float w, Colour c) { g.setColour (c); g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded)); };
    if (level > 0.02f) { stroke (width * 4.2f, colour.withAlpha (0.07f * level)); stroke (width * 2.6f, colour.withAlpha (0.15f * level)); }
    stroke (width, colour.interpolatedWith (Colours::white, 0.30f * level).withAlpha (0.30f + 0.70f * level));
}
void ledBar (Graphics& g, Rectangle<float> r, Colour colour, float level)
{
    const float radius = std::min (r.getWidth(), r.getHeight()) * 0.5f; level = clamp01 (level); g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, radius); if (level <= 0.01f) return;
    if (level > 0.4f) halo (g, r, radius, colour.withMultipliedAlpha (level), 7); g.setColour (colour.interpolatedWith (Colours::white, 0.35f * level).withAlpha (0.25f + 0.75f * level)); g.fillRoundedRectangle (r, radius);
}
void lights (Graphics& g, Rectangle<float> r, const std::vector<std::pair<Colour, bool>>& list, float size)
{
    if (list.empty()) return; const float step = std::min (size * 1.7f, r.getWidth() / (float) list.size()), d = std::min (size, step * 0.8f); float x = r.getX();
    for (auto& [c, on] : list)
    {
        const auto dot = Rectangle<float> (x, r.getCentreY() - d * 0.5f, d, d); x += step;
        if (on) { g.setColour (c.withAlpha (0.20f)); g.fillRoundedRectangle (dot.expanded (d * 0.28f), d * 0.52f); g.setColour (c); g.fillRoundedRectangle (dot, d * 0.32f); } else { g.setColour (Colours::white.withAlpha (0.13f)); g.fillRoundedRectangle (dot, d * 0.32f); }
    }
}

void glass (Graphics& g, Rectangle<float> r, float radius, Colour tint, float amount)
{
    ColourGradient body (tint.withAlpha (std::min (0.6f, 0.105f * amount)), 0, r.getY(), tint.withAlpha (std::min (0.5f, 0.045f * amount)), 0, r.getBottom(), false); g.setGradientFill (body); g.fillRoundedRectangle (r, radius);
    const auto edge = tint.interpolatedWith (Colours::white, 0.45f); const float k = std::min (1.6f, 0.4f + 0.6f * amount);
    ColourGradient rim (edge.withAlpha (0.27f * k), 0, r.getY(), edge.withAlpha (0.07f * k), 0, r.getBottom(), false); rim.addColour (0.35, edge.withAlpha (0.12f * k)); g.setGradientFill (rim); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}
void inset (Graphics& g, Rectangle<float> r, float radius, Colour rim, float rimAlpha)
{ g.setColour (Colours::black.withAlpha (0.30f)); g.fillRoundedRectangle (r, radius); g.setColour (rim.withAlpha (rimAlpha)); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f); }
void sheet (Graphics& g, Rectangle<float> r, Colour tint)
{
    constexpr float radius = 18; const auto body = r.withBottom (r.getBottom() + radius * 2); g.setColour (colours::deck.withAlpha (0.46f)); g.fillRoundedRectangle (body, radius);
    shine (g, body, radius, { r.getCentreX(), r.getY() - 6 }, r.getWidth() * 0.46f, std::min (130.0f, r.getHeight() * 0.7f), tint, 0.17f);
    ColourGradient rim (tint.withAlpha (0.10f), r.getX(), 0, tint.withAlpha (0.10f), r.getRight(), 0, false); rim.addColour (0.5, tint.interpolatedWith (Colours::white, 0.35f).withAlpha (0.75f)); g.setGradientFill (rim);
    const Graphics::ScopedSaveState save (g); g.reduceClipRegion (r.withHeight (radius + 2).getSmallestIntegerContainer()); g.drawRoundedRectangle (body.reduced (0.5f), radius, 1.2f);
}

// La sala se calcula con decimales y se redondea con un grano finísimo. Pintada con degradados normales, tan oscura, se vería a franjas.
static Image room (int w, int h, Colour key, Colour fill, float level)
{
    using Tone = std::array<float, 3>; const auto tone = [] (Colour c) { return Tone { c.getFloatRed() * 255, c.getFloatGreen() * 255, c.getFloatBlue() * 255 }; };
    const auto top = tone (colours::stage.interpolatedWith (key, 0.06f)), low = tone (colours::deck), k = tone (key), f = tone (fill), both = tone (key.interpolatedWith (fill, 0.6f)), kBeam = tone (key.interpolatedWith (Colours::white, 0.25f)), fBeam = tone (fill.interpolatedWith (Colours::white, 0.25f));
    constexpr int cell = 8; const int across = w / cell + 2, down = h / cell + 2; std::vector<Tone> grid ((size_t) (across * down));
    for (int gy = 0; gy < down; ++gy) for (int gx = 0; gx < across; ++gx)
    {
        const float x = (float) (gx * cell) / (float) w, y = (float) (gy * cell) / (float) h; auto& c = grid[(size_t) (gy * across + gx)]; for (size_t i = 0; i < 3; ++i) c[i] = top[i] + (low[i] - top[i]) * std::min (1.0f, y);
        const auto add = [&] (const Tone& light, float a) { for (size_t i = 0; i < 3; ++i) c[i] += (light[i] - c[i]) * a * level; };
        const auto lamp_ = [&] (float cx, float cy, float rx, float ry) { const float dx = (x - cx) / rx, dy = (y - cy) / ry; return std::exp (-3.0f * (dx * dx + dy * dy)); };
        add (k, 0.32f * lamp_ (0.24f, -0.06f, 0.62f, 0.86f)); add (f, 0.22f * lamp_ (0.90f, 0.06f, 0.52f, 0.78f)); add (both, 0.18f * lamp_ (0.52f, 1.06f, 0.72f, 0.46f));
        const float t = (y + 0.05f) / 0.90f; if (t < 1) for (const auto& [from, to, light] : { std::tuple { 0.15f, 0.37f, &kBeam }, std::tuple { 0.85f, 0.63f, &fBeam } }) { const float u = (x - from - (to - from) * t) / (0.016f + 0.105f * t); add (*light, 0.20f * std::exp (-2.0f * u * u) * std::pow (1 - t, 1.4f)); }
    }
    std::array<float, 4096> grain; Random rng (11); for (auto& n : grain) n = 0.5f + 0.9f * (rng.nextFloat() - rng.nextFloat());
    Image out (Image::RGB, w, h, false, SoftwareImageType()); Image::BitmapData d (out, Image::BitmapData::writeOnly); std::vector<Tone> row ((size_t) across);
    for (int y = 0; y < h; ++y)
    {
        const int gy = y / cell; const float v = (float) (y % cell) / cell; for (int i = 0; i < across; ++i) for (size_t j = 0; j < 3; ++j) { const float a = grid[(size_t) (gy * across + i)][j]; row[(size_t) i][j] = a + (grid[(size_t) ((gy + 1) * across + i)][j] - a) * v; }
        auto* p = d.getLinePointer (y); const auto* noise = grain.data() + (y * 37 % 64) * 64;
        for (int x = 0; x < w; ++x, p += d.pixelStride) { const auto &a = row[(size_t) (x / cell)], &b = row[(size_t) (x / cell + 1)]; const float u = (float) (x % cell) / cell, n = noise[(x + y * 11) & 63]; const auto mix = [&] (size_t j) { return (uint8) std::clamp (a[j] + (b[j] - a[j]) * u + n, 0.0f, 255.0f); }; reinterpret_cast<PixelRGB*> (p)->setARGB (255, mix (0), mix (1), mix (2)); }
    }
    return out;
}
void Backdrop::paint (Graphics& g, Rectangle<int> area, Colour key, Colour fill, float level)
{
    if (area.isEmpty()) return;
    if (image.getWidth() != area.getWidth() || image.getHeight() != area.getHeight() || key != shownKey || fill != shownFill || level != shownLevel) { image = NativeImageType().convert (room (area.getWidth(), area.getHeight(), key, fill, level)); shownKey = key; shownFill = fill; shownLevel = level; }
    g.setOpacity (1.0f); g.drawImageAt (image, area.getX(), area.getY());
}
} // namespace gsc
