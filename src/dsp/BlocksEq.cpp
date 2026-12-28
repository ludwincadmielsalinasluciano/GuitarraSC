#include "Blocks.h"
#include "Shape.h"

// Ecualizadores. Todos enseñan su curva real en el panel: la misma que se aplica al sonido.
namespace gsc
{
namespace
{
using Values = std::array<float, kMaxParams>;
using Filters = std::array<Biquad, 10>;

class Equaliser final : public Block
{
public:
    using Block::Block;
    bool response (const std::vector<float>& hz, std::vector<float>& gain) const override
    {
        std::array<float, kMaxParams> p {};
        for (size_t i = 0; i < p.size(); ++i) p[i] = param[i].load (std::memory_order_relaxed);
        std::array<Biquad, 6> f; design (f, p);
        gain.assign (hz.size(), dbToGain (p[pLevel]));
        for (size_t k = 0; k < hz.size(); ++k) for (auto& b : f) gain[k] *= (float) b.magnitude (hz[k], sr);
        return true;
    }
private:
    enum { pLow, pF1, pG1, pF2, pG2, pQ2, pF3, pG3, pQ3, pF4, pG4, pHigh, pLevel };
    void design (std::array<Biquad, 6>& f, const std::array<float, kMaxParams>& p) const noexcept
    {
        if (p[pLow] > 20.5f) f[0].highpass (p[pLow], 0.707, sr);
        f[1].lowShelf (p[pF1], p[pG1], sr);
        f[2].peak (p[pF2], p[pQ2], p[pG2], sr);
        f[3].peak (p[pF3], p[pQ3], p[pG3], sr);
        f[4].highShelf (p[pF4], p[pG4], sr);
        if (p[pHigh] < 19900.0f) f[5].lowpass (p[pHigh], 0.707, sr);
    }
    void doPrepare() override {}
    void doReset() noexcept override { for (auto& ch : bands) for (auto& f : ch) f.reset(); level.snap (dbToGain (v[pLevel])); }
    void update() noexcept override
    {
        std::array<Biquad, 6> f; design (f, v);
        for (auto& ch : bands) for (size_t i = 0; i < f.size(); ++i)
        { f[i].z1 = ch[i].z1; f[i].z2 = ch[i].z2; ch[i] = f[i]; f[i].z1 = f[i].z2 = 0; }
    }
    void process (Signal& s) noexcept override
    {
        level.run (dbToGain (v[pLevel]), s.n, [&] (int i, float g)
        {
            float l = s.L[i], r = s.R[i];
            for (auto& f : bands[0]) l = f (l);
            if (s.stereo) for (auto& f : bands[1]) r = f (r);
            s.L[i] = l * g; s.R[i] = r * g;
        });
        if (! s.stereo) { bands[1] = bands[0]; s.copyLeft(); }
    }
    std::array<std::array<Biquad, 6>, 2> bands; Ramp level;
};

// ---------------------------------------------------------------------------------------------
// Ecualizador de bandas fijas: `Design` pone los filtros a partir de los controles y dice cuánto ensucia el aparato.
template <class Design>
class FixedEq final : public Block
{
public:
    using Block::Block;
    bool response (const std::vector<float>& hz, std::vector<float>& gain) const override
    {
        Values p {}; for (size_t i = 0; i < p.size(); ++i) p[i] = param[i].load (std::memory_order_relaxed);
        Filters f; Design::design (f, p, sr); gain.assign (hz.size(), dbToGain (p[Design::level]));
        for (size_t k = 0; k < hz.size(); ++k) for (auto& b : f) gain[k] *= (float) b.magnitude (hz[k], sr);
        return true;
    }
private:
    void doPrepare() override {}
    void doReset() noexcept override { for (auto& ch : bands) for (auto& f : ch) f.reset(); level.snap (dbToGain (v[Design::level])); }
    void update() noexcept override
    {
        Filters f; Design::design (f, v, sr);
        for (auto& ch : bands) for (size_t i = 0; i < f.size(); ++i) { ch[i].b0 = f[i].b0; ch[i].b1 = f[i].b1; ch[i].b2 = f[i].b2; ch[i].a1 = f[i].a1; ch[i].a2 = f[i].a2; }
        drive = Design::warmth (v);
    }
    void process (Signal& s) noexcept override
    {
        const float skew = 0.12f, still = SoftClip::at (skew), slope = 1.0f / ((1 - still * still) * std::sqrt (1 - still * still));
        const auto warm = [&] (float x) { return drive > 0.001f ? slope * (SoftClip::at (x * drive + skew) - still) / drive : x; };
        level.run (dbToGain (v[Design::level]), s.n, [&] (int i, float g)
        {
            float l = warm (s.L[i]), r = s.R[i]; for (auto& f : bands[0]) l = f (l);
            if (s.stereo) { r = warm (r); for (auto& f : bands[1]) r = f (r); }
            s.L[i] = l * g; s.R[i] = r * g;
        });
        if (! s.stereo) { bands[1] = bands[0]; s.copyLeft(); }
    }
    std::array<Filters, 2> bands; Ramp level; float drive = 0;
};

// Gráficos: con poco recorrido la campana es ancha; al llevarla al tope se estrecha.
template <size_t N> void graphic (Filters& f, const Values& p, const std::array<double, N>& hz, double narrow, float most, double sr) noexcept
{ for (size_t i = 0; i < N; ++i) f[i].peak (hz[i], narrow * (0.55 + 0.6 * std::abs (p[i]) / most), p[i], sr); }

struct Seven { enum { level = 7 }; static constexpr std::array<double, 7> hz { 100, 200, 400, 800, 1600, 3200, 6400 };
    static void design (Filters& f, const Values& p, double sr) noexcept { graphic (f, p, hz, 1.25, 15, sr); } static float warmth (const Values&) noexcept { return 0; } };
struct Ten { enum { level = 10 }; static constexpr std::array<double, 10> hz { 31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    static void design (Filters& f, const Values& p, double sr) noexcept { graphic (f, p, hz, 1.45, 12, sr); } static float warmth (const Values&) noexcept { return 0; } };
struct Five { enum { level = 5 }; static constexpr std::array<double, 5> hz { 80, 240, 750, 2200, 6600 };
    static void design (Filters& f, const Values& p, double sr) noexcept { graphic (f, p, hz, 0.95, 12, sr); } static float warmth (const Values&) noexcept { return 0; } };

// Pasivo: subir y bajar los graves a la vez no se anula, deja un empujón abajo y un hueco justo encima.
struct Passive
{
    enum { lowHz, lowUp, lowDown, highHz, highUp, width, cutHz, cut, level, tubes };
    static void design (Filters& f, const Values& p, double sr) noexcept
    {
        static constexpr double lows[] { 20, 30, 60, 100 }, highs[] { 3000, 4000, 5000, 8000, 10000, 12000 }, cuts[] { 5000, 10000, 20000 };
        const double lo = lows[std::clamp ((int) p[lowHz], 0, 3)], hi = highs[std::clamp ((int) p[highHz], 0, 5)], ct = cuts[std::clamp ((int) p[cutHz], 0, 2)];
        f[0].lowShelf (lo * 1.7, p[lowUp] * 1.35, sr, 0.6); f[1].lowShelf (lo * 5.2, -p[lowDown] * 1.5, sr, 0.6); f[2].peak (hi, 2.2 - 0.18 * p[width], p[highUp] * 1.6, sr); f[3].highShelf (ct * 0.8, -p[cut] * 1.6, sr, 0.6);
    }
    static float warmth (const Values& p) noexcept { return p[tubes] * 0.11f; }
};
struct Console
{
    enum { cutHz, lowHz, low, midHz, mid, high, iron, level };
    static void design (Filters& f, const Values& p, double sr) noexcept
    {
        static constexpr double cuts[] { 0, 50, 80, 160, 300 }, lows[] { 35, 60, 110, 220 }, mids[] { 360, 700, 1600, 3200, 4800, 7200 };
        const double ct = cuts[std::clamp ((int) p[cutHz], 0, 4)]; if (ct > 0) { f[0].highpass (ct, 1.0, sr); f[1].highpass (ct * 0.7, 0.55, sr); }
        const double lo = lows[std::clamp ((int) p[lowHz], 0, 3)]; f[2].lowShelf (lo * 1.4, p[low], sr, 0.75); f[3].peak (lo * 4.5, 0.7, -0.12 * p[low], sr);
        f[4].peak (mids[std::clamp ((int) p[midHz], 0, 5)], 0.75 + 0.03 * std::abs (p[mid]), p[mid], sr); f[5].highShelf (9500, p[high], sr, 0.55);
    }
    static float warmth (const Values& p) noexcept { return p[iron] * 0.13f; }
};
struct Discrete
{
    enum { lowHz, low, midHz, mid, highHz, high, lowBell, highBell, level };
    static void design (Filters& f, const Values& p, double sr) noexcept
    {
        static constexpr double lows[] { 50, 100, 200, 300, 400 }, mids[] { 200, 400, 800, 1500, 3000, 5000 }, highs[] { 2500, 5000, 7000, 10000, 12500 };
        const auto q = [] (float db) { return 0.55 + 0.12 * std::abs (db); };       // cuanto más se mueve, más estrecha
        const double lo = lows[std::clamp ((int) p[lowHz], 0, 4)], hi = highs[std::clamp ((int) p[highHz], 0, 4)];
        if (p[lowBell] > 0.5f) f[0].peak (lo, q (p[low]), p[low], sr); else f[0].lowShelf (lo * 1.3, p[low], sr, 0.8);
        f[1].peak (mids[std::clamp ((int) p[midHz], 0, 5)], q (p[mid]), p[mid], sr);
        if (p[highBell] > 0.5f) f[2].peak (hi, q (p[high]), p[high], sr); else f[2].highShelf (hi * 0.8, p[high], sr, 0.8);
    }
    static float warmth (const Values&) noexcept { return 0; }
};
} // namespace

std::vector<BlockType> eqBlocks()
{
    const auto fader = [] (const char* id, const char* name, float most) { return ParamInfo { id, name, -most, most, 0, Unit::dB }; };
    return {
        withModels ({ "eq", "Ecualizador paramétrico", "EQ", "Cuatro bandas y dos cortes. Arrastra los puntos sobre la curva.", Group::tone, FileKind::none,
          { { "corte_bajo", "Corte bajo", 20, 500, 20, Unit::hz, 90 }, { "f1", "Frec. graves", 40, 500, 110, Unit::hz, 130 }, { "g1", "Graves", -15, 15, 0, Unit::dB },
            { "f2", "Frec. medios 1", 100, 3000, 450, Unit::hz, 550 }, { "g2", "Medios 1", -15, 15, 0, Unit::dB }, { "q2", "Ancho 1", 0.3f, 6, 1, Unit::ratio, 1.2f },
            { "f3", "Frec. medios 2", 400, 8000, 1800, Unit::hz, 1800 }, { "g3", "Medios 2", -15, 15, 0, Unit::dB }, { "q3", "Ancho 2", 0.3f, 6, 1, Unit::ratio, 1.2f },
            { "f4", "Frec. agudos", 1500, 12000, 4500, Unit::hz, 4500 }, { "g4", "Agudos", -15, 15, 0, Unit::dB }, { "corte_alto", "Corte alto", 2000, 20000, 20000, Unit::hz, 8000 },
            { "nivel", "Nivel", -15, 15, 0, Unit::dB } }, maker<Equaliser>() },
          { { "Paramétrico", "Solid State Logic", "SL 4000 E", "El de consola: preciso y sin color." } }),
        withModels ({ "eq7", "Gráfico de 7 bandas", "EQ 7", "Deslizadores para dar forma o empujar solos.", Group::tone, FileKind::none,
          { fader ("b1", "100", 15), fader ("b2", "200", 15), fader ("b3", "400", 15), fader ("b4", "800", 15), fader ("b5", "1.6k", 15), fader ("b6", "3.2k", 15), fader ("b7", "6.4k", 15), fader ("nivel", "Nivel", 15) }, maker<FixedEq<Seven>>() },
          { { "Gráfico de 7 bandas", "BOSS", "GE-7", "El de pedal más usado.", 0xffb9bdc2, 0xffd7e6f5 } }),
        withModels ({ "eq10", "Gráfico de 10 bandas", "EQ 10", "Una banda por octava, de 31 Hz a 16 kHz.", Group::tone, FileKind::none,
          { fader ("b1", "31", 12), fader ("b2", "62", 12), fader ("b3", "125", 12), fader ("b4", "250", 12), fader ("b5", "500", 12), fader ("b6", "1k", 12), fader ("b7", "2k", 12), fader ("b8", "4k", 12), fader ("b9", "8k", 12), fader ("b10", "16k", 12), fader ("nivel", "Nivel", 12) }, maker<FixedEq<Ten>>() },
          { { "Gráfico de 10 bandas", "MXR", "M108S Ten Band EQ", "Para corregir con detalle.", 0xff8f959c, 0xff9fd0ff } }),
        withModels ({ "eq5", "Gráfico de 5 bandas", "EQ 5", "La famosa «V» de los amplis de metal. Ponlo después del amplificador.", Group::tone, FileKind::none,
          { fader ("b1", "80", 12), fader ("b2", "240", 12), fader ("b3", "750", 12), fader ("b4", "2.2k", 12), fader ("b5", "6.6k", 12), fader ("nivel", "Nivel", 12) }, maker<FixedEq<Five>>() },
          { { "Gráfico de 5 bandas", "Mesa/Boogie", "Mark Series 5-Band", "Baja 750 y sube los extremos.", 0xff4a4036, 0xffffb27a } }),
        withModels ({ "eqpultec", "Ecualizador pasivo", "Pasivo", "Curvas anchas con válvulas. Subir y bajar los graves a la vez da golpe sin barro.", Group::tone, FileKind::none,
          { { "grave_frec", "Frec. graves", 0, 3, 3, Unit::choice, 0, { "20 Hz", "30 Hz", "60 Hz", "100 Hz" } }, { "grave_sube", "Graves +", 0, 10, 0 }, { "grave_baja", "Graves −", 0, 10, 0 },
            { "agudo_frec", "Frec. agudos", 0, 5, 1, Unit::choice, 0, { "3 kHz", "4 kHz", "5 kHz", "8 kHz", "10 kHz", "12 kHz" } }, { "agudo_sube", "Agudos +", 0, 10, 0 }, { "ancho", "Ancho", 0, 10, 5 },
            { "corte_frec", "Frec. corte", 0, 2, 1, Unit::choice, 0, { "5 kHz", "10 kHz", "20 kHz" } }, { "corte", "Agudos −", 0, 10, 0 }, { "nivel", "Nivel", -15, 15, 0, Unit::dB }, { "valvulas", "Válvulas", 0, 10, 2 } }, maker<FixedEq<Passive>>() },
          { { "Ecualizador pasivo", "Pultec", "EQP-1A", "El de mastering con válvulas.", 0xff2f4a78, 0xff9fc4ff } }),
        withModels ({ "eqconsola", "Ecualizador de consola", "Consola", "Graves gordos, medios con carácter y aire arriba.", Group::tone, FileKind::none,
          { { "corte_bajo", "Corte bajo", 0, 4, 0, Unit::choice, 0, { "No", "50 Hz", "80 Hz", "160 Hz", "300 Hz" } }, { "grave_frec", "Frec. graves", 0, 3, 2, Unit::choice, 0, { "35 Hz", "60 Hz", "110 Hz", "220 Hz" } }, { "graves", "Graves", -16, 16, 0, Unit::dB },
            { "medio_frec", "Frec. medios", 0, 5, 2, Unit::choice, 0, { "360 Hz", "700 Hz", "1.6 kHz", "3.2 kHz", "4.8 kHz", "7.2 kHz" } }, { "medios", "Medios", -18, 18, 0, Unit::dB }, { "agudos", "Agudos", -16, 16, 0, Unit::dB },
            { "hierro", "Transformador", 0, 10, 2 }, { "nivel", "Nivel", -15, 15, 0, Unit::dB } }, maker<FixedEq<Console>>() },
          { { "Ecualizador de consola", "Neve", "1073", "Cálido: engorda sin embarrar.", 0xff4a5c78, 0xffff9a8a } }),
        withModels ({ "eqapi", "Ecualizador de pegada", "Pegada", "Tres bandas que se estrechan al exagerarlas. Rápido y agresivo.", Group::tone, FileKind::none,
          { { "grave_frec", "Frec. graves", 0, 4, 1, Unit::choice, 0, { "50 Hz", "100 Hz", "200 Hz", "300 Hz", "400 Hz" } }, fader ("graves", "Graves", 12),
            { "medio_frec", "Frec. medios", 0, 5, 3, Unit::choice, 0, { "200 Hz", "400 Hz", "800 Hz", "1.5 kHz", "3 kHz", "5 kHz" } }, fader ("medios", "Medios", 12),
            { "agudo_frec", "Frec. agudos", 0, 4, 1, Unit::choice, 0, { "2.5 kHz", "5 kHz", "7 kHz", "10 kHz", "12.5 kHz" } }, fader ("agudos", "Agudos", 12),
            { "grave_campana", "Campana graves", 0, 1, 0, Unit::toggle }, { "agudo_campana", "Campana agudos", 0, 1, 0, Unit::toggle }, { "nivel", "Nivel", -15, 15, 0, Unit::dB } }, maker<FixedEq<Discrete>>() },
          { { "Ecualizador de pegada", "API", "550A", "El de las guitarras que cortan la mezcla.", 0xff2b2e33, 0xff8fc0ff } }),
    };
}
} // namespace gsc
