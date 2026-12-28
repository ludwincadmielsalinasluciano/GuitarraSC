#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <vector>

// Estilo de escenario de la casa: la paleta, el cristal y el ajuste a la pantalla que comparten SecuenciasSC, GuitarraSC,
// PianoSC y MonitoreoSC. No depende de nada de esta app: para otra con JUCE basta con copiar este archivo.
// Los valores salen de StagePalette.kt, LiquidGlass.kt y ScreenFit.kt de SecuenciasSC (decisiones D-050 y D-051).
// Esta copia es la variante nocturna de GuitarraSC 0.4.0: mismos significados y mismos colores vivos, con el fondo casi negro y lo encendido
// iluminado por el filo en vez de relleno. Las de las otras apps siguen con los grises de siempre.
namespace stage
{
// ---------------------------------------------------------------------------------------- Paleta
// Los colores se nombran por lo que significan y cada uno significa una sola cosa: verde = suena, cian = elegido o encendido,
// ámbar = lo que sigue, magenta = click y guía, amarillo = solo, rojo = alerta o paro. Lo apagado no lleva color.
// Sin `inline` a propósito: así cada archivo los tiene listos antes de copiarlos a sus propias constantes.
const juce::Colour canvas { 0xff030406 }, panel { 0xff0a0c10 }, panelRaised { 0xff0e1015 }, control { 0xff12151b }, controlHover { 0xff1d222c },
                          controlBorder { 0xff292f3b },     // borde de todo lo que se puede tocar
                          hairline { 0xff161a21 }, well { 0xff010203 }, meterBlack { 0xff000000 },
                          textCritical { 0xffffffff }, text { 0xffe2e8f0 }, textSecondary { 0xff94a3b8 },
                          playing { 0xff00e676 }, active { 0xff00e5ff }, next { 0xffffab00 }, click { 0xffd500f9 }, solo { 0xffffea00 }, alert { 0xffff1744 },
                          off { 0xff1b1f28 }, offText { 0xff5f6d82 },
                          muted { 0xff94a3b8 },             // un «silenciar» pulsado: claro, pero sin color
                          meterLow { 0xff00e676 }, meterMid { 0xffffea00 }, meterPeak { 0xffff1744 };
namespace track
{
const juce::Colour click { 0xffe040fb }, drums { 0xff2979ff }, bass { 0xff651fff }, keys { 0xff00b8d4 }, sequence { 0xffff6d00 }, vocals { 0xfff50057 }, guitar { 0xffaeea00 };
}

inline juce::Colour mix (juce::Colour a, juce::Colour b, float t) { return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t)); }
inline float luminance (juce::Colour c)
{
    const auto line = [] (float v) { return v <= 0.04045f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * line (c.getFloatRed()) + 0.7152f * line (c.getFloatGreen()) + 0.0722f * line (c.getFloatBlue());
}
inline float contrast (juce::Colour a, juce::Colour b) { const float x = luminance (a) + 0.05f, y = luminance (b) + 0.05f; return x > y ? x / y : y / x; }
// Texto sobre una pieza encendida: su mismo color, casi blanco, porque el relleno es oscuro.
inline juce::Colour inkLit (juce::Colour c) { return mix (c, textCritical, 0.62f); }
// Un color para textos y líneas finas sobre fondo oscuro: aclara solo los que no contrastan.
inline juce::Colour onDark (juce::Colour c) { auto tone = c; for (int i = 1; i <= 8 && contrast (tone, panel) < 4.5f; ++i) tone = mix (c, juce::Colours::white, 0.1f * (float) i); return tone; }

// ---------------------------------------------------------------------------------------- Luz ambiental
// Negro carbón con tres luces apenas perceptibles. Se calcula con decimales y un grano finísimo, porque un degradado tan oscuro se vería
// a franjas, y se guarda ya dibujada: encima se repinta muchas veces por segundo.
class Ambient
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<int> area)
    {
        if (area.isEmpty()) return;
        if (image.getWidth() != area.getWidth() || image.getHeight() != area.getHeight()) image = juce::NativeImageType().convert (draw (area.getWidth(), area.getHeight()));
        g.setOpacity (1.0f); g.drawImageAt (image, area.getX(), area.getY());
    }
private:
    static juce::Image draw (int w, int h)
    {
        struct Light { juce::Colour c; float x, y, radius, alpha; };
        const Light lights[] { { track::keys, 0.04f, -0.04f, 0.52f, 0.020f }, { track::bass, 0.98f, 0.06f, 0.50f, 0.026f }, { click, 0.62f, 1.12f, 0.46f, 0.010f } };
        using Tone = std::array<float, 3>; const auto tone = [] (juce::Colour c) { return Tone { (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue() }; };
        const auto fall = [] (float t) { constexpr float k[] { 1.0f, 0.62f, 0.30f, 0.09f, 0.0f }; if (t >= 1) return 0.0f; const float at = t * 4; const int i = (int) at; return k[i] + (k[i + 1] - k[i]) * (at - (float) i); };
        constexpr int cell = 8; const int across = w / cell + 2, down = h / cell + 2; const float reach = (float) juce::jmax (w, h); std::vector<Tone> grid ((size_t) (across * down), tone (canvas));
        for (int gy = 0; gy < down; ++gy) for (int gx = 0; gx < across; ++gx) for (const auto& l : lights)
        {
            const float dx = (float) (gx * cell) - (float) w * l.x, dy = (float) (gy * cell) - (float) h * l.y, a = l.alpha * fall (std::sqrt (dx * dx + dy * dy) / juce::jmax (1.0f, reach * l.radius));
            auto& c = grid[(size_t) (gy * across + gx)]; const auto t = tone (l.c); for (size_t i = 0; i < 3; ++i) c[i] += (t[i] - c[i]) * a;
        }
        std::array<float, 4096> grain; juce::Random rng (11); for (auto& n : grain) n = 0.5f + 0.9f * (rng.nextFloat() - rng.nextFloat());
        juce::Image out (juce::Image::RGB, w, h, false, juce::SoftwareImageType()); juce::Image::BitmapData d (out, juce::Image::BitmapData::writeOnly); std::vector<Tone> row ((size_t) across);
        for (int y = 0; y < h; ++y)
        {
            const int gy = y / cell; const float v = (float) (y % cell) / cell; for (int i = 0; i < across; ++i) for (size_t j = 0; j < 3; ++j) { const float a = grid[(size_t) (gy * across + i)][j]; row[(size_t) i][j] = a + (grid[(size_t) ((gy + 1) * across + i)][j] - a) * v; }
            auto* p = d.getLinePointer (y); const auto* noise = grain.data() + (y * 37 % 64) * 64;
            for (int x = 0; x < w; ++x, p += d.pixelStride)
            {
                const auto &a = row[(size_t) (x / cell)], &b = row[(size_t) (x / cell + 1)]; const float u = (float) (x % cell) / cell, n = noise[(x + y * 11) & 63];
                const auto at = [&] (size_t j) { return (juce::uint8) juce::jlimit (0.0f, 255.0f, a[j] + (b[j] - a[j]) * u + n); }; reinterpret_cast<juce::PixelRGB*> (p)->setARGB (255, at (0), at (1), at (2));
            }
        }
        return out;
    }
    juce::Image image;
};

// ---------------------------------------------------------------------------------------- Cristal
// Borde de cristal: línea base siempre visible, un reflejo fuerte arriba a la izquierda que vuelve abajo a la derecha y un segundo filo interior.
inline void rim (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour base = controlBorder, float strength = 1.0f, float width = 1.0f)
{
    r = r.reduced (width * 0.5f); if (r.isEmpty()) return; radius = juce::jmax (0.0f, juce::jmin (radius, juce::jmin (r.getWidth(), r.getHeight()) * 0.5f)); const auto white = [] (float a) { return juce::Colours::white.withAlpha (juce::jmin (1.0f, a)); };
    g.setColour (base); g.drawRoundedRectangle (r, radius, width); if (strength <= 0) return;
    juce::ColourGradient light (white (0.40f * strength), r.getTopLeft(), white (0.22f * strength), r.getBottomRight(), false); light.addColour (0.26, white (0.10f * strength)); light.addColour (0.52, white (0.03f * strength)); light.addColour (0.80, white (0.06f * strength));
    g.setGradientFill (light); g.drawRoundedRectangle (r, radius, width); light.multiplyOpacity (0.22f); g.setGradientFill (light); g.drawRoundedRectangle (r.reduced (width), juce::jmax (0.0f, radius - width), width);
}
// Cuerpo de un botón o una tarjeta. Con `lit` es una pieza encendida: cristal oscuro teñido de su color y con el filo encendido, como un letrero de neón.
// El color nunca llena la pieza: en un escenario a oscuras, una tarjeta entera en cian deslumbra.
inline void fill (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour fill, bool lit = false, float opacity = 0.88f)
{
    const float a = lit ? 1.0f : opacity; if (lit) fill = mix (panel, fill, 0.23f);
    juce::ColourGradient light (mix (fill, juce::Colours::white, lit ? 0.07f : 0.05f).withMultipliedAlpha (a), 0, r.getY(), mix (fill, juce::Colours::black, lit ? 0.42f : 0.22f).withMultipliedAlpha (a), 0, r.getBottom(), false); light.addColour (0.5, fill.withMultipliedAlpha (a));
    g.setGradientFill (light); g.fillRoundedRectangle (r, radius);
}
inline void body (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour tint = control, bool lit = false, juce::Colour edge = controlBorder, float opacity = 0.88f)
{ radius = juce::jmin (radius, juce::jmin (r.getWidth(), r.getHeight()) * 0.5f); fill (g, r, radius, tint, lit, opacity); rim (g, r, radius, edge, lit ? 0.9f : 0.62f, lit ? 1.5f : 1.0f); }
// Panel fijo, que no se pulsa, para agrupar contenido.
inline void pane (juce::Graphics& g, juce::Rectangle<float> r, float radius = 18.0f, juce::Colour edge = hairline)
{
    g.setGradientFill (juce::ColourGradient (panelRaised.withAlpha (0.72f), 0, r.getY(), panel.withAlpha (0.78f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, radius); rim (g, r, radius, edge, 0.42f);
}
// Resplandor por fuera de algo encendido. No rellena el interior.
inline void glow (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour c, float strength, float reach = 8.0f)
{ const int steps = 4; const float w = reach / (float) steps; for (int i = 0; i < steps; ++i) { const float out = w * ((float) i + 0.5f), k = 1.0f - (float) i / (float) steps; g.setColour (c.withAlpha (juce::jlimit (0.0f, 1.0f, 0.42f * strength * k * k))); g.drawRoundedRectangle (r.expanded (out), radius + out, w + 0.3f); } }

// ---------------------------------------------------------------------------------------- Medidor
// Luces de hardware sobre negro puro: verde, amarillo y, en los últimos 3 dB, rojo. `level` y `peak` van de 0 a 1 en una escala de 60 dB.
inline void ledMeter (juce::Graphics& g, juce::Rectangle<float> r, bool horizontal, float level, float peak, bool dim = false)
{
    const float length = horizontal ? r.getWidth() : r.getHeight(), step = 4.0f; g.setColour (meterBlack); g.fillRect (r); if (length < step) return;
    const float edge = juce::jmin (r.getWidth(), r.getHeight()) > 6 ? 1.0f : 0.0f; r = r.reduced (horizontal ? 1.0f : edge, horizontal ? edge : 1.0f);
    const auto part = [&] (float from, float to) { return horizontal ? juce::Rectangle<float> (r.getX() + from, r.getY(), to - from, r.getHeight()) : juce::Rectangle<float> (r.getX(), r.getBottom() - to, r.getWidth(), to - from); };
    const float all = horizontal ? r.getWidth() : r.getHeight(), lit = juce::jlimit (0.0f, 1.0f, level) * all; juce::RectangleList<float> dark, low, mid, high;
    for (float at = 0; at + step - 1 <= all; at += step) { const auto led = part (at, at + step - 1); const float t = (at + step) / all; if (at + 1 > lit) dark.addWithoutMerging (led); else (t > 0.95f ? high : t > 0.80f ? mid : low).addWithoutMerging (led); }
    const float a = dim ? 0.35f : 1.0f; g.setColour (juce::Colour (0xff12151a)); g.fillRectList (dark); g.setColour (meterLow.withAlpha (a)); g.fillRectList (low); g.setColour (meterMid.withAlpha (a)); g.fillRectList (mid); g.setColour (meterPeak.withAlpha (a)); g.fillRectList (high);
    if (peak > 0.02f) { const float at = juce::jlimit (0.0f, all - 2.0f, peak * all); g.setColour ((peak > 0.95f ? meterPeak : peak > 0.80f ? meterMid : mix (meterLow, juce::Colours::white, 0.45f)).withAlpha (a)); g.fillRect (part (at, at + 2)); }
}

// El mismo medidor para uno que se mueve sin parar: guarda la tira encendida y la apagada ya dibujadas y solo copia el trozo de cada una.
class LedStrip
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<float> r, bool horizontal, float level, float peak)
    {
        const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), length = horizontal ? r.getWidth() : r.getHeight(); if (length < 6 || r.isEmpty()) { g.setColour (meterBlack); g.fillRect (r); return; }
        if (const std::array<float, 4> now { r.getWidth(), r.getHeight(), scale, horizontal ? 1.0f : 0.0f }; now != made || ! lit.isValid()) { made = now; lit = draw (r, scale, horizontal, 1); dark = draw (r, scale, horizontal, 0); }
        const float on = juce::jlimit (0.0f, length, 1 + 4 * std::ceil ((juce::jlimit (0.0f, 1.0f, level) * (length - 2) - 1) / 4)); const auto at = juce::AffineTransform::scale (1 / scale).translated (r.getPosition()); auto rest = r; const auto part = horizontal ? rest.removeFromLeft (on) : rest.removeFromBottom (on);
        if (! rest.isEmpty()) { g.setFillType (juce::FillType (dark, at)); g.fillRect (rest); } if (! part.isEmpty()) { g.setFillType (juce::FillType (lit, at)); g.fillRect (part); }
        if (peak > 0.02f) { const float p = 1 + juce::jlimit (0.0f, length - 4, peak * (length - 2)); g.setColour (peak > 0.95f ? meterPeak : peak > 0.80f ? meterMid : mix (meterLow, juce::Colours::white, 0.45f)); g.fillRect (horizontal ? juce::Rectangle<float> (r.getX() + p, r.getY(), 2, r.getHeight()) : juce::Rectangle<float> (r.getX(), r.getBottom() - p - 2, r.getWidth(), 2)); }
    }
private:
    static juce::Image draw (juce::Rectangle<float> r, float scale, bool horizontal, float level)
    {
        juce::Image out (juce::Image::RGB, (int) std::ceil (r.getWidth() * scale), (int) std::ceil (r.getHeight() * scale), true); juce::Graphics g (out); g.addTransform (juce::AffineTransform::scale (scale)); ledMeter (g, r.withZeroOrigin(), horizontal, level, 0); return out;
    }
    juce::Image lit, dark; std::array<float, 4> made {};
};

// ---------------------------------------------------------------------------------------- Ajuste a la pantalla
// Escala de toda la interfaz para una ventana de ese tamaño. Por debajo de `fit` se encoge entera, hasta el 70 %; por encima de `grow` crece, para
// que en un monitor grande se lea a la misma distancia. Manda el lado más justo: ningún formato deja controles fuera de la vista.
struct Fit { float fitWidth = 1240, fitHeight = 740, growWidth = 1720, growHeight = 940; };
inline float scaleFor (float width, float height, Fit f = {})
{
    const float shrink = juce::jmin (width / f.fitWidth, height / f.fitHeight), grow = juce::jmin (width / f.growWidth, height / f.growHeight), scale = shrink < 1 ? juce::jmax (0.70f, shrink) : juce::jlimit (1.0f, 2.4f, grow);
    return std::floor (scale * 100.0f + 0.001f) / 100.0f;      // pasos del 1 %: al arrastrar el borde de la ventana el tamaño de letra no tiembla
}
} // namespace stage
