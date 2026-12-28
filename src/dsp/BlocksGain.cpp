#include "Blocks.h"
#include "Shape.h"
#include "Trims.h"

// Pedales de ganancia. Cada modelo parte del circuito público del pedal que lo inspira: por dónde corta los graves antes de recortar, cuánta
// ganancia tiene, qué diodos usa y si van en la realimentación o a tierra, y cómo es su control de tono. No son mediciones de los originales.
// Dentro del motor 1.0 equivale a unos 4.4 V de pico, así que un diodo de silicio (0.6 V) recorta en 0.137 y un led (1.7 V) en 0.38.
namespace gsc
{
namespace
{
constexpr float silicon = 0.137f, germanium = 0.075f, led = 0.38f, rail = 1.0f;

// Memoria de los filtros intacta al recalcular sus coeficientes: así una perilla en movimiento no chasquea.
void retune (Biquad& f, const Biquad& to) noexcept { f.b0 = to.b0; f.b1 = to.b1; f.b2 = to.b2; f.a1 = to.a1; f.a2 = to.a2; }
Biquad peakOf (const Band& b, double sr) noexcept { Biquad f; if (b.hz > 0) f.peak (b.hz, b.q, b.db, sr); return f; }

// ---------------------------------------------------------------------------------------------
struct BoostVoice { float cutHz, cutMix; Band band; float ceiling, knee, neg; };
const std::array<BoostVoice, 4> boosts { {
    { 0, 0,        { 0, 1, 0 },           1.50f, 0.35f, 1.0f },         // operacional: limpio hasta el techo
    { 2300, 0.92f, { 3200, 0.7f, 2.5f },  0.62f, 0.90f, 0.62f },        // germanio con condensador de entrada pequeño: solo empuja agudos
    { 45, 0.5f,    { 130, 0.6f, 1.6f },   0.85f, 0.95f, 0.72f },        // FET del preamplificador de un eco de cinta: engorda y redondea
    { 30, 1.0f,    { 900, 0.5f, 1.8f },   1.05f, 0.55f, 0.90f },
} };

class Boost final : public Block
{
public:
    using Block::Block;
private:
    enum { pGain, pLow, pHigh, pModel };
    const BoostVoice& voice() const noexcept { return boosts[(size_t) std::clamp ((int) v[pModel], 0, 3)]; }
    void doPrepare() override { os.prepare (chunk()); }
    void doReset() noexcept override { os.reset(); for (auto* f : { &low, &high, &band, &dc }) f->reset(); cut.reset(); clip.reset(); gain.snap (dbToGain (v[pGain])); }
    void update() noexcept override
    {
        Biquad l, h; l.lowShelf (140, v[pLow], sr); h.highShelf (2600, v[pHigh], sr); retune (low, l); retune (high, h); retune (band, peakOf (voice().band, sr));
        if (voice().cutHz > 0) cut.set (voice().cutHz, sr); dc.highpass (14, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono(); const auto& a = voice(); const float mix = a.cutHz > 0 ? a.cutMix : 0.0f;
        gain.run (dbToGain (v[pGain]), s.n, [&] (int i, float g) { const float x = s.L[i]; s.L[i] = band (high (low (x - mix * cut.lp (x)))) * g; });
        os.run (s.L, s.n, [&] (float* x, int n) { for (int i = 0; i < n; ++i) x[i] = a.ceiling * clip (x[i] / a.ceiling, a.knee, a.neg); });
        for (int i = 0; i < s.n; ++i) s.L[i] = dc (s.L[i]);
        s.copyLeft();
    }
    Oversampled4 os; Biquad low, high, band, dc; OnePole cut; KneeClip clip; Ramp gain;
};

// ---------------------------------------------------------------------------------------------
enum class Tone { tilt, cut, shelf, scoop };
struct Circuit
{
    float hp;                       // condensador de entrada
    Band pre;                       // timbre antes de recortar
    float edge, floor;              // la ganancia actúa por encima de `edge`; por debajo queda `floor` (veces)
    float gMin, gMax;               // dB con el control al mínimo y al máximo
    float slow0, slow10;            // el operacional se queda sin agudos al subir la ganancia: corte con el control a 0 y a 10
    float threshold, knee, neg;
    float clean0, clean10;          // señal directa que se suma al recorte
    float second, hp2, threshold2, knee2, neg2;     // segunda etapa: dB (0 = no hay)
    float postLp;
    std::array<Band, 3> post;
    Tone tone; float ta, tb, tc;
};
const std::array<Circuit, 10> overdrives { {
    // Verde: solo recorta por encima de 720 Hz y suma la señal directa. De ahí los medios al frente y los graves firmes.
    { 32, { 0, 1, 0 }, 720, 0, 21, 41, 40000, 5600, silicon, 0.95f, 1.0f, 1, 1, 0, 0, 1, 1, 1, 9000, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::tilt, 723, 0.07f, 1.25f },
    // Centauro: diodos de germanio a tierra mezclados con la guitarra limpia, que se retira al subir la ganancia.
    { 24, { 1000, 0.5f, 3.0f }, 160, 0.4f, 10, 39, 30000, 9000, germanium * 1.7f, 0.85f, 0.92f, 1.0f, 0.35f, 0, 0, 1, 1, 1, 11000, { { { 980, 0.6f, 1.5f }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::shelf, 1500, 11, 0 },
    // Inglés: dos parejas de diodos con resistencia en la realimentación. Poca ganancia, casi plano.
    { 22, { 0, 1, 0 }, 190, 0.8f, 6, 34, 40000, 12000, silicon * 1.9f, 1.0f, 1.0f, 1, 1, 0, 0, 1, 1, 1, 9500, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::cut, 900, 9500, 0 },
    // Azulejo: dos etapas de transistores en vez de operacional. Abierto, con brillo y algo de golpe abajo.
    { 28, { 0, 1, 0 }, 95, 0.5f, 7, 36, 24000, 11000, 0.30f, 0.55f, 0.72f, 0, 0, 9, 60, 0.42f, 0.55f, 0.85f, 9500, { { { 120, 0.8f, 2.5f }, { 430, 0.8f, -2.5f }, { 3000, 0.7f, 1.5f } } }, Tone::cut, 850, 13000, 0 },
    // Amarillo: como el verde, pero con un diodo de más en un lado.
    { 32, { 0, 1, 0 }, 660, 0, 18, 44, 40000, 4600, silicon, 0.85f, 2.0f, 1, 1, 0, 0, 1, 1, 1, 8500, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::tilt, 600, 0.09f, 1.35f },
    // Obsesivo: MOSFET a tierra y toda la banda; se comporta como un ampli.
    { 26, { 0, 1, 0 }, 70, 0.6f, 8, 44, 26000, 9000, 0.29f, 0.42f, 0.82f, 0.12f, 0.05f, 0, 0, 1, 1, 1, 9000, { { { 1300, 0.6f, 1.5f }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::cut, 1000, 11000, 0 },
    // Natural: conserva los graves y suaviza los agudos.
    { 18, { 220, 0.6f, 1.5f }, 330, 0.9f, 11, 41, 24000, 6500, silicon * 1.1f, 0.95f, 1.0f, 1, 0.9f, 0, 0, 1, 1, 1, 7500, { { { 150, 0.6f, 2.0f }, { 750, 0.7f, 1.2f }, { 0, 1, 0 } } }, Tone::shelf, 1200, 8, 0 },
    // Transparente: recorte muy suave y mucha señal directa.
    { 16, { 0, 1, 0 }, 120, 0.9f, 3, 33, 40000, 11000, silicon * 1.5f, 1.0f, 1.0f, 1, 1, 0, 0, 1, 1, 1, 12000, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::cut, 1300, 15000, 0 },
    // Preciso: para apretar un ampli de alta ganancia, sin graves antes del recorte.
    { 95, { 0, 1, 0 }, 1150, 0, 6, 34, 40000, 8000, silicon * 1.2f, 0.80f, 1.0f, 0.75f, 0.75f, 0, 0, 1, 1, 1, 10500, { { { 1700, 0.6f, 2.0f }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::tilt, 850, 0.12f, 1.5f },
    // Dorado: baja ganancia, dulce y con cuerpo.
    { 20, { 0, 1, 0 }, 170, 0.8f, 4, 33, 30000, 8500, silicon * 1.7f, 1.0f, 0.88f, 1, 0.8f, 0, 0, 1, 1, 1, 8000, { { { 650, 0.6f, 1.5f }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::cut, 1000, 9000, 0 },
} };
const std::array<Circuit, 8> distortions { {
    // Roedor: ganancia enorme con un operacional lento, que lima los agudos antes de los diodos.
    { 30, { 0, 1, 0 }, 1300, 0.30f, 12, 63, 15000, 1700, silicon, 0.40f, 1.0f, 0, 0, 0, 0, 1, 1, 1, 14000, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::cut, 520, 17000, 0 },
    // Naranja: transistor, operacional y diodos a tierra; el tono cruza graves y agudos con un hueco en medio.
    { 34, { 0, 1, 0 }, 110, 0.3f, 24, 54, 12000, 6500, silicon, 0.38f, 1.0f, 0, 0, 0, 0, 1, 1, 1, 7200, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::scoop, 300, 1060, 1.15f },
    // Gobernador: leds a tierra; un ampli inglés en una caja.
    { 32, { 700, 0.5f, 3.0f }, 150, 0.5f, 14, 52, 20000, 6500, led, 0.45f, 0.95f, 0, 0, 0, 0, 1, 1, 1, 7000, { { { 160, 0.8f, 1.5f }, { 1600, 0.7f, 2.0f }, { 0, 1, 0 } } }, Tone::shelf, 1800, 11, 0 },
    // Metálico: medios adelantados antes de recortar, dos recortes y un ecualizador que vacía el centro.
    { 45, { 950, 0.7f, 9.0f }, 180, 0.2f, 18, 52, 14000, 5200, silicon, 0.50f, 1.0f, 0, 0, 14, 90, silicon, 0.35f, 1.0f, 6500, { { { 105, 1.2f, 6.0f }, { 560, 0.8f, -6.0f }, { 4200, 1.3f, 5.0f } } }, Tone::shelf, 2600, 11, 0 },
    // Sueco: dos picos enormes en los medios, el zumbido de sierra del death metal de Estocolmo.
    { 38, { 900, 0.6f, 4.0f }, 140, 0.3f, 20, 56, 13000, 6000, silicon, 0.55f, 1.8f, 0, 0, 12, 80, silicon, 0.40f, 1.0f, 7500, { { { 90, 1.1f, 7.0f }, { 980, 1.3f, 8.5f }, { 1350, 1.6f, 7.0f } } }, Tone::shelf, 1500, 10, 0 },
    // Plus: germanio a tierra y poco más. Casi un fuzz suave.
    { 28, { 0, 1, 0 }, 480, 0.35f, 4, 46, 16000, 5200, germanium * 1.3f, 0.95f, 1.0f, 0, 0, 0, 0, 1, 1, 1, 10000, { { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } } }, Tone::cut, 1100, 13000, 0 },
    // Melena: cascada de etapas, como el canal saturado de un ampli inglés modificado.
    { 60, { 750, 0.5f, 3.5f }, 210, 0.25f, 15, 46, 15000, 7000, 0.30f, 0.65f, 1.3f, 0, 0, 17, 120, 0.34f, 0.50f, 0.85f, 6800, { { { 130, 0.8f, 2.0f }, { 1500, 0.7f, 2.5f }, { 3300, 0.9f, 1.5f } } }, Tone::shelf, 2200, 11, 0 },
    // Motín: denso y parejo, con leds asimétricos.
    { 40, { 850, 0.5f, 3.0f }, 170, 0.35f, 16, 50, 16000, 6500, led * 0.8f, 0.60f, 1.5f, 0, 0, 8, 70, led * 0.9f, 0.55f, 1.0f, 7200, { { { 180, 0.7f, 1.5f }, { 900, 0.6f, 1.5f }, { 0, 1, 0 } } }, Tone::cut, 1300, 11000, 0 },
} };

class Pedal final : public Block
{
public:
    Pedal (const BlockType& t, bool hard) : Block (t), hard (hard) {}
private:
    enum { pDrive, pTone, pLevel, pBody, pModel };
    const Circuit& circuit() const noexcept { return hard ? distortions[(size_t) std::clamp ((int) v[pModel], 0, 7)] : overdrives[(size_t) std::clamp ((int) v[pModel], 0, 9)]; }
    float trim() const noexcept { const auto i = (size_t) std::max (0, (int) v[pModel]); return hard ? trims::distorsion[i] : trims::overdrive[i]; }
    float target() const noexcept { return dbToGain (v[pLevel] + trim()); }
    float amount() const noexcept { const auto& c = circuit(); return dbToGain (lerp (c.gMin, c.gMax, v[pDrive] * 0.1f)); }
    void doPrepare() override { os.prepare (chunk()); }
    void clearShape() noexcept { for (auto* f : { &in, &edge, &slew, &out, &mid }) f->reset(); for (auto* f : { &pre, &low, &tone, &dc }) f->reset(); for (auto& f : post) f.reset(); lpA.reset(); lpB.reset(); one.reset(); two.reset(); }
    void doReset() noexcept override { os.reset(); clearShape(); level.snap (target()); drive.snap (amount()); shown = (int) v[pModel]; }
    void update() noexcept override
    {
        const auto& c = circuit(); const double hi = sr * 4; const float d = v[pDrive] * 0.1f, t = v[pTone] * 0.1f;
        if ((int) v[pModel] != shown) { shown = (int) v[pModel]; clearShape(); drive.snap (amount()); level.snap (target()); }
        in.set (c.hp, hi); edge.set (hard ? c.edge : c.edge * std::pow (0.25, std::max (0.0f, v[pBody] - 2.0f) * 0.125), hi);
        slew.set (c.slow0 * std::pow (c.slow10 / c.slow0, d), hi); out.set (c.postLp, hi); mid.set (std::max (10.0f, c.hp2), hi);
        retune (pre, peakOf (c.pre, hi)); for (size_t i = 0; i < 3; ++i) retune (post[i], peakOf (c.post[i], sr));
        Biquad b; if (hard) b.lowShelf (160, v[pBody] * 1.4 - 7.0, sr); else b.lowShelf (190, (v[pBody] - 2.0) * 0.7, sr); retune (low, b);
        Biquad k; if (c.tone == Tone::shelf) k.highShelf (c.ta, (t * 2 - 1) * c.tb, sr, 0.55); retune (tone, k);
        if (c.tone == Tone::tilt || c.tone == Tone::scoop) lpA.set (c.ta, sr); if (c.tone == Tone::scoop) lpB.set (c.tb, sr); if (c.tone == Tone::cut) lpA.set (c.ta * std::pow (c.tb / c.ta, t), sr);
        dc.highpass (24, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono(); const auto& c = circuit(); const float clean = lerp (c.clean0, c.clean10, v[pDrive] * 0.1f), T = c.threshold, T2 = c.threshold2, second = c.second > 0 ? dbToGain (c.second) : 0.0f; const bool shaped = c.pre.hz > 0;
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            drive.run (amount(), n, [&] (int i, float g)
            {
                const float dry = in.hp (x[i]), u = shaped ? pre (dry) : dry;
                float y = T * one (slew.lp (edge.hp (u) * g + u * c.floor * std::min (g, 4.0f)) / T, c.knee, c.neg) + dry * clean;
                if (second > 0) y = T2 * two (mid.hp (y) * second / T2, c.knee2, c.neg2);
                x[i] = out.lp (y);
            });
        });
        const float t = v[pTone] * 0.1f, tilt = c.tone == Tone::tilt ? c.tb * std::pow (c.tc / c.tb, t) : 0.0f;
        level.run (target(), s.n, [&] (int i, float g)
        {
            float x = s.L[i];
            switch (c.tone)
            {
                case Tone::tilt:  { const float l = lpA.lp (x); x = l + tilt * (x - l); break; }
                case Tone::cut:   x = lpA.lp (x); break;
                case Tone::shelf: x = tone (x); break;
                case Tone::scoop: x = c.tc * ((1.0f - t) * 1.3f * lpA.lp (x) + t * 1.5f * lpB.hp (x)); break;
            }
            for (auto& f : post) x = f (x);
            s.L[i] = dc (low (x)) * g;
        });
        s.copyLeft();
    }
    const bool hard; int shown = 0;
    Oversampled4 os; OnePole in, edge, slew, out, mid, lpA, lpB; Biquad pre, low, tone, dc; std::array<Biquad, 3> post; KneeClip one, two; Ramp level, drive;
};

// ---------------------------------------------------------------------------------------------
// Fuzz: dos etapas de transistores en serie. La primera se despolariza al tocar fuerte, y de ahí el ataque que se hunde y vuelve.
struct FuzzCircuit
{
    float hp1, lp1, gMin, gMax, knee1, neg1, bias, shift;
    float hp2, lp2, second, knee2, neg2;
    float octave, starve;           // rectificado que dobla la frecuencia; falta de corriente que corta el final de la nota
    bool scoop; float ta, tb;       // tono con hueco en medios (graves, agudos en Hz) o de estante (Hz, dB)
    Band post;
};
const std::array<FuzzCircuit, 8> fuzzes { {
    { 70, 3200, 17, 46, 0.80f, 1.0f, 0.00f, 0.00f, 90, 3400, 22, 0.75f, 1.0f, 0, 0, true, 410, 1250, { 0, 1, 0 } },                     // Pi
    { 38, 5200, 14, 44, 0.90f, 0.45f, 0.18f, 0.55f, 30, 6500, 9, 0.60f, 0.70f, 0, 0, false, 1500, 9, { 700, 0.5f, 1.5f } },             // Cara de germanio
    { 45, 9000, 18, 50, 0.55f, 0.55f, 0.12f, 0.35f, 35, 9500, 10, 0.40f, 0.75f, 0, 0, false, 1900, 9, { 0, 1, 0 } },                    // Cara de silicio
    { 60, 6500, 20, 50, 0.75f, 0.60f, 0.12f, 0.40f, 70, 6000, 14, 0.55f, 0.80f, 0, 0, false, 1600, 10, { 1100, 0.6f, 3.0f } },          // Curvador
    { 90, 7500, 18, 46, 0.70f, 0.80f, 0.05f, 0.20f, 160, 7000, 12, 0.60f, 1.0f, 0.85f, 0, false, 1800, 9, { 1500, 0.6f, 2.0f } },       // Octavado
    { 55, 11000, 26, 58, 0.25f, 0.70f, 0.05f, 0.25f, 40, 11000, 16, 0.20f, 0.90f, 0, 1.0f, false, 2200, 10, { 0, 1, 0 } },              // Fábrica
    { 60, 8000, 22, 52, 0.60f, 1.0f, 0.00f, 0.10f, 80, 9000, 14, 0.90f, 1.0f, 0.55f, 0, true, 520, 1500, { 95, 0.9f, 2.0f } },          // Super
    { 40, 2600, 17, 45, 0.85f, 1.0f, 0.00f, 0.00f, 55, 2900, 21, 0.80f, 1.0f, 0, 0, true, 520, 1050, { 110, 0.8f, 2.0f } },             // Ruso
} };

class Fuzz final : public Block
{
public:
    using Block::Block;
private:
    enum { pFuzz, pTone, pLevel, pModel };
    const FuzzCircuit& circuit() const noexcept { return fuzzes[(size_t) std::clamp ((int) v[pModel], 0, 7)]; }
    float target() const noexcept { return dbToGain (v[pLevel] + trims::fuzz[(size_t) std::max (0, (int) v[pModel])]); }
    float amount() const noexcept { const auto& c = circuit(); return dbToGain (lerp (c.gMin, c.gMax, v[pFuzz] * 0.1f)); }
    void doPrepare() override { os.prepare (chunk()); }
    void clearShape() noexcept { for (auto* f : { &hp1, &hp2, &lp1, &lp2, &toneLow, &toneHigh, &flat }) f->reset(); for (auto* f : { &tone, &post, &dc }) f->reset(); charge.reset(); follow.reset(); one.reset(); two.reset(); fold.reset(); }
    void doReset() noexcept override { os.reset(); clearShape(); level.snap (target()); drive.snap (amount()); shown = (int) v[pModel]; }
    void update() noexcept override
    {
        const auto& c = circuit(); const double hi = sr * 4;
        if ((int) v[pModel] != shown) { shown = (int) v[pModel]; clearShape(); drive.snap (amount()); level.snap (target()); }
        hp1.set (c.hp1, hi); hp2.set (c.hp2, hi); lp1.set (c.lp1, hi); lp2.set (c.lp2, hi); flat.set (45, hi); charge.set (3.0, 70, hi); follow.set (1.0, 45, hi);
        if (c.scoop) { toneLow.set (c.ta, sr); toneHigh.set (c.tb, sr); } Biquad k; if (! c.scoop) k.highShelf (c.ta, (v[pTone] - 5.0) * 0.2 * c.tb, sr, 0.55); retune (tone, k); retune (post, peakOf (c.post, sr)); dc.highpass (30, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono(); const auto& c = circuit(); constexpr float T = 0.15f; const float second = dbToGain (c.second), still = (float) KneeClip::value (c.bias, c.knee1, c.neg1);
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            drive.run (amount(), n, [&] (int i, float g)
            {
                const float u = hp1.hp (x[i]) * g / T, load = std::min (1.6f, charge (std::max (0.0f, std::abs (u) - 0.8f)));
                float a = lp1.lp (one (u + c.bias - c.shift * load, c.knee1, c.neg1) - still);
                if (c.octave > 0) { const float r = fold (a); a = lerp (a, 2.0f * flat.hp (r), c.octave); }
                if (c.starve > 0) { const float e = follow (std::abs (u)); a *= clamp01 ((e - 0.16f) * 5.0f); }
                x[i] = T * lp2.lp (two (hp2.hp (a) * second, c.knee2, c.neg2));
            });
        });
        const float t = v[pTone] * 0.1f;
        level.run (target(), s.n, [&] (int i, float g)
        {
            float x = s.L[i]; x = c.scoop ? (1.0f - t) * 1.3f * toneLow.lp (x) + t * 1.5f * toneHigh.hp (x) : tone (x);
            s.L[i] = dc (post (x)) * g;
        });
        s.copyLeft();
    }
    int shown = 0;
    Oversampled4 os; OnePole hp1, hp2, lp1, lp2, toneLow, toneHigh, flat; Biquad tone, post, dc; Envelope charge, follow; KneeClip one, two; Rectifier fold; Ramp level, drive;
};
} // namespace

std::vector<BlockType> gainBlocks()
{
    const ParamInfo nivel { "nivel", "Nivel", -20, 12, 0, Unit::dB };
    return {
        withModels ({ "boost", "Boost", "Boost", "Empuje limpio para la entrada del amplificador.", Group::gain, FileKind::none,
          { { "ganancia", "Ganancia", 0, 24, 6, Unit::dB }, { "graves", "Graves", -12, 12, 0, Unit::dB }, { "agudos", "Agudos", -12, 12, 0, Unit::dB } },
          maker<Boost>() },
          { { "Empuje", "MXR", "Micro Amp M133", "Sube el volumen sin colorear.", 0xffb9b7ae, 0xffe6e2d2 },
            { "Agudillo", "Dallas", "Rangemaster Treble Booster", "Germanio que adelanta los agudos y despierta a un ampli inglés.", 0xff5d6166, 0xffb9c3cc },
            { "Eco previo", "Xotic", "EP Booster (previo del Echoplex EP-3)", "Engorda y redondea, como el previo de un eco de cinta.", 0xff8f1f24, 0xfff06a70 },
            { "Chispa", "TC Electronic", "Spark Booster", "Limpio con un empujón en los medios.", 0xffa3271f, 0xffff7a5c } }),
        withModels ({ "overdrive", "Overdrive", "Drive", "Saturación suave que respeta el ataque.", Group::gain, FileKind::none,
          { { "drive", "Drive", 0, 10, 4 }, { "tono", "Tono", 0, 10, 5 }, nivel, { "cuerpo", "Cuerpo", 0, 10, 2 } }, maker<Pedal> (false) },
          { { "Verde", "Ibanez", "TS808 Tube Screamer", "Medios al frente y graves firmes.", 0xff3c8a4c, 0xff6fe08a },
            { "Centauro", "Klon", "Centaur", "Mezcla la guitarra limpia con el recorte: empuja sin tapar.", 0xffa8874a, 0xffefcf83 },
            { "Inglés", "Marshall", "Bluesbreaker (1991)", "Poca ganancia y muy abierto.", 0xff2b2d31, 0xffd9c27a },
            { "Azulejo", "BOSS", "BD-2 Blues Driver", "Brillante y dinámico, responde al volumen de la guitarra.", 0xff2f62a8, 0xff6fa8ff },
            { "Amarillo", "BOSS", "SD-1 Super OverDrive", "Recorte asimétrico, más áspero que el verde.", 0xffc79a1f, 0xffffd24a },
            { "Obsesivo", "Fulltone", "OCD", "Toda la banda, como un ampli al límite.", 0xffc9c6bd, 0xfff2ecd8 },
            { "Natural", "Nobels", "ODR-1", "Conserva los graves; favorito en Nashville.", 0xff2f7a43, 0xff8ff0a0 },
            { "Cristalino", "Paul Cochrane", "Timmy", "Casi invisible: solo más cuerpo.", 0xff5b4a9c, 0xffa996ff },
            { "Preciso", "Horizon Devices", "Precision Drive", "Aprieta un ampli de alta ganancia.", 0xff23262b, 0xff7fe3ff },
            { "Dorado", "Vemuram", "Jan Ray", "Baja ganancia, dulce y con cuerpo.", 0xff9c7a35, 0xffffd98a } }),
        withModels ({ "distorsion", "Distorsión", "Dist", "Recorte duro con mucha ganancia.", Group::gain, FileKind::none,
          { { "drive", "Drive", 0, 10, 5 }, { "tono", "Tono", 0, 10, 6 }, nivel, { "graves", "Graves", 0, 10, 5 } }, maker<Pedal> (true) },
          { { "Roedor", "ProCo", "RAT", "Del crunch al fuzz; muerde sin chillar.", 0xff1d1e20, 0xffd6d9dd },
            { "Naranja", "BOSS", "DS-1 Distortion", "Filosa, con los medios recogidos.", 0xffc9601f, 0xffff9248 },
            { "Gobernador", "Marshall", "The Guv'nor", "Un ampli inglés en una caja.", 0xff24262a, 0xffe8c65a },
            { "Metálico", "BOSS", "MT-2 Metal Zone", "Graves enormes y centro vacío.", 0xff3a3d42, 0xffff8a5c },
            { "Sueco", "BOSS", "HM-2 Heavy Metal", "El zumbido de sierra del metal de Estocolmo.", 0xff1c1d20, 0xffff5a2e },
            { "Plus", "MXR", "Distortion+", "Germanio sencillo y crudo.", 0xffb8951f, 0xffffd95a },
            { "Melena", "Friedman", "BE-OD", "Cascada de etapas de un inglés modificado.", 0xff2a2a2d, 0xffd9b36c },
            { "Motín", "Suhr", "Riot", "Denso y parejo, para solos.", 0xff7a2028, 0xffff6f7a } }),
        withModels ({ "fuzz", "Fuzz", "Fuzz", "Transistores al límite.", Group::gain, FileKind::none,
          { { "fuzz", "Fuzz", 0, 10, 6 }, { "tono", "Tono", 0, 10, 4.5f }, nivel }, maker<Fuzz>() },
          { { "Pi", "Electro-Harmonix", "Big Muff Pi (Ram's Head, 1973)", "Muro de sostenido con el centro hueco.", 0xffa8aab0, 0xffff6a6a },
            { "Germanio", "Dallas Arbiter", "Fuzz Face (germanio, 1966)", "Redondo; se limpia al bajar el volumen de la guitarra.", 0xff8f2a2f, 0xffff7d84 },
            { "Silicio", "Dallas Arbiter", "Fuzz Face (silicio BC108)", "Más filo y más ganancia.", 0xff2b5f8f, 0xff74bdff },
            { "Curvador", "Sola Sound", "Tone Bender MkII", "Medios agresivos del rock inglés.", 0xff6d7178, 0xffd3dae3 },
            { "Octavado", "Roger Mayer", "Octavia", "Añade una octava arriba. Mejor con notas sueltas en el mástil.", 0xff3b4a8c, 0xff8fa4ff },
            { "Fábrica", "Z.Vex", "Fuzz Factory", "Se corta y chisporrotea al apagarse la nota.", 0xff7d4a94, 0xffdf9bff },
            { "Super", "Univox", "Super-Fuzz", "Octava, graves y hueco en medios.", 0xffb5662a, 0xffffad66 },
            { "Ruso", "Sovtek", "Big Muff (verde militar)", "Más graves y menos hueco; ideal también para bajo.", 0xff4d5a35, 0xffb8d47a } }),
    };
}
} // namespace gsc
