#include "Blocks.h"

namespace gsc
{
namespace
{
// Abre dos caminos. El motor deja en `side` una copia de la señal para el camino B y aquí se reparte lo que lleva cada uno.
class Splitter final : public Block
{
public:
    using Block::Block;
private:
    enum { pMode, pCross };
    struct Bands { std::array<Biquad, 2> low, high; };
    void doPrepare() override {}
    void doReset() noexcept override { for (auto& b : bands) for (size_t i = 0; i < 2; ++i) { b.low[i].reset(); b.high[i].reset(); } for (size_t i = 0; i < 3; ++i) weight[i] = i == (size_t) v[pMode] ? 1.0f : 0.0f; }
    void update() noexcept override
    {
        // Linkwitz-Riley de cuarto orden: las dos mitades suman plano.
        for (auto& b : bands) for (size_t i = 0; i < 2; ++i)
        {
            Biquad l, h; l.lowpass (v[pCross], 0.7071, sr); h.highpass (v[pCross], 0.7071, sr);
            l.z1 = b.low[i].z1; l.z2 = b.low[i].z2; h.z1 = b.high[i].z1; h.z2 = b.high[i].z2; b.low[i] = l; b.high[i] = h;
        }
    }
    void process (Signal& s) noexcept override
    {
        float* bl = sideL; float* br = sideR; if (bl == nullptr) return;
        sideL += s.n; sideR += s.n;
        const auto mode = (size_t) v[pMode]; const float step = 1.0f / (0.006f * (float) sr);
        if (mode == 0 && weight[0] >= 1.0f) return;         // completa: ya son copias iguales
        for (int i = 0; i < s.n; ++i)
        {
            for (size_t k = 0; k < 3; ++k) weight[k] = clamp01 (weight[k] + (k == mode ? step : -step));
            const float total = 1.0f / std::max (1.0e-3f, weight[0] + weight[1] + weight[2]);
            const float full = weight[0] * total, cross = weight[1] * total, sides = weight[2] * total;
            const std::array<float, 2> x { s.L[i], s.R[i] }; std::array<float, 2> low, high;
            for (size_t ch = 0; ch < 2; ++ch) { low[ch] = bands[ch].low[1] (bands[ch].low[0] (x[ch])); high[ch] = bands[ch].high[1] (bands[ch].high[0] (x[ch])); }
            s.L[i] = full * x[0] + cross * low[0] + sides * x[0];  s.R[i] = full * x[1] + cross * low[1] + sides * x[0];
            bl[i]  = full * x[0] + cross * high[0] + sides * x[1]; br[i]  = full * x[1] + cross * high[1] + sides * x[1];
        }
    }
    std::array<Bands, 2> bands; std::array<float, 3> weight { 1, 0, 0 };
};

// Vuelve a juntar los caminos. Al centro cada uno entra a la mitad, de modo que dos caminos iguales suman lo mismo que uno.
class Joiner final : public Block
{
public:
    using Block::Block;
private:
    enum { pLevelA, pLevelB, pPanA, pPanB, pDelay, pFlip };
    float warmUpMs() const noexcept override { return v[pDelay]; }
    static float level (float db) noexcept { return db <= -59.5f ? 0.0f : dbToGain (db); }
    std::array<float, 4> targets() const noexcept
    {
        const float a = 0.5f * level (v[pLevelA]), b = 0.5f * level (v[pLevelB]) * (v[pFlip] > 0.5f ? -1.0f : 1.0f), pa = v[pPanA] * 0.01f, pb = v[pPanB] * 0.01f;
        return { a * (1 - pa), a * (1 + pa), b * (1 - pb), b * (1 + pb) };
    }
    float wantedDelay() const noexcept { return v[pDelay] * 0.001f * (float) sr; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * 0.032)); }
    void doReset() noexcept override { for (auto& l : line) l.reset(); delay = wantedDelay(); const auto t = targets(); for (size_t i = 0; i < 4; ++i) gain[i].snap (t[i]); }
    void process (Signal& s) noexcept override
    {
        const float* bl = sideL; const float* br = sideR; if (bl == nullptr) return;
        sideL += s.n; sideR += s.n;
        const auto to = targets(); std::array<float, 4> step; for (size_t k = 0; k < 4; ++k) step[k] = (to[k] - gain[k].current) / (float) s.n;
        const float want = wantedDelay(), slew = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));
        for (int i = 0; i < s.n; ++i)
        {
            line[0].push (bl[i]); line[1].push (br[i]);
            delay += slew * (want - delay); if (std::abs (want - delay) < 1.0e-3f) delay = want;
            for (size_t k = 0; k < 4; ++k) gain[k].current += step[k];
            s.L[i] = s.L[i] * gain[0].current + line[0].read (delay) * gain[2].current;
            s.R[i] = s.R[i] * gain[1].current + line[1].read (delay) * gain[3].current;
        }
        for (size_t k = 0; k < 4; ++k) gain[k].snap (to[k]);
        s.stereo = s.stereo || sideStereo || v[pPanA] != 0.0f || v[pPanB] != 0.0f;
    }
    std::array<DelayLine, 2> line; std::array<Ramp, 4> gain; float delay = 0;
};
} // namespace

std::vector<BlockType> routeBlocks()
{
    return {
        { "separar", "Separar caminos", "Separar", "Reparte la señal en dos caminos en paralelo, A arriba y B abajo.", Group::routing, FileKind::none,
          { { "modo", "Qué lleva cada camino", 0, 2, 0, Unit::choice, 0, { "Los dos, todo", "A graves, B agudos", "A izquierda, B derecha" }, true },
            { "corte", "Frecuencia de cruce", 80, 3000, 250, Unit::hz, 400 } }, maker<Splitter>(), Role::split },
        { "unir", "Unir caminos", "Unir", "Mezcla los dos caminos. Apagado, solo suena el camino A.", Group::routing, FileKind::none,
          { { "nivel_a", "Nivel A", -60, 12, 0, Unit::dB }, { "nivel_b", "Nivel B", -60, 12, 0, Unit::dB }, { "pan_a", "Panorama A", -100, 100, 0, Unit::pan }, { "pan_b", "Panorama B", -100, 100, 0, Unit::pan },
            { "retardo_b", "Retardo B", 0, 30, 0, Unit::ms, 8 }, { "fase_b", "Invertir fase de B", 0, 1, 0, Unit::toggle, 0, {}, true } }, maker<Joiner>(), Role::join },
    };
}
} // namespace gsc
