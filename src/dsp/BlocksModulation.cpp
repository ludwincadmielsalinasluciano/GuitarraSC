#include "Blocks.h"
#include "Shape.h"

namespace gsc
{
namespace
{
// Triángulo con las puntas redondeadas: lo que entregan de verdad los osciladores de los pedales.
inline float triangle (const Lfo& l, double offset = 0) noexcept
{
    double p = l.phase + offset; p -= std::floor (p); const double t = p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4;
    return (float) (1.12 * t / (1 + 0.12 * std::pow (std::abs (t), 8.0)));
}
inline void keep (Biquad& f, const Biquad& to) noexcept { f.b0 = to.b0; f.b1 = to.b1; f.b2 = to.b2; f.a1 = to.a1; f.a2 = to.a2; }

// ---------------------------------------------------------------------------------------------
class Chorus final : public Block
{
public:
    using Block::Block;
private:
    enum { pRate, pDepth, pWidth, pMix, pModel };
    enum { ce2, ce1, dimension, clone, triple };
    struct Kind { float base, depth, top, drive, wet; };
    static constexpr std::array<Kind, 5> kinds { { { 4.6f, 0.17f, 6200, 0.5f, 1.0f }, { 6.2f, 0.25f, 5000, 1.1f, 1.0f }, { 5.4f, 0.10f, 7200, 0.3f, 0.9f }, { 10.5f, 0.42f, 4200, 0.6f, 1.0f }, { 8.0f, 0.13f, 7500, 0.2f, 0.62f } } };
    const Kind& kind() const noexcept { return kinds[(size_t) std::clamp ((int) v[pModel], 0, 4)]; }
    float warmUpMs() const noexcept override { return 26.0f; }
    void doPrepare() override { line.prepare ((int) (sr * 0.05)); }
    void doReset() noexcept override { line.reset(); for (auto& f : top) f.reset(); low.reset(); lfo.phase = quick.phase = 0; }
    void update() noexcept override { lfo.set (v[pRate], sr); quick.set (v[pRate] * 7.3, sr); Biquad b; b.lowpass (kind().top, 0.62, sr); for (auto& f : top) keep (f, b); low.set (55, sr); }
    void process (Signal& s) noexcept override
    {
        const int model = std::clamp ((int) v[pModel], 0, 4); const auto& k = kind();
        const float ms = (float) sr * 0.001f, base = k.base * ms, depth = v[pDepth] * k.depth * ms, width = v[pWidth] * 0.01f, mix = v[pMix] * 0.01f;
        const float dry = std::cos (mix * 0.5f * (float) kPi * 0.8f), wet = std::sin (mix * 0.5f * (float) kPi) * 0.85f * k.wet;
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance(); quick.advance();
            const float in = s.stereo ? 0.5f * (s.L[i] + s.R[i]) : s.L[i];
            line.push (SoftClip::at (low.hp (in) * k.drive) / k.drive);         // las cubetas no conservan los graves ni aguantan mucho nivel
            const auto tap = [&] (float swing) { return line.read (base + depth * (1.0f + swing)); };
            float a, b;
            switch (model)
            {
                case ce1:       a = tap (lfo.sine()); b = tap (lfo.sine (0.5 * width)); break;
                case dimension: { const float p = tap (triangle (lfo)), q = tap (-triangle (lfo)); a = p - 0.45f * width * q; b = q - 0.45f * width * p; break; }
                case clone:     a = tap (triangle (lfo)); b = tap (triangle (lfo, 0.22 * width)); break;
                case triple:
                {
                    const auto voice = [&] (double at) { return tap (0.85f * lfo.sine (at) + 0.15f * quick.sine (at)); };
                    const float l = voice (0), c = voice (0.3333), r = voice (0.6667); a = l * (0.5f + 0.5f * width) + c + r * (0.5f - 0.5f * width); b = r * (0.5f + 0.5f * width) + c + l * (0.5f - 0.5f * width); break;
                }
                default:        a = tap (triangle (lfo)); b = tap (triangle (lfo, 0.25 * width)); break;
            }
            s.L[i] = dry * s.L[i] + wet * top[0] (a); s.R[i] = dry * s.R[i] + wet * top[1] (b);
        }
        s.stereo = true;
    }
    DelayLine line; Lfo lfo, quick; std::array<Biquad, 2> top; OnePole low;
};

// ---------------------------------------------------------------------------------------------
class Vibrato final : public Block
{
public:
    using Block::Block;
private:
    enum { pRate, pDepth, pRise, pModel };
    float warmUpMs() const noexcept override { return 12.0f; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * 0.03)); }
    void doReset() noexcept override { for (auto& l : line) l.reset(); for (auto& f : top) f.reset(); lfo.phase = 0; amount = v[pRise] < 1 ? 1.0f : 0.0f; }
    void update() noexcept override { lfo.set (v[pRate], sr); Biquad b; b.lowpass (v[pModel] > 0.5f ? 9000 : 6500, 0.62, sr); for (auto& f : top) keep (f, b); }
    void process (Signal& s) noexcept override
    {
        const bool wide = v[pModel] > 0.5f; const float ms = (float) sr * 0.001f;
        // El mismo giro de afinación a cualquier velocidad: el recorrido se acorta al acelerar.
        const float reach = std::min (3.2f, 0.62f * v[pDepth] / std::max (v[pRate], 0.5f)) * ms, rise = v[pRise] < 1 ? 1.0f : 1.0f / (v[pRise] * 0.001f * (float) sr);
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance(); amount = std::min (1.0f, amount + rise);
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i]; line[ch].push (x); const float swing = wide ? lfo.sine (0.5 * (double) ch) : triangle (lfo);
                x = top[ch] (line[ch].read (4.0f * ms + amount * reach * swing)) * (wide ? 1.0f - 0.022f * v[pDepth] * amount * (1.0f + lfo.sine (0.5 * (double) ch + 0.25)) : 1.0f);
            }
        }
        s.stereo = s.stereo || wide;
    }
    std::array<DelayLine, 2> line; std::array<Biquad, 2> top; Lfo lfo; float amount = 1;
};

// ---------------------------------------------------------------------------------------------
class Flanger final : public Block
{
public:
    using Block::Block;
private:
    enum { pRate, pDepth, pManual, pFeedback, pMix, pModel };
    // Octavas que barre hacia cada lado, signo de la realimentación, agudos de las cubetas y cuánto suma el efecto.
    struct Kind { float octaves, feedback, top, wet; };
    static constexpr std::array<Kind, 4> kinds { { { 1.35f, 0.0088f, 7000, 1.0f }, { 1.9f, 0.0066f, 8500, 0.95f }, { 2.4f, -0.0092f, 9500, -1.0f }, { 1.6f, 0.0094f, 7800, 1.0f } } };
    float warmUpMs() const noexcept override { return 18.0f; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * 0.05)); }
    void doReset() noexcept override { for (auto& l : line) l.reset(); for (auto& f : top) f.reset(); last = {}; lfo.phase = 0; }
    void update() noexcept override { lfo.set (v[pRate], sr); Biquad b; b.lowpass (kinds[(size_t) std::clamp ((int) v[pModel], 0, 3)].top, 0.6, sr); for (auto& f : top) keep (f, b); }
    void process (Signal& s) noexcept override
    {
        const auto& k = kinds[(size_t) std::clamp ((int) v[pModel], 0, 3)];
        const float ms = (float) sr * 0.001f, centre = v[pManual] * ms, reach = v[pDepth] * 0.1f * k.octaves, fb = v[pFeedback] * k.feedback, mix = v[pMix] * 0.01f;
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i];
                line[ch].push (SoftClip::at (0.8f * (x + last[ch] * fb)) * 1.25f);
                const float d = std::clamp (centre * std::exp2 (reach * triangle (lfo, 0.2 * (double) ch)), 2.0f, 0.045f * (float) sr);      // el reloj del chip barre en octavas, no en milisegundos
                last[ch] = top[ch] (line[ch].read (d));
                x = x * (1.0f - mix * 0.28f) + last[ch] * mix * 0.72f * k.wet;
            }
        }
        s.stereo = true;
    }
    std::array<DelayLine, 2> line; std::array<Biquad, 2> top; std::array<float, 2> last {}; Lfo lfo;
};

// ---------------------------------------------------------------------------------------------
class Phaser final : public Block
{
public:
    using Block::Block;
private:
    enum { pStages, pRate, pDepth, pFeedback, pMix, pModel };
    enum { ninety, stone, vibe, biphase };
    void doPrepare() override {}
    void doReset() noexcept override { z = {}; last = {}; coef = {}; lfo.phase = 0; tick = 0; lamp = { 0.5f, 0.5f }; }
    void update() noexcept override { lfo.set (v[pRate], sr); }
    void process (Signal& s) noexcept override
    {
        const int model = std::clamp ((int) v[pModel], 0, 3), stages = model == vibe ? 4 : 4 + 2 * (int) v[pStages];
        const float depth = v[pDepth] * 0.1f, fb = v[pFeedback] * (model == vibe ? 0.0045f : 0.0085f), mix = v[pMix] * 0.005f;
        // El Uni-Vibe usa cuatro condensadores muy distintos: por eso late en vez de barrer.
        static constexpr std::array<float, 8> even { 1, 1, 1, 1, 1, 1, 1, 1 }, vibeSpread { 0.34f, 0.055f, 9.0f, 1.1f, 1, 1, 1, 1 }, pairs { 0.62f, 0.62f, 1.5f, 1.5f, 0.62f, 1.5f, 0.62f, 1.5f };
        const auto& spread = model == vibe ? vibeSpread : model == biphase ? pairs : even;
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            const bool fresh = (tick++ & 7) == 0;
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i];
                if (fresh)
                {
                    const double side = (model == biphase ? 0.5 : model == vibe ? 0.0 : 0.12) * (double) ch; float f;
                    if (model == vibe)
                    {
                        // Una bombilla que se enciende deprisa y se enfría despacio frente a cuatro células.
                        const float want = std::pow (0.5f + 0.5f * lfo.sine (side), 1.6f), pace = want > lamp[ch] ? 0.022f : 0.010f; lamp[ch] += pace * (want - lamp[ch]) * (48000.0f / (float) sr);
                        f = 420.0f * std::exp2 (2.6f * depth * (2.0f * lamp[ch] - 0.8f));
                    }
                    else f = (model == stone ? 640.0f : 560.0f) * std::exp2 ((model == stone ? 2.2f : 1.9f) * depth * (model == stone ? triangle (lfo, side) : lfo.sine (side)));
                    for (size_t st = 0; st < (size_t) stages; ++st) { const float t = std::tan ((float) kPi * std::min (f * spread[st], 0.45f * (float) sr) / (float) sr); coef[ch][st] = (t - 1.0f) / (t + 1.0f); }
                }
                float y = x + fastTanh (last[ch] * fb);
                for (size_t st = 0; st < (size_t) stages; ++st)
                {
                    float& m = z[ch][st];
                    const float o = coef[ch][st] * y + m;
                    m = y - coef[ch][st] * o; y = o;
                    if (model != stone) { const float c = std::clamp (y, -2.0f, 2.0f); y -= 0.02f * c * c * c; }                 // los transistores de cada etapa aportan un poco
                }
                last[ch] = std::clamp (y, -4.0f, 4.0f); y = last[ch];
                x = (x * (1.0f - mix) + y * mix) * (1.0f + 0.35f * mix);
                if (model == vibe) x *= 1.0f + 0.22f * depth * (lamp[ch] - 0.5f);
            }
        }
        s.stereo = true;
    }
    std::array<std::array<float, 8>, 2> z {}, coef {}; std::array<float, 2> last {}, lamp { 0.5f, 0.5f }; Lfo lfo; unsigned tick = 0;
};

// ---------------------------------------------------------------------------------------------
class Tremolo final : public Block
{
public:
    using Block::Block;
private:
    enum { pShape, pRate, pDepth, pSpread, pSync };
    enum { smooth, square, harmonic, optical, bias };
    void doPrepare() override {}
    void doReset() noexcept override { split[0].reset(); split[1].reset(); lfo.phase = 0; sm = { 1, 1 }; }
    void update() noexcept override { for (auto& f : split) f.set (750, sr); }
    void process (Signal& s) noexcept override
    {
        const int shape = (int) v[pShape]; const float depth = v[pDepth] * 0.01f; const double spread = v[pSpread] / 360.0;
        const auto pace = [this] (float ms) { return 1.0f - std::exp (-1000.0f / (ms * (float) sr)); };
        const float down = pace (shape == optical ? 4.0f : 1.8f), up = pace (shape == optical ? 26.0f : 1.8f);       // la célula se ilumina de golpe y se recupera despacio
        const float beat = delayFigureMs ((int) v[pSync], shared != nullptr ? shared->bpm.load (std::memory_order_relaxed) : 120.0f);
        lfo.set (beat > 0.0f ? 1000.0f / beat : v[pRate], sr);
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i];
                const float sine = lfo.sine (ch == 0 ? 0.0 : spread);
                if (shape == harmonic)
                {
                    const float low = split[ch].lp (x), high = x - low;
                    x = low * (1.0f - depth * (0.5f + 0.5f * sine)) + high * (1.0f - depth * (0.5f - 0.5f * sine));
                    continue;
                }
                const float raw = shape == square ? (sine > 0 ? 1.0f : 0.0f) : shape == optical ? (sine > 0.25f ? 1.0f : 0.0f) : 0.5f + 0.5f * sine;
                sm[ch] += (raw > sm[ch] ? down : up) * (raw - sm[ch]);
                const float cut = depth * sm[ch];
                if (shape == bias) { const float hot = 1.0f + 1.6f * cut; x = SoftClip::at (x * hot) / hot * (1.0f - cut * (0.92f + 0.08f * std::abs (x))); }      // al bajar la corriente, las válvulas también ensucian
                else x *= 1.0f - cut;
            }
        }
        s.stereo = s.stereo || spread > 0.001;
    }
    std::array<OnePole, 2> split; std::array<float, 2> sm { 1, 1 }; Lfo lfo;
};

// ---------------------------------------------------------------------------------------------
// Altavoz giratorio: trompeta y tambor giran por separado frente a dos micrófonos. Al cambiar de velocidad tardan en alcanzarla.
class Rotary final : public Block
{
public:
    using Block::Block;
private:
    enum { pSpeed, pInertia, pBalance, pDepth, pDrive, pMix, pModel };
    static constexpr float skew = 0.12f;
    float warmUpMs() const noexcept override { return 5.0f; }
    static float hornHz (int s) noexcept { return std::array<float, 3> { 0.0f, 0.8f, 6.7f }[(size_t) std::clamp (s, 0, 2)]; }
    static float drumHz (int s) noexcept { return std::array<float, 3> { 0.0f, 0.65f, 5.6f }[(size_t) std::clamp (s, 0, 2)]; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * 0.012)); }
    void doReset() noexcept override
    {
        for (auto& l : line) l.reset(); for (auto& f : low) f.reset(); for (auto& f : high) f.reset(); for (auto& f : shade) f.reset(); body.reset(); clip.reset(); clip (skew);
        horn.phase = 0; drum.phase = 0.25; hornNow = hornHz ((int) v[pSpeed]); drumNow = drumHz ((int) v[pSpeed]);
    }
    void update() noexcept override
    {
        const bool single = v[pModel] > 0.5f; Biquad b; b.lowpass (single ? 4200 : 800, 0.7071, sr); for (auto& f : low) keep (f, b); b.highpass (800, 0.7071, sr); for (auto& f : high) keep (f, b);
        b.peak (single ? 1900 : 2600, 1.0, 3.0, sr); keep (body, b); for (auto& f : shade) f.set (1500, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        const bool single = v[pModel] > 0.5f;           // el Vibratone solo tiene tambor delante de un altavoz de guitarra
        const int speed = (int) v[pSpeed]; const float slow = 0.25f + 0.35f * v[pInertia], ms = (float) sr * 0.001f, depth = v[pDepth] * 0.1f, mix = v[pMix] * 0.01f;
        const float a = 1.0f - std::exp (-(float) s.n / (slow * 0.35f * (float) sr)), b = 1.0f - std::exp (-(float) s.n / (slow * (float) sr));
        hornNow += a * (hornHz (speed) - hornNow); drumNow += b * (drumHz (speed) - drumNow); horn.set (hornNow, sr); drum.set (drumNow, sr);
        const float up = single ? 0.0f : std::min (1.0f, v[pBalance] * 0.02f), down = single ? 1.0f : std::min (1.0f, 2.0f - v[pBalance] * 0.02f), drive = 1.0f + v[pDrive] * 0.7f, trim = 1.0f / std::sqrt (drive);
        for (int i = 0; i < s.n; ++i)
        {
            horn.advance(); drum.advance(); const float x = s.L[i], hot = drive > 1.001f ? (clip (x * drive + skew) - SoftClip::at (skew)) * trim : x;
            line[0].push (body (high[1] (high[0] (hot)))); line[1].push (low[1] (low[0] (hot)));
            const auto mic = [&] (double at, size_t side)
            {
                const float h = horn.sine (at), d = drum.sine (at);         // 1 = apunta al micrófono: más cerca, más fuerte y con más agudos
                const auto turned = [&] (OnePole& f, float y, float facing, float dark) { const float dull = f.lp (y); return dull + (y - dull) * (1.0f - dark * depth * (0.5f - 0.5f * facing)); };
                float y = 0;
                if (up > 0) y += up * turned (shade[side], line[0].read ((1.6f - 0.62f * depth * h) * ms), h, 0.75f) * (1.0f - 0.36f * depth * (1.0f - h)) + up * 0.16f * line[0].read ((4.1f + 0.62f * depth * h) * ms);
                const float r = line[1].read ((1.6f - (single ? 0.55f : 0.25f) * depth * d) * ms);
                return y + down * (single ? turned (shade[side + 2], r, d, 0.7f) : r) * (1.0f - (single ? 0.36f : 0.22f) * depth * (1.0f - d));
            };
            s.L[i] = lerp (x, 1.25f * mic (0.0, 0), mix); s.R[i] = lerp (x, 1.25f * mic (0.42, 1), mix);
        }
        s.stereo = true;
    }
    std::array<DelayLine, 2> line; std::array<Biquad, 2> low, high; Biquad body; std::array<OnePole, 4> shade; SoftClip clip; Lfo horn, drum; float hornNow = 0, drumNow = 0;
};
} // namespace

std::vector<BlockType> modulationBlocks()
{
    const ParamInfo mezcla { "mezcla", "Mezcla", 0, 100, 50, Unit::percent };
    return {
        withModels ({ "chorus", "Chorus", "Chorus", "Copias que se desafinan un poco y ensanchan el sonido.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0.05f, 6, 0.8f, Unit::hz, 0.9f }, { "profundidad", "Profundidad", 0, 10, 4 }, { "ancho", "Ancho", 0, 100, 80, Unit::percent }, mezcla }, maker<Chorus>() },
          { { "Azul", "BOSS", "CE-2", "Una sola copia, redonda. El chorus de los ochenta.", 0xff3f86a8, 0xff8fe0ff },
            { "Conjunto", "BOSS", "CE-1 Chorus Ensemble", "Grueso y con preamplificador.", 0xff7d8790, 0xffd2e6f5 },
            { "Dimensión", "Roland", "SDD-320 Dimension D", "Abre el estéreo sin que se note el vaivén.", 0xff33383f, 0xffffa07a },
            { "Clon", "Electro-Harmonix", "Small Clone", "Profundo y acuoso.", 0xff8f949a, 0xff9fd0ff },
            { "Triple", "Dytronics", "Tri-Stereo Chorus", "Tres voces repartidas: limpio de estudio.", 0xff2c3b52, 0xffa8c4ff } }),
        withModels ({ "vibrato", "Vibrato", "Vib", "Mueve la afinación, sin señal directa.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0.5f, 10, 4.5f, Unit::hz, 4 }, { "profundidad", "Profundidad", 0, 10, 3 }, { "entrada", "Entrada", 0, 2000, 0, Unit::ms, 500 } }, maker<Vibrato>() },
          { { "Celeste", "BOSS", "VB-2", "Vibrato puro de cubetas.", 0xff4b9cc0, 0xff9fe8ff },
            { "Oleaje", "Magnatone", "280 Custom", "Cada lado sube cuando el otro baja.", 0xff6d5a3f, 0xffffd49a } }),
        withModels ({ "flanger", "Flanger", "Flanger", "Barrido de peine con realimentación.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0.03f, 5, 0.25f, Unit::hz, 0.5f }, { "profundidad", "Profundidad", 0, 10, 7 }, { "manual", "Manual", 0.4f, 8, 2.2f, Unit::ms, 2.2f },
            { "realimentacion", "Realimentación", 0, 100, 45, Unit::percent }, mezcla }, maker<Flanger>() },
          { { "Morado", "BOSS", "BF-2", "Suave y musical.", 0xff6f4f9a, 0xffc7a0ff },
            { "Señora", "Electro-Harmonix", "Electric Mistress", "Brillante, casi chorus.", 0xff9a9fa5, 0xff9fffc0 },
            { "Despegue", "A/DA", "Flanger", "Barrido enorme, de avión.", 0xff39414a, 0xffffd070 },
            { "Turbina", "MXR", "M117R Flanger", "Realimentación metálica.", 0xff5a5f66, 0xffff9a8a } }),
        withModels ({ "phaser", "Phaser", "Phaser", "Muescas que se mueven con un oscilador lento.", Group::modulation, FileKind::none,
          { { "etapas", "Etapas", 0, 2, 0, Unit::choice, 0, { "4", "6", "8" } }, { "velocidad", "Velocidad", 0.05f, 6, 0.5f, Unit::hz, 0.7f }, { "profundidad", "Profundidad", 0, 10, 6 },
            { "realimentacion", "Realimentación", 0, 100, 30, Unit::percent }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } }, maker<Phaser>() },
          { { "Noventa", "MXR", "Phase 90", "Cálido y vocal.", 0xffc9772b, 0xffffb066 },
            { "Piedra", "Electro-Harmonix", "Small Stone", "Más líquido, con barrido parejo.", 0xff8f9399, 0xffffa8c0 },
            { "Latido", "Shin-ei", "Uni-Vibe", "No barre: late. Siempre con cuatro etapas.", 0xff4c5147, 0xffd6ff9a },
            { "Doble", "Mu-Tron", "Bi-Phase", "Dos barridos que se cruzan entre los lados.", 0xff46505c, 0xff9ad0ff } }),
        withModels ({ "tremolo", "Trémolo", "Trem", "Volumen que sube y baja. Armónico alterna graves y agudos.", Group::modulation, FileKind::none,
          { { "forma", "Forma", 0, 2, 0, Unit::choice, 0, {} }, { "velocidad", "Velocidad", 0.5f, 14, 4.5f, Unit::hz, 4.5f },
            { "profundidad", "Profundidad", 0, 100, 55, Unit::percent }, { "estereo", "Estéreo", 0, 180, 0, Unit::degrees }, { "figura", "Figura", 0, 7, 0, Unit::choice, 0, figureNames() } }, maker<Tremolo>() },
          { { "Suave", "BOSS", "TR-2", "Sube y baja parejo.", 0xff4f8f5a, 0xffa6ffb8 },
            { "Cuadrada", "Vox", "Repeat Percussion", "Corta el sonido como un interruptor.", 0xff6a5742, 0xffffc890 },
            { "Armónico", "Fender", "Concert 6G12 (1960)", "Alterna graves y agudos: gira más que tiembla.", 0xff8c7350, 0xffffd6a0 },
            { "Óptico", "Fender", "Twin Reverb (célula)", "Cae de golpe y vuelve despacio.", 0xff8d9399, 0xffbfe4ff },
            { "Válvulas", "Fender", "Tremolux 5E9 (polarización)", "Redondo; ensucia un poco al bajar.", 0xffb08a4a, 0xffffc46b } }, "forma", "Forma"),
        withModels ({ "rotatorio", "Altavoz giratorio", "Giro", "Al pisarlo cambia entre lento y rápido.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0, 2, 1, Unit::choice, 0, { "Freno", "Lento", "Rápido" }, true }, { "inercia", "Inercia", 0, 10, 4 }, { "equilibrio", "Tambor / trompeta", 0, 100, 50, Unit::percent },
            { "profundidad", "Profundidad", 0, 10, 7 }, { "saturacion", "Saturación", 0, 10, 2 }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } }, maker<Rotary>(), Role::normal, "velocidad", 1, 2 },
          { { "Mueble", "Leslie", "122", "Trompeta y tambor girando por separado.", 0xff6b4427, 0xffffc48a },
            { "Tambor", "Fender", "Vibratone", "Un solo tambor frente a un altavoz de guitarra.", 0xff4a5058, 0xffbfe4ff } }),
    };
}
} // namespace gsc
