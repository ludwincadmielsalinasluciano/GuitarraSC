#include "Blocks.h"

namespace gsc
{
namespace
{
class Delay final : public Block
{
public:
    using Block::Block;
    bool hasTail() const noexcept override { return true; }
private:
    enum { pMode, pSync, pTime, pFeedback, pLowCut, pHighCut, pMod, pMix };
    static constexpr float maxMs = kDelayMaxMs;     // una blanca a 30 BPM
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * maxMs * 0.001) + 400); }
    void doReset() noexcept override
    {
        for (auto& l : line) l.reset();
        for (auto& f : lp) f.reset();
        for (auto& f : hp) f.reset();
        from = to = slewed = wantedSamples(); fade = 1.0f; lfo.phase = 0; mix.snap (v[pMix] * 0.01f);
    }
    float wantedSamples() const noexcept
    {
        const int sync = (int) v[pSync];
        const float bpm = shared != nullptr ? shared->bpm.load (std::memory_order_relaxed) : 120.0f;
        const float ms = sync == 0 ? v[pTime] : delayFigureMs (sync, bpm);
        return std::clamp (ms, 10.0f, maxMs) * 0.001f * (float) sr;
    }
    void update() noexcept override
    {
        for (auto& f : lp) f.set (v[pHighCut], sr);
        for (auto& f : hp) f.set (v[pLowCut], sr);
        lfo.set (0.55, sr);
    }
    void process (Signal& s) noexcept override
    {
        const int mode = (int) v[pMode];
        const float want = wantedSamples(), fb = v[pFeedback] * 0.01f, mod = v[pMod] * 0.00045f * (float) sr;
        const float slew = 1.0f - std::exp (-1.0f / (0.12f * (float) sr)), fadeStep = 1.0f / (0.05f * (float) sr);
        const float w0 = mix.current, w1 = v[pMix] * 0.01f, step = (w1 - w0) / (float) s.n; mix.snap (w1);
        if (fade >= 1.0f && std::abs (want - to) > 1.0f) { from = to; to = want; fade = 0.0f; }

        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            slewed += slew * (want - slewed);
            fade = std::min (1.0f, fade + fadeStep);
            const std::array<float, 2> in { s.L[i] * feed, s.R[i] * feed };
            std::array<float, 2> tap {};
            for (size_t ch = 0; ch < 2; ++ch)
            {
                const float wobble = mod * (1.0f + lfo.sine (0.25 * (double) ch));
                float y = mode == 1 ? line[ch].read (slewed + wobble)
                        : fade >= 1.0f ? line[ch].read (to + wobble)
                        : lerp (line[ch].read (from + wobble), line[ch].read (to + wobble), fade);
                y = hp[ch].hp (lp[ch].lp (y));
                tap[ch] = mode == 1 ? 1.25f * fastTanh (y * 0.8f) : y;
            }
            if (mode == 2)
            {
                line[0].push (safe (0.5f * (in[0] + in[1]) + fb * tap[1]));
                line[1].push (safe (tap[0]));
            }
            else for (size_t ch = 0; ch < 2; ++ch) line[ch].push (safe (in[ch] + fb * tap[ch]));

            // Hasta la mitad del recorrido la señal directa no baja: así subir la mezcla no quita ataque.
            const float m = w0 + step * (float) (i + 1);
            const float dry = lerp (1.0f, std::min (1.0f, 2.0f * (1.0f - m)), feed), wet = std::min (1.0f, 2.0f * m);
            const float l = tap[0] * wet, r = tap[1] * wet;
            wetPeak = std::max (wetPeak, std::max (std::abs (l), std::abs (r)));
            s.L[i] = s.L[i] * dry + l; s.R[i] = s.R[i] * dry + r;
        }
        s.stereo = s.stereo || mode == 2 || v[pMod] > 0.0f;
    }
    static float safe (float x) noexcept { return std::abs (x) < 1.0f ? x : 2.0f * fastTanh (x * 0.5f) + (x > 0 ? 0.068376f : -0.068376f); }

    std::array<DelayLine, 2> line; std::array<OnePole, 2> lp, hp; Lfo lfo; Ramp mix;
    float from = 0, to = 0, slewed = 0, fade = 1;
};

// ---------------------------------------------------------------------------------------------
// Dos cabezales cruzados sobre una línea corta. Suficiente dentro de una reverb, que difumina la modulación.
class OctaveUp
{
public:
    void prepare (double sr) { window = (float) (sr * 0.085); line.prepare ((int) window + 16); }
    void reset() noexcept { line.reset(); pos = 0; }
    float operator() (float x) noexcept
    {
        line.push (x);
        pos -= 1.0f; if (pos < 0) pos += window;
        const float other = pos + window * 0.5f >= window ? pos - window * 0.5f : pos + window * 0.5f;
        const float w = std::sin ((float) kPi * pos / window), g = w * w;
        return line.read (pos + 1.0f) * g + line.read (other + 1.0f) * (1.0f - g);
    }
private:
    DelayLine line; float window = 1, pos = 0;
};

class Reverb final : public Block
{
public:
    using Block::Block;
    bool hasTail() const noexcept override { return true; }
private:
    enum { pType, pDecay, pPre, pTone, pLowCut, pShimmer, pMod, pMix };
    struct Space { float size, diffusion, bright; };
    static constexpr std::array<Space, 4> spaces { { { 0.42f, 0.62f, 0.85f }, { 0.68f, 0.72f, 1.25f }, { 1.15f, 0.68f, 0.9f }, { 1.55f, 0.74f, 0.8f } } };
    static constexpr std::array<float, 8> baseMs { 29.7f, 37.1f, 41.9f, 47.3f, 53.9f, 61.3f, 69.1f, 79.3f };

    void doPrepare() override
    {
        pre.prepare ((int) (sr * 0.26));
        for (auto& l : line) l.prepare ((int) (sr * 0.14));
        for (size_t i = 0; i < 4; ++i) { ap[i].prepare ((int) (sr * 0.02)); apLen[i] = (int) (sr * std::array<float, 4> { 0.00477f, 0.00359f, 0.01273f, 0.00931f }[i]); }
        octave.prepare (sr);
    }
    void doReset() noexcept override
    {
        pre.reset(); for (auto& l : line) l.reset(); for (auto& a : ap) a.reset();
        for (auto& f : damp) f.reset();
        lowCut.reset(); shimmerLp.reset(); shimmerHp.reset(); octave.reset(); lfo.phase = 0; mix.snap (v[pMix] * 0.01f); preNow = preWant();
        for (size_t i = 0; i < 8; ++i) lenNow[i] = len[i];
    }
    float preWant() const noexcept { return std::max (1.0f, v[pPre] * 0.001f * (float) sr); }
    void update() noexcept override
    {
        const auto& sp = spaces[(size_t) std::clamp ((int) v[pType], 0, 3)];
        const double hz = std::min (17000.0, 1300.0 * std::pow (9.0, v[pTone] * 0.1) * sp.bright);
        for (size_t i = 0; i < 8; ++i)
        {
            len[i] = baseMs[i] * sp.size * 0.001f * (float) sr;
            gain[i] = std::pow (10.0f, -3.0f * (len[i] / (float) sr) / v[pDecay]);
            damp[i].set (hz, sr);
        }
        diffusion = sp.diffusion;
        lowCut.set (v[pLowCut], sr); shimmerLp.set (5200, sr); shimmerHp.set (260, sr); lfo.set (0.43, sr);
    }
    void process (Signal& s) noexcept override
    {
        const float mod = v[pMod] * 0.00011f * (float) sr, shimmer = v[pShimmer] * 0.0075f;
        const float w0 = mix.current, w1 = v[pMix] * 0.01f, step = (w1 - w0) / (float) s.n; mix.snap (w1);
        const float preTarget = preWant();
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance();
            preNow += 0.0005f * (preTarget - preNow);
            pre.push (0.5f * (s.L[i] + s.R[i]) * feed);
            float x = lowCut.hp (pre.read (preNow));
            for (size_t k = 0; k < 4; ++k)
            {
                const float d = ap[k].at (apLen[k] - 1), u = x + diffusion * d;
                ap[k].push (u); x = d - diffusion * u;
            }
            std::array<float, 8> y;
            float sum = 0.0f;
            for (size_t k = 0; k < 8; ++k)
            {
                lenNow[k] += 0.0004f * (len[k] - lenNow[k]);
                y[k] = damp[k].lp (line[k].read (lenNow[k] + mod * (1.0f + lfo.sine ((double) k * 0.125)))) * gain[k];
            }
            if (shimmer > 0.0f)
            {
                // La octava sustituye parte de dos líneas en vez de sumarse, para que el lazo no gane energía.
                const float up = shimmerHp.hp (shimmerLp.lp (octave (0.7071f * (y[0] + y[1]))));
                y[0] = lerp (y[0], up, shimmer); y[1] = lerp (y[1], up, shimmer);
            }
            for (float a : y) sum += a;
            sum *= 0.25f;
            for (size_t k = 0; k < 8; ++k) line[k].push (2.0f * fastTanh (0.5f * ((y[k] - sum) + (k & 1 ? -x : x) * 0.5f)));

            const float l = (y[0] - y[2] + y[4] - y[6] + 0.4f * (y[1] + y[5])) * 0.62f, r = (y[1] - y[3] + y[5] - y[7] + 0.4f * (y[0] + y[4])) * 0.62f;
            const float m = w0 + step * (float) (i + 1);
            const float dry = lerp (1.0f, std::min (1.0f, 2.0f * (1.0f - m)), feed), wet = std::min (1.0f, 2.0f * m) * 1.6f;
            wetPeak = std::max (wetPeak, std::max (std::abs (l), std::abs (r)) * wet);
            s.L[i] = s.L[i] * dry + l * wet; s.R[i] = s.R[i] * dry + r * wet;
        }
        s.stereo = true;
    }
    DelayLine pre; std::array<DelayLine, 8> line; std::array<DelayLine, 4> ap; std::array<int, 4> apLen {};
    std::array<OnePole, 8> damp; OnePole lowCut, shimmerLp, shimmerHp; OctaveUp octave; Lfo lfo; Ramp mix;
    std::array<float, 8> len {}, lenNow {}, gain {}; float diffusion = 0.6f, preNow = 1;
};

// ---------------------------------------------------------------------------------------------
// Transpositor: lee a otra velocidad y, cuando se agota el margen, salta un número entero de periodos
// eligiendo el punto con mayor correlación para que la unión no se note.
class Pitch final : public Block
{
public:
    using Block::Block;
private:
    enum { pSemis, pCents, pMix };
    void doPrepare() override
    {
        line.prepare ((int) (sr * 0.2));
        fadeLen = (int) (sr * 0.009); minLag = (int) (sr * 0.004); maxLag = (int) (sr * 0.026); win = (int) (sr * 0.011);
    }
    void doReset() noexcept override { line.reset(); d = base(); d2 = d; fadePos = fadeLen; }
    float base() const noexcept { return (float) (win + fadeLen + 8); }
    // Busca a qué distancia (hacia atrás si side = 1, hacia delante si side = -1) se repite la forma de onda actual.
    float jump (float from, int side) const noexcept
    {
        const int at = (int) from, step = std::max (1, (int) (sr / 16000.0)), hop = step * 2;
        const auto score = [&] (int lag)
        {
            float xy = 0, yy = 1.0e-9f;
            for (int k = 0; k < win; k += hop)
            {
                const float a = line.at (std::max (0, at - k)), b = line.at (std::max (0, at + side * lag - k));
                xy += a * b; yy += b * b;
            }
            return xy / std::sqrt (yy);
        };
        float best = -1.0e9f; int bestLag = minLag;
        const auto consider = [&] (int lag) { const float c = score (lag); if (c > best) { best = c; bestLag = lag; } };
        for (int lag = minLag; lag <= maxLag; lag += step) consider (lag);
        const int centre = bestLag;
        for (int lag = std::max (minLag, centre - step + 1); lag < std::min (maxLag, centre + step); ++lag) consider (lag);
        return (float) (side * bestLag);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        const float ratio = std::pow (2.0f, (v[pSemis] + v[pCents] * 0.01f) / 12.0f), drift = 1.0f - ratio, mix = v[pMix] * 0.01f;
        const float lowest = base(), highest = lowest + (float) maxLag;
        for (int i = 0; i < s.n; ++i)
        {
            const float x = s.L[i];
            line.push (x);
            float y = line.read (d);
            if (fadePos < fadeLen)
            {
                const float t = 0.5f - 0.5f * std::cos ((float) kPi * (float) ++fadePos / (float) fadeLen);
                y = lerp (line.read (std::max (1.0f, d2)), y, t);
                d2 += drift;
            }
            d += drift;
            if (fadePos >= fadeLen)
            {
                if (drift < 0 && d < lowest)       { d2 = d; d += jump (d, 1);  fadePos = 0; }
                else if (drift > 0 && d > highest) { d2 = d; d += jump (d, -1); fadePos = 0; }
            }
            s.L[i] = lerp (x, y, mix);
        }
        s.copyLeft();
    }
    DelayLine line; float d = 0, d2 = 0; int fadePos = 0, fadeLen = 1, minLag = 1, maxLag = 2, win = 1;
};
} // namespace

std::vector<BlockType> timeBlocks()
{
    return {
        { "delay", "Delay", "Delay", "Repeticiones libres o sincronizadas con el tempo.", Group::time, FileKind::none,
          { { "modo", "Modo", 0, 2, 0, Unit::choice, 0, { "Digital", "Cinta", "Ping-pong" } },
            { "figura", "Figura", 0, 7, 0, Unit::choice, 0, { "Libre", "1/2", "1/4.", "1/4", "1/8.", "1/8", "1/8T", "1/16" } },
            { "tiempo", "Tiempo", 20, 2000, 380, Unit::ms, 400 }, { "repeticiones", "Repeticiones", 0, 100, 32, Unit::percent },
            { "corte_bajo", "Corte bajo", 20, 1000, 120, Unit::hz, 180 }, { "corte_alto", "Corte alto", 800, 18000, 5200, Unit::hz, 4500 },
            { "modulacion", "Modulación", 0, 10, 0 }, { "mezcla", "Mezcla", 0, 100, 22, Unit::percent } }, maker<Delay>() },
        { "reverb", "Reverb", "Reverb", "Cuatro espacios. Brillo añade una octava arriba que crece con la cola.", Group::time, FileKind::none,
          { { "tipo", "Espacio", 0, 3, 1, Unit::choice, 0, { "Cuarto", "Placa", "Sala", "Cielo" } }, { "decaimiento", "Decaimiento", 0.2f, 20, 2.2f, Unit::seconds, 3 },
            { "predelay", "Predelay", 0, 200, 15, Unit::ms, 40 }, { "tono", "Tono", 0, 10, 5 }, { "corte_bajo", "Corte bajo", 20, 1000, 160, Unit::hz, 200 },
            { "brillo", "Brillo", 0, 100, 0, Unit::percent }, { "modulacion", "Modulación", 0, 10, 3 }, { "mezcla", "Mezcla", 0, 100, 20, Unit::percent } }, maker<Reverb>() },
        { "tono", "Transpositor", "Pitch", "Sube o baja la afinación. Añade unos 20 ms de latencia.", Group::pitch, FileKind::none,
          { { "semitonos", "Semitonos", -12, 12, -12, Unit::semitones }, { "cents", "Fino", -50, 50, 0, Unit::cents }, { "mezcla", "Mezcla", 0, 100, 50, Unit::percent } }, maker<Pitch>() },
    };
}
} // namespace gsc
