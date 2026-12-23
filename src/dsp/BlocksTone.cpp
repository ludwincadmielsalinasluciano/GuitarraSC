#include "Blocks.h"

namespace gsc
{
namespace
{
class Compressor final : public Block
{
public:
    using Block::Block;
private:
    enum { pThreshold, pRatio, pAttack, pRelease, pLevel, pMix };
    void doPrepare() override {}
    void doReset() noexcept override { env.reset(); gr = 0; level.snap (dbToGain (v[pLevel])); mix.snap (v[pMix] * 0.01f); }
    void update() noexcept override { env.set (v[pAttack], v[pRelease], sr); }
    void process (Signal& s) noexcept override
    {
        const float slope = 1.0f - 1.0f / v[pRatio], knee = 8.0f, thr = v[pThreshold];
        const float m0 = mix.current, m1 = v[pMix] * 0.01f, mStep = (m1 - m0) / (float) s.n; mix.snap (m1);
        float most = 0.0f;
        level.run (dbToGain (v[pLevel]), s.n, [&] (int i, float g)
        {
            const float x = s.stereo ? std::max (std::abs (s.L[i]), std::abs (s.R[i])) : std::abs (s.L[i]);
            const float over = gainToDb (x) - thr;
            const float want = over <= -knee / 2 ? 0.0f : over >= knee / 2 ? slope * over : slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);
            gr = env (want);
            most = std::max (most, gr);
            const float c = dbToGain (-gr) * g, m = m0 + mStep * (float) (i + 1);
            const float total = lerp (1.0f, c, m);
            s.L[i] *= total; s.R[i] *= total;
        });
        aux.store (most, std::memory_order_relaxed);
    }
    Envelope env; float gr = 0; Ramp level, mix;
};

// ---------------------------------------------------------------------------------------------
class Volume final : public Block
{
public:
    using Block::Block;
private:
    enum { pPosition, pMin, pSwell, pCurve };
    float target() const noexcept
    {
        const float t = v[pPosition] * 0.01f, low = v[pMin] <= -59.5f ? 0.0f : dbToGain (v[pMin]);
        static constexpr float shape[] { 2.2f, 1.0f, 4.0f, 0.55f };
        return low + (1.0f - low) * std::pow (t, shape[(size_t) std::clamp ((int) v[pCurve], 0, 3)]);
    }
    void doPrepare() override {}
    void doReset() noexcept override { gain.snap (target()); env.reset(); swell = v[pSwell] < 1.0f ? 1.0f : 0.0f; }
    void update() noexcept override { env.set (1.5, 70, sr); }
    void process (Signal& s) noexcept override
    {
        const bool automatic = v[pSwell] >= 1.0f;
        const float rise = automatic ? 1.0f / (v[pSwell] * 0.001f * (float) sr) : 1.0f / (0.01f * (float) sr), fall = 1.0f / (0.03f * (float) sr);
        gain.run (target(), s.n, [&] (int i, float g)
        {
            const float e = env (std::max (std::abs (s.L[i]), std::abs (s.R[i])));
            if (e > 0.012f) open = true; else if (e < 0.006f) open = false;
            swell = std::clamp (swell + (! automatic || open ? rise : -fall), 0.0f, 1.0f);
            const float k = g * swell * swell * (3.0f - 2.0f * swell);
            s.L[i] *= k; s.R[i] *= k;
        });
    }
    Ramp gain; Envelope env; float swell = 1.0f; bool open = false;
};

// ---------------------------------------------------------------------------------------------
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
class Wah final : public Block
{
public:
    using Block::Block;
private:
    enum { pMode, pPosition, pSense, pResonance, pMix };
    void doPrepare() override {}
    void doReset() noexcept override { f.reset(); env.reset(); pos = v[pPosition] * 0.01f; }
    void update() noexcept override { env.set (6, 160, sr); }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        const float q = lerp (1.6f, 7.0f, v[pResonance] * 0.1f), sense = 14.0f * std::pow (v[pSense] * 0.1f, 1.5f), mix = v[pMix] * 0.01f;
        for (int i = 0; i < s.n; ++i)
        {
            const float x = s.L[i], e = env (std::abs (x));
            const float want = clamp01 (v[pPosition] * 0.01f + (v[pMode] > 0.5f ? sense * e : 0.0f));
            pos += 0.01f * (want - pos);
            if ((i & 7) == 0) f.set (330.0f * std::pow (7.0f, pos), q, sr);
            f (x);
            const float y = 1.35f * f.band * f.k * std::sqrt (q) + 0.25f * f.low;
            s.L[i] = lerp (x, y, mix);
        }
        aux.store (pos, std::memory_order_relaxed);
        s.copyLeft();
    }
    Svf f; Envelope env; float pos = 0.5f;
};
} // namespace

std::vector<BlockType> toneBlocks()
{
    return {
        { "compresor", "Compresor", "Comp", "Empareja el ataque y alarga las notas.", Group::dynamics, FileKind::none,
          { { "umbral", "Umbral", -50, 0, -28, Unit::dB }, { "relacion", "Relación", 1, 20, 4, Unit::ratio, 4 }, { "ataque", "Ataque", 0.1f, 100, 8, Unit::ms, 10 },
            { "liberacion", "Liberación", 20, 1000, 180, Unit::ms, 180 }, { "nivel", "Nivel", -12, 24, 5, Unit::dB }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } },
          maker<Compressor>() },
        { "volumen", "Volumen", "Vol", "Pedal de volumen. Con Entrada gradual, cada nota aparece sin ataque.", Group::dynamics, FileKind::none,
          { { "posicion", "Posición", 0, 100, 100, Unit::percent }, { "minimo", "Mínimo", -60, -6, -60, Unit::dB }, { "gradual", "Entrada gradual", 0, 2000, 0, Unit::ms, 400 },
            { "respuesta", "Respuesta del pedal", 0, 3, 0, Unit::choice, 0, { "Natural", "Lineal", "Sube tarde", "Sube pronto" } } },
          maker<Volume>() },
        { "wah", "Wah", "Wah", "Filtro resonante para pedal de expresión o automático según el ataque.", Group::tone, FileKind::none,
          { { "modo", "Modo", 0, 1, 0, Unit::choice, 0, { "Pedal", "Automático" } }, { "posicion", "Posición", 0, 100, 45, Unit::percent },
            { "sensibilidad", "Sensibilidad", 0, 10, 5 }, { "resonancia", "Resonancia", 0, 10, 5 }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } }, maker<Wah>() },
        { "eq", "Ecualizador", "EQ", "Cuatro bandas y dos cortes. Arrastra los puntos sobre la curva.", Group::tone, FileKind::none,
          { { "corte_bajo", "Corte bajo", 20, 500, 20, Unit::hz, 90 }, { "f1", "Frec. graves", 40, 500, 110, Unit::hz, 130 }, { "g1", "Graves", -15, 15, 0, Unit::dB },
            { "f2", "Frec. medios 1", 100, 3000, 450, Unit::hz, 550 }, { "g2", "Medios 1", -15, 15, 0, Unit::dB }, { "q2", "Ancho 1", 0.3f, 6, 1, Unit::ratio, 1.2f },
            { "f3", "Frec. medios 2", 400, 8000, 1800, Unit::hz, 1800 }, { "g3", "Medios 2", -15, 15, 0, Unit::dB }, { "q3", "Ancho 2", 0.3f, 6, 1, Unit::ratio, 1.2f },
            { "f4", "Frec. agudos", 1500, 12000, 4500, Unit::hz, 4500 }, { "g4", "Agudos", -15, 15, 0, Unit::dB }, { "corte_alto", "Corte alto", 2000, 20000, 20000, Unit::hz, 8000 },
            { "nivel", "Nivel", -15, 15, 0, Unit::dB } }, maker<Equaliser>() },
    };
}
} // namespace gsc
