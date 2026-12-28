#include "Blocks.h"
#include "Trims.h"
#include <random>

// Reverbs. El cuerpo común son dieciséis retardos unidos por una matriz de Hadamard, con difusores a la entrada y primeros rebotes propios
// de cada espacio. El resorte y la compuerta no se parecen a una sala y tienen su propio cálculo.
namespace gsc
{
namespace
{
// Dos cabezales cruzados sobre una línea corta. Suficiente dentro de una reverb, que difumina la modulación.
class OctaveUp
{
public:
    void prepare (double sr, float seconds) { window = (float) (sr * seconds); line.prepare ((int) window + 16); }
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

struct Diffuser
{
    DelayLine line; int len = 1;
    void prepare (int most) { line.prepare (most); }
    void reset() noexcept { line.reset(); }
    float operator() (float x, float g) noexcept { const float d = line.at (len - 1), u = x + g * d; line.push (u); return d - g * u; }
};

// Muelle: cadena de paso-todos que retrasa más cuanto más agudo, dentro de un lazo. De ahí el «piu» al golpearlo.
class Spring
{
public:
    static constexpr int stages = 72;
    void prepare (double rate) { sr = rate; stretch = std::clamp ((int) std::lround (rate / 8800.0), 2, 24); state.assign ((size_t) (stages * stretch), 0.0f); loop.prepare ((int) (rate * 0.09)); }
    void reset() noexcept { std::fill (state.begin(), state.end(), 0.0f); loop.reset(); at = 0; top.reset(); edge.reset(); floor.reset(); }
    void set (float ms, float a, float seconds, double hz) noexcept
    {
        coef = a; length = (float) (ms * 0.001 * sr); const float trip = ms * 0.001f + 0.010f; back = -std::min (0.95f, std::pow (10.0f, -3.0f * trip / seconds));
        const auto keep = [] (Biquad& f, const Biquad& to) { f.b0 = to.b0; f.b1 = to.b1; f.b2 = to.b2; f.a1 = to.a1; f.a2 = to.a2; }; Biquad b;
        b.lowpass (hz, 0.8, sr); keep (top, b); b.lowpass (hz * 1.08, 1.1, sr); keep (edge, b); floor.set (90, sr);
    }
    float operator() (float x, float wobble) noexcept
    {
        float y = x + back * loop.read (length + wobble);
        float* m = state.data() + at * stages; if (++at == stretch) at = 0;
        for (int i = 0; i < stages; ++i) { const float o = coef * y + m[i]; m[i] = y - coef * o; y = o; }
        y = floor.hp (y); loop.push (std::abs (y) < 1.0f ? y : std::copysign (1.0f, y) + fastTanh (y - std::copysign (1.0f, y)));
        return edge (top (y));
    }
private:
    double sr = 48000; int stretch = 5, at = 0; std::vector<float> state; DelayLine loop; Biquad top, edge; OnePole floor; float coef = 0.6f, length = 1, back = 0;
};

class Reverb final : public Block
{
public:
    using Block::Block;
    bool hasTail() const noexcept override { return true; }
private:
    enum { pType, pDecay, pPre, pTone, pLowCut, pShimmer, pMod, pMix };
    enum { room, plate, hall, sky, spring, chamber, cloud, gate };
    static constexpr size_t N = 16;
    struct Space { float size, spread, diffusion, bright, early, earlySize, body, mod; };       // body: cuánto entra directo a la cola
    static constexpr std::array<Space, 8> spaces { {
        { 0.55f, 0.70f, 0.64f, 0.95f, 0.55f, 0.55f, 0.85f, 0.7f }, { 0.92f, 0.80f, 0.74f, 1.45f, 0.00f, 0.50f, 1.00f, 0.8f }, { 1.15f, 1.90f, 0.70f, 0.95f, 0.40f, 1.50f, 0.90f, 1.0f },
        { 1.55f, 2.60f, 0.74f, 0.90f, 0.12f, 1.70f, 1.00f, 1.5f }, { 1.00f, 0.60f, 0.60f, 1.00f, 0.00f, 1.00f, 1.00f, 1.0f }, { 0.84f, 1.10f, 0.70f, 0.72f, 0.38f, 0.80f, 0.95f, 0.8f },
        { 2.30f, 5.20f, 0.78f, 0.75f, 0.00f, 1.00f, 1.00f, 2.2f }, { 0.50f, 0.90f, 0.70f, 1.10f, 0.00f, 1.00f, 1.00f, 0.0f } } };
    static constexpr std::array<float, N> baseMs { 21.1f, 23.9f, 26.3f, 28.7f, 31.9f, 34.3f, 37.9f, 41.3f, 44.9f, 48.7f, 52.9f, 57.1f, 61.7f, 66.9f, 72.1f, 78.3f };
    static constexpr std::array<std::array<float, 4>, 2> diffuseMs { { { 1.93f, 3.11f, 4.73f, 7.39f }, { 2.07f, 2.89f, 5.11f, 6.97f } } };
    static constexpr std::array<std::array<float, 9>, 2> earlyMs { { { 4.3f, 7.9f, 11.7f, 15.1f, 20.3f, 26.9f, 33.1f, 41.7f, 52.3f }, { 5.1f, 8.7f, 10.9f, 16.7f, 21.9f, 25.1f, 35.9f, 43.3f, 49.7f } } };
    static constexpr std::array<std::array<float, 9>, 2> earlyGain { { { 0.62f, -0.50f, 0.46f, 0.40f, -0.36f, 0.30f, -0.25f, 0.21f, 0.16f }, { -0.58f, 0.52f, 0.44f, -0.41f, 0.34f, -0.31f, 0.25f, 0.20f, -0.17f } } };
    static constexpr int kTaps = 72, kPlate = 20;

    void doPrepare() override
    {
        for (auto& l : pre) l.prepare ((int) (sr * 0.32));
        for (auto& l : line) l.prepare ((int) (sr * 0.2));
        for (auto& ch : diffuse) for (auto& d : ch) d.prepare ((int) (sr * 0.045));
        for (auto& l : burst) l.prepare ((int) (sr * 0.62));
        octave[0].prepare (sr, 0.085f); octave[1].prepare (sr, 0.071f); for (auto& s : springs) s.prepare (sr);
        std::mt19937 rng (31); for (auto& ch : tapAt) for (size_t i = 0; i < ch.size(); ++i) ch[i] = ((float) i + (float) (rng() % 1000) / 1000.0f) / (float) kTaps;
        for (auto& ch : tapSign) for (auto& s : ch) s = rng() & 1 ? 1.0f : -1.0f;
    }
    void clearTail() noexcept
    {
        for (auto& l : line) l.reset(); for (auto& ch : diffuse) for (auto& d : ch) d.reset(); for (auto& l : burst) l.reset(); for (auto& f : damp) f.reset(); for (auto& o : octave) o.reset();
        for (auto& s : springs) s.reset(); for (auto& f : lowCut) f.reset(); for (auto& f : shimmerLp) f.reset(); for (auto& f : shimmerHp) f.reset(); for (auto& f : colour) f.reset(); smear = {};
    }
    void doReset() noexcept override
    {
        for (auto& l : pre) l.reset(); clearTail(); lfo.phase = 0; drift.phase = 0; mix.snap (v[pMix] * 0.01f); preNow = preWant(); shown = (int) v[pType];
    }
    float preWant() const noexcept { return std::max (1.0f, v[pPre] * 0.001f * (float) sr); }
    void update() noexcept override
    {
        const int kind = std::clamp ((int) v[pType], 0, 7); if (kind != shown) { shown = kind; clearTail(); }
        const auto& sp = spaces[(size_t) kind]; const double hz = std::min (18000.0, 1500.0 * std::pow (9.0, v[pTone] * 0.1) * sp.bright);
        for (size_t i = 0; i < N; ++i) { len[i] = baseMs[i] * sp.size * 0.001f * (float) sr; gain[i] = std::pow (10.0f, -3.0f * (len[i] / (float) sr) / v[pDecay]); damp[i].set (hz, sr); }
        for (size_t ch = 0; ch < 2; ++ch)
        {
            for (size_t i = 0; i < 4; ++i) diffuse[ch][i].len = std::max (2, (int) (diffuseMs[ch][i] * sp.spread * 0.001f * (float) sr));
            for (size_t i = 0; i < 9; ++i) earlyAt[ch][i] = earlyMs[ch][i] * sp.earlySize * 0.001f * (float) sr;
            lowCut[ch].set (v[pLowCut], sr); shimmerLp[ch].set (5600, sr); shimmerHp[ch].set (260, sr); colour[ch].set (std::min (18000.0, hz * 1.4), sr);
        }
        const double top = 2300 + 260 * v[pTone]; const float s = std::min (v[pDecay], 8.0f);
        springs[0].set (37.3f, 0.62f, s, top); springs[1].set (43.9f, 0.57f, s, top * 0.95); springs[2].set (52.1f, 0.66f, s, top * 1.04);
        burstLen = (0.10f + 0.45f * (1.0f - std::exp (-v[pDecay] / 2.5f))) * (float) sr;
        lfo.set (0.37, sr); drift.set (0.131, sr);
    }
    static void hadamard (std::array<float, N>& a) noexcept
    {
        for (size_t h = 1; h < N; h *= 2) for (size_t i = 0; i < N; i += h * 2) for (size_t j = i; j < i + h; ++j) { const float x = a[j], y = a[j + h]; a[j] = x + y; a[j + h] = x - y; }
        for (auto& x : a) x *= 0.25f;
    }
    static float safe (float x) noexcept { return std::abs (x) < 1.0f ? x : std::copysign (1.0f, x) + fastTanh (x - std::copysign (1.0f, x)); }

    void process (Signal& s) noexcept override
    {
        const int kind = std::clamp ((int) v[pType], 0, 7); const auto& sp = spaces[(size_t) kind];
        const float mod = v[pMod] * 0.00010f * sp.mod * (float) sr, shimmer = v[pShimmer] * 0.0075f, trim = dbToGain (trims::reverb[(size_t) kind]);
        const float w0 = mix.current, w1 = v[pMix] * 0.01f, step = (w1 - w0) / (float) s.n; mix.snap (w1);
        const float preTarget = preWant();
        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance(); drift.advance();
            preNow += 0.0005f * (preTarget - preNow);
            pre[0].push (lowCut[0].hp (s.L[i] * feed)); pre[1].push (lowCut[1].hp (s.R[i] * feed));
            std::array<float, 2> x { pre[0].read (preNow), pre[1].read (preNow) }, out {};
            if (kind == spring)
            {
                const float in = 0.5f * (x[0] + x[1]), sway = 0.4f * mod;
                const float a = springs[0] (in, sway * (1.0f + lfo.sine())), b = springs[1] (in, sway * (1.0f + lfo.sine (0.33))), c = springs[2] (in, sway * (1.0f + lfo.sine (0.66)));
                out = { a + 0.55f * c + 0.2f * b, b - 0.55f * c + 0.2f * a };
            }
            else
            {
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    float y = x[ch];
                    if (kind == plate) for (auto& m : smear[ch]) { const float o = -0.58f * y + m; m = y + 0.58f * o; y = o; }       // en una plancha los agudos llegan antes
                    for (auto& d : diffuse[ch]) y = d (y, sp.diffusion);
                    x[ch] = y;
                }
                if (kind == gate)
                {
                    for (size_t ch = 0; ch < 2; ++ch)
                    {
                        burst[ch].push (x[ch]); float y = 0;
                        for (size_t k = 0; k < (size_t) kTaps; ++k) { const float t = tapAt[ch][k], shape = t < 0.86f ? 0.8f + 0.3f * t : (1.0f - t) * 7.5f; y += tapSign[ch][k] * shape * burst[ch].at ((int) (t * burstLen)); }
                        out[ch] = colour[ch].lp (y) * 0.16f;
                    }
                }
                else
                {
                    std::array<float, N> y;
                    const float turn = lfo.sine(), quarter = lfo.sine (0.25), slow = 0.6f * drift.sine();
                    for (size_t k = 0; k < N; ++k)
                    {
                        const float swing = (k & 1 ? quarter : turn) * (k & 2 ? 1.0f : -1.0f) + (k & 4 ? slow : -slow);
                        y[k] = damp[k].lp (line[k].read (len[k] + mod * (1.7f + swing))) * gain[k];
                    }
                    if (shimmer > 0.0f) for (size_t ch = 0; ch < 2; ++ch)
                    {
                        // La octava sustituye parte de dos líneas en vez de sumarse, para que el lazo no gane energía.
                        const float up = shimmerHp[ch].hp (shimmerLp[ch].lp (octave[ch] (0.7071f * (y[ch] + y[ch + 2]))));
                        y[ch] = lerp (y[ch], up, shimmer); y[ch + 2] = lerp (y[ch + 2], up, shimmer); y[ch + 4] = lerp (y[ch + 4], up, shimmer * 0.5f);
                    }
                    for (size_t ch = 0; ch < 2; ++ch) out[ch] = 0.34f * (y[ch] - y[ch + 2] + y[ch + 4] - y[ch + 6] + y[ch + 8] - y[ch + 10] + y[ch + 12] - y[ch + 14]);
                    hadamard (y);
                    for (size_t k = 0; k < N; ++k) line[k].push (safe (y[k] + (k & 2 ? -0.42f : 0.42f) * sp.body * x[k & 1]));
                    if (sp.early > 0) for (size_t ch = 0; ch < 2; ++ch)
                    {
                        float e = 0; for (size_t k = 0; k < 9; ++k) e += earlyGain[ch][k] * pre[k & 1 ? 1 - ch : ch].read (preNow + earlyAt[ch][k]);
                        out[ch] += sp.early * colour[ch].lp (e);
                    }
                }
            }
            // Hasta la mitad del recorrido la señal directa no baja: así subir la mezcla no quita ataque.
            const float m = w0 + step * (float) (i + 1);
            const float dry = lerp (1.0f, std::min (1.0f, 2.0f * (1.0f - m)), feed), wet = std::min (1.0f, 2.0f * m) * 1.6f * trim;
            wetPeak = std::max (wetPeak, std::max (std::abs (out[0]), std::abs (out[1])) * wet);
            s.L[i] = s.L[i] * dry + out[0] * wet; s.R[i] = s.R[i] * dry + out[1] * wet;
        }
        s.stereo = true;
    }
    std::array<DelayLine, 2> pre, burst; std::array<DelayLine, N> line; std::array<std::array<Diffuser, 4>, 2> diffuse;
    std::array<OnePole, N> damp; std::array<OnePole, 2> lowCut, shimmerLp, shimmerHp, colour; std::array<OctaveUp, 2> octave; std::array<Spring, 3> springs; Lfo lfo, drift; Ramp mix;
    std::array<std::array<float, kPlate>, 2> smear {}; std::array<std::array<float, 9>, 2> earlyAt {}; std::array<std::array<float, kTaps>, 2> tapAt {}, tapSign {};
    std::array<float, N> len {}, gain {}; float preNow = 1, burstLen = 1; int shown = 0;
};
} // namespace

std::vector<BlockType> reverbBlocks()
{
    return {
        withModels ({ "reverb", "Reverb", "Reverb", "Salas, planchas, resortes y nubes. Brillo añade una octava arriba que crece con la cola.", Group::time, FileKind::none,
          { { "tipo", "Espacio", 0, 3, 1, Unit::choice, 0, {} }, { "decaimiento", "Decaimiento", 0.2f, 20, 2.2f, Unit::seconds, 3 },
            { "predelay", "Predelay", 0, 200, 15, Unit::ms, 40 }, { "tono", "Tono", 0, 10, 5 }, { "corte_bajo", "Corte bajo", 20, 1000, 160, Unit::hz, 200 },
            { "brillo", "Brillo", 0, 100, 0, Unit::percent }, { "modulacion", "Modulación", 0, 10, 3 }, { "mezcla", "Mezcla", 0, 100, 20, Unit::percent } }, maker<Reverb>() },
          { { "Cuarto", "Lexicon", "PCM 70", "Cercana, con rebotes claros.", 0xff3d4a63, 0xff8fb7ff },
            { "Placa", "EMT", "140", "Plancha de acero: densa y brillante desde el primer instante.", 0xff56606b, 0xffcfe4f5 },
            { "Sala", "Lexicon", "480L", "Sala grande que tarda en abrirse.", 0xff2f3f66, 0xff86a8ff },
            { "Cielo", "Strymon", "BigSky", "Enorme y suave. Sube Brillo para el coro de octavas.", 0xff27466b, 0xff7fd0ff },
            { "Resorte", "Fender", "’63 Reverb (muelle Accutronics)", "Gotea y salpica al atacar.", 0xff7a6a48, 0xffffd58a },
            { "Cámara", "EMI", "Cámara de eco de Abbey Road", "Cuarto de azulejo: cálida y pareja.", 0xff5b4a3c, 0xffffc79a },
            { "Nube", "Eventide", "Blackhole", "No parece un lugar real. Para fondos larguísimos.", 0xff3a2f5e, 0xffb79bff },
            { "Compuerta", "AMS", "RMX16 NonLin", "Estalla y se corta de golpe. Decaimiento es la duración.", 0xff4b2f45, 0xffff8fd0 } }, "tipo", "Espacio"),
    };
}
} // namespace gsc
