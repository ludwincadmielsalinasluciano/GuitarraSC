#include "Blocks.h"
#include "Shape.h"

namespace gsc
{
namespace
{
// El modelo decide cómo reacciona, no los controles: codo, recuperación, brillo y suciedad de cada aparato.
class Compressor final : public Block
{
public:
    using Block::Block;
private:
    enum { pThreshold, pRatio, pAttack, pRelease, pLevel, pMix, pModel };
    struct Kind { float attack, release, slow, knee, topHz, liftDb, drive, skew; };        // slow: parte de la reducción que tarda mucho en soltarse
    static constexpr std::array<Kind, 6> kinds { { { 1, 1, 0, 8, 0, 0, 0, 0 }, { 0.6f, 1.6f, 0.15f, 5, 5200, 0, 0.55f, 0.06f }, { 1.4f, 0.8f, 0.55f, 20, 11000, 0, 0.40f, 0.10f },
                                                   { 0.05f, 0.45f, 0.10f, 4, 0, 0.8f, 0.75f, 0.02f }, { 0.8f, 1.1f, 0.10f, 9, 0, 0, 0.25f, 0.02f }, { 0.7f, 1.3f, 0.20f, 6, 0, 3.0f, 0.20f, 0.0f } } };
    const Kind& kind() const noexcept { return kinds[(size_t) std::clamp ((int) v[pModel], 0, 5)]; }
    void doPrepare() override {}
    void doReset() noexcept override { env.reset(); slow.reset(); gr = 0; for (auto& f : top) f.reset(); for (auto& f : lift) f.reset(); level.snap (dbToGain (v[pLevel])); mix.snap (v[pMix] * 0.01f); }
    void update() noexcept override
    {
        const auto& k = kind(); env.set (v[pAttack] * k.attack, v[pRelease] * k.release, sr); slow.set (80, 1400, sr); Biquad b;
        if (k.topHz > 0) b.lowpass (k.topHz, 0.6, sr); for (auto& f : top) { f.b0 = b.b0; f.b1 = b.b1; f.b2 = b.b2; f.a1 = b.a1; f.a2 = b.a2; }
        b = {}; if (k.liftDb > 0) b.highShelf (2600, k.liftDb, sr); for (auto& f : lift) { f.b0 = b.b0; f.b1 = b.b1; f.b2 = b.b2; f.a1 = b.a1; f.a2 = b.a2; }
    }
    void process (Signal& s) noexcept override
    {
        const auto& k = kind(); const bool coloured = k.drive > 0; const float still = SoftClip::at (k.skew);
        const float slope = 1.0f - 1.0f / v[pRatio], knee = k.knee, thr = v[pThreshold];
        const float m0 = mix.current, m1 = v[pMix] * 0.01f, mStep = (m1 - m0) / (float) s.n; mix.snap (m1);
        float most = 0.0f;
        level.run (dbToGain (v[pLevel]), s.n, [&] (int i, float g)
        {
            const float x = s.stereo ? std::max (std::abs (s.L[i]), std::abs (s.R[i])) : std::abs (s.L[i]);
            const float over = gainToDb (x) - thr;
            const float want = over <= -knee / 2 ? 0.0f : over >= knee / 2 ? slope * over : slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);
            gr = env (want); if (k.slow > 0) gr = std::max (gr, k.slow * slow (want));
            most = std::max (most, gr);
            const float c = dbToGain (-gr), m = m0 + mStep * (float) (i + 1);
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& io = ch == 0 ? s.L[i] : s.R[i]; float y = io * c;
                if (coloured) y = lift[ch] (top[ch] ((SoftClip::at (y * k.drive + k.skew) - still) / k.drive));
                io = lerp (io, y * g, m);
            }
        });
        aux.store (most, std::memory_order_relaxed);
    }
    Envelope env, slow; float gr = 0; std::array<Biquad, 2> top, lift; Ramp level, mix;
};

// ---------------------------------------------------------------------------------------------
class Gate final : public Block
{
public:
    using Block::Block;
private:
    enum { pThreshold, pRange, pHold, pRelease, pModel };
    void doPrepare() override {}
    void doReset() noexcept override { quick.reset(); steady.reset(); gain = 0; held = 0; open = false; }
    void update() noexcept override { quick.set (0.4, 12, sr); steady.set (2, 130, sr); rise = Envelope::coef (0.7, sr); fall = Envelope::coef (v[pRelease], sr); }
    void process (Signal& s) noexcept override
    {
        const bool follows = v[pModel] > 0.5f; const float thr = dbToGain (v[pThreshold]), shut = v[pRange] <= -89.5f ? 0.0f : dbToGain (v[pRange]); const int hold = (int) (v[pHold] * 0.001f * (float) sr);
        for (int i = 0; i < s.n; ++i)
        {
            const float x = std::max (std::abs (s.L[i]), std::abs (s.R[i])), a = quick (x), b = steady (x); float want, down = fall;
            if (follows)
            {
                // Expansor que imita la caída de la nota: si se apaga de golpe cierra ya; si se va muriendo, la acompaña.
                const float e = std::max (a, 0.55f * b), r = std::min (1.0f, e / thr); want = std::max (shut, r * r * r); if (a < 0.12f * b) down = std::min (1.0f, fall * 6.0f);
            }
            else
            {
                if (a > thr) { open = true; held = hold; } else if (a < thr * 0.6f) { if (held > 0) --held; else open = false; }
                want = open ? 1.0f : shut;
            }
            gain += (want > gain ? rise : down) * (want - gain); s.L[i] *= gain; s.R[i] *= gain;
        }
        aux.store (gain, std::memory_order_relaxed);
    }
    Envelope quick, steady; float gain = 0, rise = 1, fall = 1; int held = 0; bool open = false;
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
class Wah final : public Block
{
public:
    using Block::Block;
private:
    enum { pMode, pPosition, pSense, pResonance, pMix, pModel };
    // Desde dónde y cuántas veces sube el filtro, afilado, graves que deja pasar, dureza de la bobina y nivel.
    struct Kind { float from, span, sharp, low, drive, level; };
    static constexpr std::array<Kind, 5> kinds { { { 350, 6.4f, 1.00f, 0.25f, 0.9f, 1.35f }, { 440, 4.6f, 0.80f, 0.18f, 1.2f, 1.45f }, { 300, 8.5f, 1.30f, 0.12f, 0.6f, 1.25f }, { 180, 13.0f, 0.75f, 0.70f, 0.4f, 1.15f }, { 170, 8.0f, 0.70f, 0.95f, 0.6f, 1.00f } } };
    void doPrepare() override {}
    void doReset() noexcept override { f.reset(); env.reset(); pos = v[pPosition] * 0.01f; tick = 0; }
    void update() noexcept override { env.set (6, 160, sr); }
    void process (Signal& s) noexcept override
    {
        s.toMono(); const auto& k = kinds[(size_t) std::clamp ((int) v[pModel], 0, 4)];
        const float q = lerp (1.6f, 7.0f, v[pResonance] * 0.1f) * k.sharp, sense = 14.0f * std::pow (v[pSense] * 0.1f, 1.5f), mix = v[pMix] * 0.01f, span = std::log2 (k.span), makeup = k.level * std::sqrt (q) / k.drive;
        for (int i = 0; i < s.n; ++i)
        {
            const float x = s.L[i], e = env (std::abs (x));
            const float want = clamp01 (v[pPosition] * 0.01f + (v[pMode] > 0.5f ? sense * e : 0.0f));
            pos += 0.01f * (want - pos);
            // En el pedal real la campana se estrecha al bajar la punta y se abre al subirla.
            if ((tick++ & 7) == 0) f.set (k.from * std::exp2 (span * pos), q * (1.2f - 0.4f * pos), sr);
            f (x);
            const float y = makeup * SoftClip::at (f.band * f.k * k.drive) + k.low * f.low;
            s.L[i] = lerp (x, y, mix);
        }
        aux.store (pos, std::memory_order_relaxed);
        s.copyLeft();
    }
    Svf f; Envelope env; float pos = 0.5f; unsigned tick = 0;
};
} // namespace

std::vector<BlockType> toneBlocks()
{
    return {
        withModels ({ "compresor", "Compresor", "Comp", "Empareja el ataque y alarga las notas.", Group::dynamics, FileKind::none,
          { { "umbral", "Umbral", -50, 0, -28, Unit::dB }, { "relacion", "Relación", 1, 20, 4, Unit::ratio, 4 }, { "ataque", "Ataque", 0.1f, 100, 8, Unit::ms, 10 },
            { "liberacion", "Liberación", 20, 1000, 180, Unit::ms, 180 }, { "nivel", "Nivel", -12, 24, 5, Unit::dB }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } },
          maker<Compressor>() },
          { { "Estudio", "dbx", "160", "Exacto y transparente.", 0xff4a4f57, 0xffd7dde6 },
            { "Rojo", "MXR", "Dyna Comp", "Chasquido y agudos redondos: funk y country.", 0xffa3303a, 0xffff9aa5 },
            { "Óptico", "Teletronix", "LA-2A", "Una luz y válvulas: aprieta con dulzura y suelta despacio.", 0xff9aa1a8, 0xffffe0a8 },
            { "Destello", "UREI", "1176LN", "Ataque instantáneo y algo de filo.", 0xff24272c, 0xff9fd8ff },
            { "Cuatro perillas", "Keeley", "Compressor", "Como el rojo, sin perder brillo.", 0xff5d6fa8, 0xffc8d4ff },
            { "Sostén", "BOSS", "CS-3", "Alarga la nota y aviva los agudos.", 0xff3f73a8, 0xffa0d4ff } }),
        withModels ({ "puerta", "Puerta de ruido", "Puerta", "Calla el zumbido cuando no tocas. Ponla después de la distorsión.", Group::dynamics, FileKind::none,
          { { "umbral", "Umbral", -80, -20, -55, Unit::dB }, { "reduccion", "Reducción", -90, -6, -90, Unit::dB }, { "espera", "Espera", 0, 500, 60, Unit::ms, 80 }, { "liberacion", "Liberación", 5, 1000, 120, Unit::ms, 120 } }, maker<Gate>() },
          { { "Silencio", "BOSS", "NS-2", "Abre y cierra con un umbral claro.", 0xff7b858f, 0xffd7e6f5 },
            { "Diezmador", "ISP Technologies", "Decimator II", "Acompaña la caída de la nota sin cortarla.", 0xff33373d, 0xffa8c4ff } }),
        withModels ({ "volumen", "Volumen", "Vol", "Pedal de volumen. Con Entrada gradual, cada nota aparece sin ataque.", Group::dynamics, FileKind::none,
          { { "posicion", "Posición", 0, 100, 100, Unit::percent }, { "minimo", "Mínimo", -60, -6, -60, Unit::dB }, { "gradual", "Entrada gradual", 0, 2000, 0, Unit::ms, 400 },
            { "respuesta", "Respuesta del pedal", 0, 3, 0, Unit::choice, 0, { "Natural", "Lineal", "Sube tarde", "Sube pronto" } } },
          maker<Volume>() },
          { { "Volumen", "Ernie Ball", "VP Jr", "La entrada gradual viene del BOSS SG-1 Slow Gear." } }),
        withModels ({ "wah", "Wah", "Wah", "Filtro resonante para pedal de expresión o automático según el ataque.", Group::tone, FileKind::none,
          { { "modo", "Modo", 0, 1, 0, Unit::choice, 0, { "Pedal", "Automático" } }, { "posicion", "Posición", 0, 100, 45, Unit::percent },
            { "sensibilidad", "Sensibilidad", 0, 10, 5 }, { "resonancia", "Resonancia", 0, 10, 5 }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } }, maker<Wah>() },
          { { "Llorón", "Dunlop", "Cry Baby GCB95", "El de siempre, afilado.", 0xff2f3238, 0xffff8a7a },
            { "Abuelo", "Vox", "V847", "Recorrido corto y voz de los sesenta.", 0xff8a8f95, 0xffffc890 },
            { "Jinete", "Morley", "Bad Horsie", "Recorrido largo y muy resonante.", 0xff3a4046, 0xffc0a0ff },
            { "Tritón", "Mu-Tron", "III", "Filtro de funk: úsalo en Automático.", 0xff4a5563, 0xff9affd0 },
            { "Grave", "Dunlop", "Cry Baby 105Q", "Conserva los graves: para bajo.", 0xffd8dade, 0xff9fd0ff } }),
    };
}
} // namespace gsc
