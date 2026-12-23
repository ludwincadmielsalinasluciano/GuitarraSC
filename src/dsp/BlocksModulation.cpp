#include "Blocks.h"

namespace gsc
{
namespace
{
class Chorus final : public Block
{
public:
    using Block::Block;
private:
    enum { pRate, pDepth, pWidth, pMix };
    float warmUpMs() const noexcept override { return 26.0f; }
    void doPrepare() override { line.prepare ((int) (sr * 0.05)); }
    void doReset() noexcept override { line.reset(); lp[0].reset(); lp[1].reset(); lfo.phase = 0; }
    void update() noexcept override { lfo.set (v[pRate], sr); for (auto& f : lp) f.set (7500, sr); }
    void process (Signal& s) noexcept override
    {
        const float ms = (float) sr * 0.001f, depth = v[pDepth] * 0.32f * ms, width = v[pWidth] * 0.01f, mix = v[pMix] * 0.01f;
        const float dry = std::cos (mix * 0.5f * (float) kPi * 0.8f), wet = std::sin (mix * 0.5f * (float) kPi) * 0.85f;
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            line.push (s.stereo ? 0.5f * (s.L[i] + s.R[i]) : s.L[i]);
            const auto tap = [&] (double phase, float base) { return line.read (base * ms + depth * (1.0f + lfo.sine (phase))); };
            const float a = lp[0].lp (tap (0.0, 9.0f) + 0.6f * tap (0.33, 15.0f)), b = lp[1].lp (tap (0.25, 10.5f) + 0.6f * tap (0.62, 13.5f));
            const float mid = 0.5f * (a + b), side = 0.5f * (a - b) * width;
            s.L[i] = dry * s.L[i] + wet * (mid + side) * 0.8f;
            s.R[i] = dry * s.R[i] + wet * (mid - side) * 0.8f;
        }
        s.stereo = true;
    }
    DelayLine line; Lfo lfo; std::array<OnePole, 2> lp;
};

class Flanger final : public Block
{
public:
    using Block::Block;
private:
    enum { pRate, pDepth, pManual, pFeedback, pMix };
    float warmUpMs() const noexcept override { return 18.0f; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * 0.03)); }
    void doReset() noexcept override { for (auto& l : line) l.reset(); last = {}; lfo.phase = 0; }
    void update() noexcept override { lfo.set (v[pRate], sr); }
    void process (Signal& s) noexcept override
    {
        const float ms = (float) sr * 0.001f, base = v[pManual] * ms, depth = v[pDepth] * 0.095f, fb = v[pFeedback] * 0.0093f, mix = v[pMix] * 0.005f;
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            for (int ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i];
                const auto k = (size_t) ch;
                line[k].push (x + fastTanh (last[k] * fb));
                const float d = std::max (2.0f, base * (1.0f + depth * lfo.sine (ch * 0.2)));
                last[k] = line[k].read (d);
                x = x * (1.0f - mix * 0.4f) + last[k] * mix * 1.4f;
            }
        }
        s.stereo = true;
    }
    std::array<DelayLine, 2> line; std::array<float, 2> last {}; Lfo lfo;
};

class Phaser final : public Block
{
public:
    using Block::Block;
private:
    enum { pStages, pRate, pDepth, pFeedback, pMix };
    void doPrepare() override {}
    void doReset() noexcept override { z = {}; last = {}; lfo.phase = 0; }
    void update() noexcept override { lfo.set (v[pRate], sr); }
    void process (Signal& s) noexcept override
    {
        const int stages = 4 + 2 * (int) v[pStages];
        const float depth = v[pDepth] * 0.1f, fb = v[pFeedback] * 0.0085f, mix = v[pMix] * 0.005f;
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i];
                if ((i & 7) == 0)
                {
                    const float f = 520.0f * std::pow (2.0f, 1.9f * depth * lfo.sine ((double) ch * 0.18));
                    const float t = std::tan ((float) kPi * f / (float) sr);
                    coef[ch] = (t - 1.0f) / (t + 1.0f);
                }
                float y = x + fastTanh (last[ch] * fb);
                for (int st = 0; st < stages; ++st)
                {
                    float& m = z[ch][(size_t) st];
                    const float o = coef[ch] * y + m;
                    m = y - coef[ch] * o; y = o;
                }
                last[ch] = y;
                x = x * (1.0f - mix) + y * mix;
                x *= 1.0f + 0.35f * mix;
            }
        }
        s.stereo = true;
    }
    std::array<std::array<float, 8>, 2> z {}; std::array<float, 2> last {}, coef {}; Lfo lfo;
};

class Tremolo final : public Block
{
public:
    using Block::Block;
private:
    enum { pShape, pRate, pDepth, pSpread, pSync };
    void doPrepare() override {}
    void doReset() noexcept override { split[0].reset(); split[1].reset(); lfo.phase = 0; sm = { 1, 1 }; }
    void update() noexcept override { for (auto& f : split) f.set (750, sr); }
    void process (Signal& s) noexcept override
    {
        const int shape = (int) v[pShape]; const float depth = v[pDepth] * 0.01f; const double spread = v[pSpread] / 360.0;
        const float slew = 1.0f - std::exp (-1.0f / (0.0018f * (float) sr));
        const float beat = delayFigureMs ((int) v[pSync], shared != nullptr ? shared->bpm.load (std::memory_order_relaxed) : 120.0f);
        lfo.set (beat > 0.0f ? 1000.0f / beat : v[pRate], sr);
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            for (size_t ch = 0; ch < 2; ++ch)
            {
                float& x = ch == 0 ? s.L[i] : s.R[i];
                const float sine = lfo.sine (ch == 0 ? 0.0 : spread);
                if (shape == 2)
                {
                    const float low = split[ch].lp (x), high = x - low;
                    x = low * (1.0f - depth * (0.5f + 0.5f * sine)) + high * (1.0f - depth * (0.5f - 0.5f * sine));
                    continue;
                }
                const float raw = shape == 1 ? (sine > 0 ? 1.0f : 0.0f) : 0.5f + 0.5f * sine;
                sm[ch] += slew * (raw - sm[ch]);
                x *= 1.0f - depth * sm[ch];
            }
        }
        s.stereo = s.stereo || spread > 0.001;
    }
    std::array<OnePole, 2> split; std::array<float, 2> sm { 1, 1 }; Lfo lfo;
};

// Altavoz giratorio: trompeta y tambor giran por separado frente a dos micrófonos. Al cambiar de velocidad tardan en alcanzarla.
class Rotary final : public Block
{
public:
    using Block::Block;
private:
    enum { pSpeed, pInertia, pBalance, pDepth, pDrive, pMix };
    float warmUpMs() const noexcept override { return 5.0f; }
    static float hornHz (int s) noexcept { return std::array<float, 3> { 0.0f, 0.8f, 6.7f }[(size_t) std::clamp (s, 0, 2)]; }
    static float drumHz (int s) noexcept { return std::array<float, 3> { 0.0f, 0.65f, 5.6f }[(size_t) std::clamp (s, 0, 2)]; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * 0.008)); }
    void doReset() noexcept override { for (auto& l : line) l.reset(); for (auto& f : low) f.reset(); for (auto& f : high) f.reset(); horn.phase = 0; drum.phase = 0.25; hornNow = hornHz ((int) v[pSpeed]); drumNow = drumHz ((int) v[pSpeed]); }
    void update() noexcept override
    { for (size_t i = 0; i < 2; ++i) { Biquad l, h; l.lowpass (800, 0.7071, sr); h.highpass (800, 0.7071, sr); l.z1 = low[i].z1; l.z2 = low[i].z2; h.z1 = high[i].z1; h.z2 = high[i].z2; low[i] = l; high[i] = h; } }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        const int speed = (int) v[pSpeed]; const float slow = 0.25f + 0.35f * v[pInertia], ms = (float) sr * 0.001f, depth = v[pDepth] * 0.1f, mix = v[pMix] * 0.01f;
        const float a = 1.0f - std::exp (-(float) s.n / (slow * 0.35f * (float) sr)), b = 1.0f - std::exp (-(float) s.n / (slow * (float) sr));
        hornNow += a * (hornHz (speed) - hornNow); drumNow += b * (drumHz (speed) - drumNow); horn.set (hornNow, sr); drum.set (drumNow, sr);
        const float up = std::min (1.0f, v[pBalance] * 0.02f), down = std::min (1.0f, 2.0f - v[pBalance] * 0.02f), drive = 1.0f + v[pDrive] * 0.7f, trim = 1.0f / std::sqrt (drive);
        for (int i = 0; i < s.n; ++i)
        {
            horn.advance(); drum.advance(); const float x = s.L[i], hot = drive > 1.001f ? fastTanh (x * drive) * trim : x;
            line[0].push (high[1] (high[0] (hot))); line[1].push (low[1] (low[0] (hot)));
            const auto mic = [&] (double at)
            {
                const float h = horn.sine (at), d = drum.sine (at);         // 1 = apunta al micrófono: más cerca y más fuerte
                return up * line[0].read ((1.6f - 0.62f * depth * h) * ms) * (1.0f - 0.42f * depth * (1.0f - h)) + down * line[1].read ((1.6f - 0.25f * depth * d) * ms) * (1.0f - 0.22f * depth * (1.0f - d));
            };
            s.L[i] = lerp (x, 1.25f * mic (0.0), mix); s.R[i] = lerp (x, 1.25f * mic (0.42), mix);
        }
        s.stereo = true;
    }
    std::array<DelayLine, 2> line; std::array<Biquad, 2> low, high; Lfo horn, drum; float hornNow = 0, drumNow = 0;
};
} // namespace

std::vector<BlockType> modulationBlocks()
{
    const ParamInfo mezcla { "mezcla", "Mezcla", 0, 100, 50, Unit::percent };
    return {
        { "chorus", "Chorus", "Chorus", "Dos voces desafinadas por lado.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0.05f, 6, 0.8f, Unit::hz, 0.9f }, { "profundidad", "Profundidad", 0, 10, 4 }, { "ancho", "Ancho", 0, 100, 80, Unit::percent }, mezcla }, maker<Chorus>() },
        { "flanger", "Flanger", "Flanger", "Barrido de peine con realimentación.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0.03f, 5, 0.25f, Unit::hz, 0.5f }, { "profundidad", "Profundidad", 0, 10, 7 }, { "manual", "Manual", 0.4f, 8, 2.2f, Unit::ms, 2.2f },
            { "realimentacion", "Realimentación", 0, 100, 45, Unit::percent }, mezcla }, maker<Flanger>() },
        { "phaser", "Phaser", "Phaser", "Muescas que se mueven con el LFO.", Group::modulation, FileKind::none,
          { { "etapas", "Etapas", 0, 2, 0, Unit::choice, 0, { "4", "6", "8" } }, { "velocidad", "Velocidad", 0.05f, 6, 0.5f, Unit::hz, 0.7f }, { "profundidad", "Profundidad", 0, 10, 6 },
            { "realimentacion", "Realimentación", 0, 100, 30, Unit::percent }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } }, maker<Phaser>() },
        { "tremolo", "Trémolo", "Trem", "Volumen que sube y baja. Armónico alterna graves y agudos.", Group::modulation, FileKind::none,
          { { "forma", "Forma", 0, 2, 0, Unit::choice, 0, { "Suave", "Cuadrada", "Armónico" } }, { "velocidad", "Velocidad", 0.5f, 14, 4.5f, Unit::hz, 4.5f },
            { "profundidad", "Profundidad", 0, 100, 55, Unit::percent }, { "estereo", "Estéreo", 0, 180, 0, Unit::degrees }, { "figura", "Figura", 0, 7, 0, Unit::choice, 0, figureNames() } }, maker<Tremolo>() },
        { "rotatorio", "Altavoz giratorio", "Giro", "Trompeta y tambor que giran. Al pisarlo cambia entre lento y rápido.", Group::modulation, FileKind::none,
          { { "velocidad", "Velocidad", 0, 2, 1, Unit::choice, 0, { "Freno", "Lento", "Rápido" }, true }, { "inercia", "Inercia", 0, 10, 4 }, { "equilibrio", "Tambor / trompeta", 0, 100, 50, Unit::percent },
            { "profundidad", "Profundidad", 0, 10, 7 }, { "saturacion", "Saturación", 0, 10, 2 }, { "mezcla", "Mezcla", 0, 100, 100, Unit::percent } }, maker<Rotary>(), Role::normal, "velocidad", 1, 2 },
    };
}
} // namespace gsc
