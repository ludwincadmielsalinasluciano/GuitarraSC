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
    enum { pShape, pRate, pDepth, pSpread };
    void doPrepare() override {}
    void doReset() noexcept override { split[0].reset(); split[1].reset(); lfo.phase = 0; sm = { 1, 1 }; }
    void update() noexcept override { lfo.set (v[pRate], sr); for (auto& f : split) f.set (750, sr); }
    void process (Signal& s) noexcept override
    {
        const int shape = (int) v[pShape]; const float depth = v[pDepth] * 0.01f; const double spread = v[pSpread] / 360.0;
        const float slew = 1.0f - std::exp (-1.0f / (0.0018f * (float) sr));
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
            { "profundidad", "Profundidad", 0, 100, 55, Unit::percent }, { "estereo", "Estéreo", 0, 180, 0, Unit::degrees } }, maker<Tremolo>() },
    };
}
} // namespace gsc
