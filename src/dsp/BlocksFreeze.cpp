#include "Blocks.h"

namespace gsc
{
namespace
{
// Ocho líneas largas unidas por una matriz que conserva la energía. Sin pérdidas, lo que entra se queda sonando.
class Tank
{
public:
    static constexpr float captureS = 0.35f, lookBackS = 0.25f;
    void prepare (double rate)
    {
        sr = rate; float total = 0;
        static constexpr std::array<float, 8> seconds { 0.0613f, 0.0727f, 0.0841f, 0.0967f, 0.1093f, 0.1211f, 0.1343f, 0.1489f };
        for (size_t k = 0; k < 8; ++k) { len[k] = (int) (sr * seconds[k]); total += seconds[k]; line[k].prepare (len[k] + 8); }
        static constexpr std::array<float, 4> diffuse { 0.0051f, 0.0113f, 0.0197f, 0.0291f };
        for (size_t k = 0; k < 4; ++k) { apLen[k] = (int) (sr * diffuse[k]); ap[k].prepare (apLen[k] + 8); }
        inject = std::sqrt (total / (captureS - 0.0375f)) / 8.0f;       // el acorde sostenido queda al nivel con que se tocó
        window = (int) (sr * captureS); taper = (int) (sr * 0.03);
        clear();
    }
    void clear() noexcept { for (auto& l : line) l.reset(); for (auto& a : ap) a.reset(); left = 0; env = 0; held = false; alive = false; }
    void start() noexcept { clear(); left = window; held = true; alive = true; }
    void release() noexcept { held = false; left = 0; }
    bool isAlive() const noexcept { return alive; }

    // `past` es la señal de hace lookBackS: así se captura también lo que ya sonaba al pisar.
    void run (float past, float attack, float decayS, const Lfo& lfo, float mod, float& outL, float& outR) noexcept
    {
        float x = 0;
        if (left > 0)
        {
            const int done = window - left; const float edge = (float) std::min (std::min (done, left), taper) / (float) taper;
            x = past * inject * (0.5f - 0.5f * std::cos ((float) kPi * edge)); --left;
        }
        for (size_t k = 0; k < 4; ++k) { const float d = ap[k].at (apLen[k] - 1), u = x + 0.6f * d; ap[k].push (u); x = d - 0.6f * u; }
        std::array<float, 8> y; float sum = 0;
        if (decayS != lastDecay) { lastDecay = decayS; for (size_t k = 0; k < 8; ++k) loss[k] = std::pow (10.0f, -3.0f * (float) len[k] / ((float) sr * decayS)); }
        for (size_t k = 0; k < 8; ++k) { y[k] = line[k].at (len[k] - 1) * (held ? 1.0f : loss[k]); sum += y[k]; }
        sum *= 0.25f; float l = 0, r = 0;
        for (size_t k = 0; k < 8; ++k)
        {
            line[k].push (y[k] - sum + (k & 1 ? -x : x));
            const float o = line[k].read ((float) len[k] * 0.5f + mod * lfo.sine ((double) k * 0.125));
            l += k & 1 ? -o : o; r += k & 2 ? -o : o;
        }
        env += attack * ((left > 0 && window - left < taper ? 0.0f : 1.0f) - env);
        outL = l * env; outR = r * env;
        level = std::max (std::abs (l), level * 0.9997f); if (! held && level < 1.0e-5f) alive = false;
    }
private:
    double sr = 48000; std::array<DelayLine, 8> line; std::array<DelayLine, 4> ap; std::array<int, 8> len {}; std::array<int, 4> apLen {}; std::array<float, 8> loss {};
    float inject = 0.2f, env = 0, level = 0, lastDecay = -1; int left = 0, window = 1, taper = 1; bool held = false, alive = false;
};

// Dos tanques: al pisar de nuevo, el acorde anterior se apaga mientras el nuevo entra.
class Freeze final : public Block
{
public:
    using Block::Block;
    bool hasTail() const noexcept override { return true; }
private:
    enum { pHold, pLevel, pAttack, pDecay, pTone, pMotion };
    void doPrepare() override { for (auto& t : tank) t.prepare (sr); past.prepare ((int) (sr * Tank::lookBackS) + 8); }
    void doReset() noexcept override { for (auto& t : tank) t.clear(); past.reset(); for (auto& f : tone) f.reset(); holding = false; heard = 0; level.snap (dbToGain (v[pLevel])); lfo.phase = 0; }
    void update() noexcept override { for (auto& f : tone) f.set (700.0 * std::pow (22.0, v[pTone] * 0.1), sr); lfo.set (0.17, sr); }
    void process (Signal& s) noexcept override
    {
        const int back = (int) (sr * Tank::lookBackS); heard = std::min (back, heard + s.n);       // recién encendido espera a haber oído algo
        const bool want = v[pHold] > 0.5f && feed > 0.5f && heard >= back;
        if (want != holding) { holding = want; if (want) { tank[now].release(); now ^= 1; tank[now].start(); } else tank[now].release(); }
        const float attack = 1.0f - std::exp (-3.0f / (v[pAttack] * 0.001f * (float) sr)), mod = v[pMotion] * 0.00016f * (float) sr;
        const bool idle = ! tank[0].isAlive() && ! tank[1].isAlive();
        level.run (dbToGain (v[pLevel]), s.n, [&] (int i, float g)
        {
            past.push ((s.stereo ? 0.5f * (s.L[i] + s.R[i]) : s.L[i]) * feed); if (idle) return;
            lfo.advance(); float l = 0, r = 0;
            for (auto& t : tank) if (t.isAlive()) { float a = 0, b = 0; t.run (past.at (back), attack, v[pDecay], lfo, mod, a, b); l += a; r += b; }
            l = tone[0].lp (l) * g; r = tone[1].lp (r) * g;
            wetPeak = std::max (wetPeak, std::max (std::abs (l), std::abs (r)));
            s.L[i] += l; s.R[i] += r;
        });
        s.stereo = s.stereo || ! idle; aux.store (holding ? 1.0f : 0.0f, std::memory_order_relaxed);
    }
    std::array<Tank, 2> tank; size_t now = 0; DelayLine past; std::array<OnePole, 2> tone; Ramp level; Lfo lfo; int heard = 0; bool holding = false;
};
} // namespace

std::vector<BlockType> freezeBlocks()
{
    return {
        withModels ({ "sostener", "Sostener", "Sost", "Deja sonando el acorde que tocas, como un colchón. Pisa otra vez para soltarlo.", Group::time, FileKind::none,
          { { "sostener", "Sostener el acorde", 0, 1, 0, Unit::toggle, 0, {}, true }, { "nivel", "Nivel", -30, 6, -4, Unit::dB }, { "entrada", "Entrada", 20, 4000, 350, Unit::ms, 500 },
            { "caida", "Caída al soltar", 0.2f, 15, 3, Unit::seconds, 3 }, { "tono", "Tono", 0, 10, 5 }, { "movimiento", "Movimiento", 0, 10, 4 } }, maker<Freeze>(), Role::normal, "sostener", 0, 1 },
          { { "Sostener", "Electro-Harmonix", "Freeze", "Congela el sonido mientras tocas encima." } }),
    };
}
} // namespace gsc
