#include "Blocks.h"
#include "Shape.h"

namespace gsc
{
namespace
{
// Ocho maneras de repetir. Las digitales cambian de tiempo con un fundido; las de cinta, disco y cubetas deslizan la afinación, como los aparatos reales.
class Delay final : public Block
{
public:
    using Block::Block;
    bool hasTail() const noexcept override { return true; }
private:
    enum { pMode, pSync, pTime, pFeedback, pLowCut, pHighCut, pMod, pMix };
    enum { digital, tape, pingPong, bucket, dark, space, disc, reversed };
    // Techo de agudos, vaivén propio, saturación, asimetría y golpe de graves del cabezal.
    struct Machine { float top, wow, flutter, drive, skew, bump; bool glides; };
    static constexpr std::array<Machine, 8> machines { {
        { 20000, 0, 0, 0, 0, 0, false }, { 6500, 0.00022f, 0.000035f, 0.85f, 0.05f, 2.2f, true }, { 20000, 0, 0, 0, 0, 0, false }, { 4300, 0.00016f, 0, 0.70f, 0.12f, 0.8f, true },
        { 2700, 0.00005f, 0, 0.75f, 0.10f, 1.2f, true }, { 5400, 0.00028f, 0.000045f, 0.95f, 0.06f, 2.6f, true }, { 4600, 0.00018f, 0.000060f, 1.05f, 0.14f, 1.4f, true }, { 20000, 0, 0, 0, 0, 0, false } } };
    static constexpr float maxMs = kDelayMaxMs;     // una blanca a 30 BPM
    const Machine& machine() const noexcept { return machines[(size_t) std::clamp ((int) v[pMode], 0, 7)]; }
    void doPrepare() override { for (auto& l : line) l.prepare ((int) (sr * maxMs * 0.001) + 1200); }
    void doReset() noexcept override
    {
        for (auto& l : line) l.reset();
        for (auto* set : { &lp, &hp, &second }) for (auto& f : *set) f.reset();
        for (auto& f : bump) f.reset();
        from = to = slewed = wantedSamples(); fade = 1.0f; lfo.phase = wow.phase = flutter.phase = 0; turn = 0; mix.snap (v[pMix] * 0.01f);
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
        const auto& m = machine(); const double top = std::min (v[pHighCut], m.top); Biquad b; b.peak (95, 0.8, m.bump, sr);
        for (size_t ch = 0; ch < 2; ++ch) { lp[ch].set (top, sr); second[ch].set (top * 1.5, sr); hp[ch].set (v[pLowCut], sr); bump[ch].b0 = b.b0; bump[ch].b1 = b.b1; bump[ch].b2 = b.b2; bump[ch].a1 = b.a1; bump[ch].a2 = b.a2; }
        lfo.set (0.55, sr); wow.set ((int) v[pMode] == disc ? 1.15 : 0.83, sr); flutter.set (6.7, sr);
    }
    void process (Signal& s) noexcept override
    {
        const int mode = std::clamp ((int) v[pMode], 0, 7); const auto& m = machine(); const bool coloured = m.drive > 0;
        const float want = wantedSamples(), fb = v[pFeedback] * 0.01f, mod = v[pMod] * 0.00045f * (float) sr, own = m.wow * (float) sr, quick = m.flutter * (float) sr;
        const float slew = 1.0f - std::exp (-1.0f / (0.12f * (float) sr)), fadeStep = 1.0f / (0.05f * (float) sr), still = SoftClip::at (m.skew);
        const float w0 = mix.current, w1 = v[pMix] * 0.01f, step = (w1 - w0) / (float) s.n; mix.snap (w1);
        const float span = std::min (want, 0.5f * maxMs * 0.001f * (float) sr);        // la reversa lee hasta el doble de su tramo
        if (fade >= 1.0f && std::abs (want - to) > 1.0f) { from = to; to = want; fade = 0.0f; }

        for (int i = 0; i < s.n; ++i)
        {
            lfo.advance(); wow.advance(); flutter.advance();
            slewed += slew * (want - slewed);
            fade = std::min (1.0f, fade + fadeStep);
            turn += 1.0f; if (turn >= span) turn = 0;
            const std::array<float, 2> in { s.L[i] * feed, s.R[i] * feed };
            std::array<float, 2> tap {}, heard {};
            const float sway = own * (2.0f + wow.sine() + 0.45f * wow.sine (0.37 + 0.2 * (double) lfo.sine())) + quick * (1.0f + flutter.sine());
            for (size_t ch = 0; ch < 2; ++ch)
            {
                const float wobble = mod * (1.0f + lfo.sine (0.25 * (double) ch)) + sway; const auto& l = line[ch];
                float y, extra = 0;
                if (mode == reversed)
                {
                    const float other = turn >= span * 0.5f ? turn - span * 0.5f : turn + span * 0.5f, w = std::sin ((float) kPi * turn / span), g = w * w;
                    y = l.read (2.0f * turn + 1.0f + wobble) * g + l.read (2.0f * other + 1.0f + wobble) * (1.0f - g);
                }
                else if (m.glides) y = l.read (slewed + wobble);
                else y = fade >= 1.0f ? l.read (to + wobble) : lerp (l.read (from + wobble), l.read (to + wobble), fade);
                if (mode == space) extra = 0.75f * l.read (slewed * 0.365f + wobble * 0.5f) + 0.65f * l.read (slewed * 0.693f + wobble * 0.75f);
                else if (mode == disc) extra = 0.6f * l.read (slewed * 0.25f + wobble * 0.4f) + 0.7f * l.read (slewed * 0.5f + wobble * 0.6f) + 0.6f * l.read (slewed * 0.75f + wobble * 0.8f);
                const auto colour = [&] (float x) { x = hp[ch].hp (lp[ch].lp (x)); if (! coloured) return x; return bump[ch] (second[ch].lp ((SoftClip::at (x * m.drive + m.skew) - still) / m.drive)); };
                if (mode == space || mode == disc) { y = colour (y + extra); heard[ch] = 0.72f * y; tap[ch] = 0.42f * y; }
                else tap[ch] = heard[ch] = colour (y);
            }
            if (mode == pingPong)
            {
                line[0].push (safe (0.5f * (in[0] + in[1]) + fb * tap[1]));
                line[1].push (safe (tap[0]));
            }
            else for (size_t ch = 0; ch < 2; ++ch) line[ch].push (safe (in[ch] + fb * tap[ch]));

            // Hasta la mitad del recorrido la señal directa no baja: así subir la mezcla no quita ataque.
            const float k = w0 + step * (float) (i + 1);
            const float dry = lerp (1.0f, std::min (1.0f, 2.0f * (1.0f - k)), feed), wet = std::min (1.0f, 2.0f * k);
            const float l = heard[0] * wet, r = heard[1] * wet;
            wetPeak = std::max (wetPeak, std::max (std::abs (l), std::abs (r)));
            s.L[i] = s.L[i] * dry + l; s.R[i] = s.R[i] * dry + r;
        }
        s.stereo = s.stereo || mode == pingPong || v[pMod] > 0.0f;
    }
    static float safe (float x) noexcept { return std::abs (x) < 1.0f ? x : 2.0f * fastTanh (x * 0.5f) + (x > 0 ? 0.068376f : -0.068376f); }

    std::array<DelayLine, 2> line; std::array<OnePole, 2> lp, hp, second; std::array<Biquad, 2> bump; Lfo lfo, wow, flutter; Ramp mix;
    float from = 0, to = 0, slewed = 0, fade = 1, turn = 0;
};

// ---------------------------------------------------------------------------------------------
// Octavador analógico: cuenta los cruces de la nota y da la vuelta a la onda cada uno o dos ciclos. Sigue notas sueltas, no acordes.
class Octaver final : public Block
{
public:
    using Block::Block;
private:
    enum { pOne, pTwo, pDry, pTone };
    void doPrepare() override {}
    void doReset() noexcept override { for (auto* f : { &in[0], &in[1], &out[0], &out[1], &cut }) f->reset(); up.reset(); down.reset(); high = false; count = 0; flip = {}; }
    void update() noexcept override
    {
        const auto keep = [] (Biquad& f, const Biquad& to) { f.b0 = to.b0; f.b1 = to.b1; f.b2 = to.b2; f.a1 = to.a1; f.a2 = to.a2; }; Biquad b;
        b.lowpass (190, 0.6, sr); keep (in[0], b); b.lowpass (420, 0.7, sr); keep (in[1], b); b.highpass (45, 0.7, sr); keep (cut, b);
        const double top = 180 * std::pow (7.0, v[pTone] * 0.1); b.lowpass (top, 0.54, sr); keep (out[0], b); b.lowpass (top, 1.31, sr); keep (out[1], b);
        up.set (1.5, 90, sr); down.set (1.5, 90, sr); turn = Envelope::coef (0.35, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono(); const float one = v[pOne] * 0.018f, two = v[pTwo] * 0.022f, dry = v[pDry] * 0.01f;
        for (int i = 0; i < s.n; ++i)
        {
            const float x = s.L[i], y = in[1] (in[0] (cut (x))), top = up (std::max (0.0f, y)), low = down (std::max (0.0f, -y));
            if (! high && y > top * 0.45f && y > 0.0004f) { high = true; count = (count + 1) & 3; } else if (high && y < -low * 0.45f) high = false;
            flip[0] += turn * ((count & 1 ? 1.0f : -1.0f) - flip[0]); flip[1] += turn * ((count & 2 ? 1.0f : -1.0f) - flip[1]);
            s.L[i] = x * dry + out[1] (out[0] (y * (flip[0] * one + flip[1] * flip[0] * flip[0] * two)));
        }
        s.copyLeft();
    }
    std::array<Biquad, 2> in, out; Biquad cut; Envelope up, down; bool high = false; int count = 0; std::array<float, 2> flip {}; float turn = 0.1f;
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
        withModels ({ "delay", "Delay", "Delay", "Repeticiones libres o sincronizadas con el tempo.", Group::time, FileKind::none,
          { { "modo", "Modo", 0, 2, 0, Unit::choice, 0, {} },
            { "figura", "Figura", 0, 7, 0, Unit::choice, 0, figureNames() },
            { "tiempo", "Tiempo", 20, 2000, 380, Unit::ms, 400 }, { "repeticiones", "Repeticiones", 0, 100, 32, Unit::percent },
            { "corte_bajo", "Corte bajo", 20, 1000, 120, Unit::hz, 180 }, { "corte_alto", "Corte alto", 800, 18000, 5200, Unit::hz, 4500 },
            { "modulacion", "Modulación", 0, 10, 0 }, { "mezcla", "Mezcla", 0, 100, 22, Unit::percent } }, maker<Delay>() },
          { { "Digital", "BOSS", "DD-3", "Repite sin cambiar el sonido.", 0xffa9adb3, 0xffcfe0ff },
            { "Cinta", "Maestro", "Echoplex EP-3", "Se ensucia y ondula en cada vuelta.", 0xff5c4b36, 0xffffc37a },
            { "Ping-pong", "TC Electronic", "2290", "Limpio, de un lado a otro.", 0xff2f4a6b, 0xff8cc0ff },
            { "Analógico", "Electro-Harmonix", "Deluxe Memory Man", "Cálido, con chorus en las repeticiones.", 0xff8a8f95, 0xffffb0a0 },
            { "Cubeta", "MXR", "Carbon Copy", "El más oscuro: se queda detrás de la guitarra.", 0xff1f5a3a, 0xff7dffb0 },
            { "Espacial", "Roland", "RE-201 Space Echo", "Tres cabezales de cinta a la vez. Tiempo es el último.", 0xff3c4a3a, 0xffb8ffa0 },
            { "Disco", "Binson", "Echorec 2", "Cuatro cabezales sobre un disco magnético, con válvulas.", 0xff6b5b2f, 0xffffe07a },
            { "Reversa", "BOSS", "DD-7 (modo Reverse)", "Devuelve lo tocado al revés.", 0xff4a3560, 0xffcaa0ff } }, "modo", "Modo"),
        withModels ({ "tono", "Transpositor", "Pitch", "Sube o baja la afinación. Añade unos 20 ms de latencia.", Group::pitch, FileKind::none,
          { { "semitonos", "Semitonos", -12, 12, -12, Unit::semitones }, { "cents", "Fino", -50, 50, 0, Unit::cents }, { "mezcla", "Mezcla", 0, 100, 50, Unit::percent } }, maker<Pitch>() },
          { { "Transpositor", "DigiTech", "Whammy", "Mueve la nota sin perder el ataque." } }),
        withModels ({ "octavador", "Octavador", "Oct", "Una y dos octavas abajo, para notas sueltas. No añade latencia.", Group::pitch, FileKind::none,
          { { "octava1", "Octava 1", 0, 100, 70, Unit::percent }, { "octava2", "Octava 2", 0, 100, 0, Unit::percent }, { "directo", "Directo", 0, 100, 80, Unit::percent }, { "tono", "Tono", 0, 10, 4 } }, maker<Octaver>() },
          { { "Octavador", "BOSS", "OC-2 Octave", "Suena a sintetizador. Se pierde con los acordes, igual que el original." } }),
    };
}
} // namespace gsc
