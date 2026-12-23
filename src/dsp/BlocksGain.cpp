#include "Blocks.h"
#include <juce_dsp/juce_dsp.h>

namespace gsc
{
namespace
{
// Sobremuestreo x4 para que los armónicos de la saturación no se doblen dentro de la banda audible.
class Oversampled4
{
public:
    void prepare (int maxBlock)
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlock);
    }
    void reset() noexcept { if (os) os->reset(); }
    template <class Fn>
    void run (float* x, int n, Fn&& fn) noexcept
    {
        juce::dsp::AudioBlock<float> io (&x, 1, (size_t) n);
        auto up = os->processSamplesUp (juce::dsp::AudioBlock<const float> (io));
        fn (up.getChannelPointer (0), (int) up.getNumSamples());
        os->processSamplesDown (io);
    }
private:
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

// Recorte de diodos: `hard` alto = codo más duro. Umbral ±1.
inline float diode (float x, float hard) noexcept
{
    const float a = std::abs (x);
    return x / std::pow (1.0f + std::pow (a, hard), 1.0f / hard);
}
inline float diode2 (float x) noexcept { return x / std::sqrt (1.0f + x * x); }
inline float diode4 (float x) noexcept { const float x2 = x * x; return x / std::sqrt (std::sqrt (1.0f + x2 * x2)); }

// ---------------------------------------------------------------------------------------------
class Boost final : public Block
{
public:
    using Block::Block;
private:
    void doPrepare() override { os.prepare (chunk()); }
    void doReset() noexcept override { os.reset(); low.reset(); high.reset(); gain.snap (dbToGain (v[0])); }
    void update() noexcept override { low.lowShelf (140, v[1], sr); high.highShelf (2600, v[2], sr); }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        gain.run (dbToGain (v[0]), s.n, [&] (int i, float g) { s.L[i] = high (low (s.L[i])) * g; });
        // El amplificador operacional se queda sin margen cerca del fondo de escala.
        os.run (s.L, s.n, [] (float* x, int n) { for (int i = 0; i < n; ++i) x[i] = 1.6f * diode4 (x[i] / 1.6f); });
        s.copyLeft();
    }
    Oversampled4 os; Biquad low, high; Ramp gain;
};

// ---------------------------------------------------------------------------------------------
// Overdrive con recorte suave en la realimentación: los graves pasan limpios y los medios saturan.
class Overdrive final : public Block
{
public:
    using Block::Block;
private:
    void doPrepare() override { os.prepare (chunk()); }
    void doReset() noexcept override { os.reset(); pre.reset(); post.reset(); toneLp.reset(); dc.reset(); level.snap (target()); drive.snap (amount()); }
    float target() const noexcept { return dbToGain (v[2] - 1.5f); }
    float amount() const noexcept { return std::pow (10.0f, lerp (0.35f, 2.0f, v[0] * 0.1f)); }
    void update() noexcept override
    {
        const double hi = sr * 4;
        pre.set (lerp (720.0f, 180.0f, v[3] * 0.1f), hi);
        post.set (5600.0 - 330.0 * v[0], hi);
        toneLp.set (700.0 * std::pow (11.0, v[1] * 0.1), sr);
        dc.highpass (28, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            drive.run (amount(), n, [&] (int i, float g)
            {
                constexpr float T = 0.13f;
                const float d = pre.hp (x[i]) * g / T;
                const float y = T * (diode2 (d + 0.12f) - 0.1191f);
                x[i] = x[i] * 0.8f + post.lp (y);
            });
        });
        level.run (target(), s.n, [&] (int i, float g) { s.L[i] = dc (toneLp.lp (s.L[i])) * g; });
        s.copyLeft();
    }
    Oversampled4 os; OnePole pre, post, toneLp; Biquad dc; Ramp level, drive;
};

// ---------------------------------------------------------------------------------------------
class Distortion final : public Block
{
public:
    using Block::Block;
private:
    void doPrepare() override { os.prepare (chunk()); }
    void doReset() noexcept override
    { os.reset(); pre.reset(); mid.reset(); slew.reset(); toneLp.reset(); low.reset(); dc.reset(); level.snap (target()); drive.snap (amount()); }
    float target() const noexcept { return dbToGain (v[2] - 3.0f); }
    float amount() const noexcept { return std::pow (10.0f, lerp (0.05f, 2.75f, v[0] * 0.1f)); }
    void update() noexcept override
    {
        const double hi = sr * 4;
        pre.set (110, hi); mid.peak (950, 0.6, 7, hi);
        slew.set (13000.0 * std::pow (0.4, v[0] * 0.1), hi);
        toneLp.set (650.0 * std::pow (18.0, v[1] * 0.1), sr);
        low.lowShelf (160, v[3] * 1.2 - 6.0, sr);
        dc.highpass (30, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            drive.run (amount(), n, [&] (int i, float g)
            {
                constexpr float T = 0.16f;
                x[i] = slew.lp (T * diode4 (mid (pre.hp (x[i])) * g / T));
            });
        });
        level.run (target(), s.n, [&] (int i, float g) { s.L[i] = dc (low (toneLp.lp (s.L[i]))) * g; });
        s.copyLeft();
    }
    Oversampled4 os; OnePole pre, slew, toneLp; Biquad mid, low, dc; Ramp level, drive;
};

// ---------------------------------------------------------------------------------------------
// Dos etapas de recorte en serie y un control de tono que mezcla un grave y un agudo, con hueco en medios.
class Fuzz final : public Block
{
public:
    using Block::Block;
private:
    void doPrepare() override { os.prepare (chunk()); }
    void doReset() noexcept override
    {
        os.reset(); for (auto* f : { &hp1, &hp2, &lp1, &lp2, &toneLow, &toneHigh }) f->reset();
        dc.reset(); level.snap (target()); drive.snap (amount());
    }
    float target() const noexcept { return dbToGain (v[2] + 1.5f); }
    float amount() const noexcept { return std::pow (10.0f, lerp (0.8f, 2.3f, v[0] * 0.1f)); }
    void update() noexcept override
    {
        const double hi = sr * 4;
        hp1.set (70, hi); hp2.set (90, hi); lp1.set (3200, hi); lp2.set (3600, hi);
        toneLow.set (430, sr); toneHigh.set (1150, sr); dc.highpass (32, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            drive.run (amount(), n, [&] (int i, float g)
            {
                constexpr float T = 0.15f;
                const float a = lp1.lp (diode2 (hp1.hp (x[i]) * g / T + 0.18f) - 0.1772f);
                x[i] = T * lp2.lp (diode2 (hp2.hp (a) * 9.0f));
            });
        });
        const float t = v[1] * 0.1f;
        level.run (target(), s.n, [&] (int i, float g)
        {
            const float x = s.L[i];
            s.L[i] = dc ((1.0f - t) * 1.25f * toneLow.lp (x) + t * 1.5f * toneHigh.hp (x)) * g;
        });
        s.copyLeft();
    }
    Oversampled4 os; OnePole hp1, hp2, lp1, lp2, toneLow, toneHigh; Biquad dc; Ramp level, drive;
};

// ---------------------------------------------------------------------------------------------
// Amplificador de válvulas simplificado: etapas de triodo con acoplos, control de tonos pasivo,
// etapa de potencia con caída de tensión (sag), presencia y profundidad.
struct Voice
{
    int stages;                          // etapas antes de la potencia
    std::array<float, 4> gain;           // ganancia de entrada de cada etapa
    std::array<float, 4> bias;           // asimetría de cada etapa
    std::array<float, 4> hp, lp;         // acoplos y capacidad de Miller, en Hz
    float bright;                        // refuerzo de agudos con la ganancia baja
    int stackAfter;                      // el control de tonos va después de esta etapa
    ToneStack::Parts stack;
    float stackMakeup, power, sagMs, presenceHz, depthHz, output;
};

const std::array<Voice, 4> voices { {
    // Cristal: limpio con mucho margen, medios recogidos.
    { 2, { 1.5f, 6.0f, 1, 1 }, { 0.14f, 0.20f, 0, 0 }, { 28, 45, 1, 1 }, { 14000, 11000, 1, 1 }, 0.55f, 1,
      { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 }, 5.2f, 1.15f, 60, 3400, 90, 1.6f },
    // Campana: medios agudos con brillo, rompe pronto.
    { 2, { 3.6f, 13.0f, 1, 1 }, { 0.22f, 0.34f, 0, 0 }, { 45, 95, 1, 1 }, { 15000, 12000, 1, 1 }, 0.45f, 1,
      { 220e3, 500e3, 22e3, 47e3, 220e-12, 33e-9, 33e-9 }, 4.2f, 1.7f, 45, 4200, 100, 0.50f },
    // Británico: tres etapas y medios al frente.
    { 3, { 3.4f, 9.0f, 5.0f, 1 }, { 0.20f, 0.38f, 0.20f, 0 }, { 60, 130, 90, 1 }, { 15000, 9000, 10000, 1 }, 0.5f, 3,
      { 220e3, 1e6, 25e3, 33e3, 470e-12, 22e-9, 22e-9 }, 3.2f, 1.6f, 38, 3300, 105, 0.33f },
    // Moderno: cuatro etapas, graves firmes a la entrada y golpe en la potencia.
    { 4, { 4.0f, 11.0f, 7.0f, 4.0f }, { 0.18f, 0.36f, 0.28f, 0.15f }, { 90, 190, 110, 60 }, { 13000, 7500, 7000, 9000 }, 0.35f, 4,
      { 250e3, 1e6, 25e3, 47e3, 500e-12, 22e-9, 22e-9 }, 3.4f, 1.3f, 26, 3000, 90, 0.28f },
} };

inline float triode (float x, float bias) noexcept
{
    // La mitad positiva recorta antes (corriente de rejilla) que la negativa (corte).
    const float y = x + bias;
    return (y > 0.0f ? fastTanh (y) : 1.25f * fastTanh (y * 0.8f)) - fastTanh (bias);
}

class Amp final : public Block
{
public:
    using Block::Block;
private:
    enum { pVoice, pGain, pBass, pMid, pTreble, pPresence, pDepth, pMaster, pSag, pLevel };
    void doPrepare() override { os.prepare (chunk()); hi = sr * 4; }
    void doReset() noexcept override
    {
        os.reset(); stack.reset(); presence.reset(); depth.reset(); dc.reset(); supply.reset(); brightLp.reset();
        for (auto& f : hp) f.reset();
        for (auto& f : lp) f.reset();
        gain.snap (gainPot()); master.snap (masterPot()); level.snap (dbToGain (v[pLevel]));
    }
    const Voice& voice() const noexcept { return voices[(size_t) std::clamp ((int) v[pVoice], 0, 3)]; }
    float gainPot() const noexcept { const float t = v[pGain] * 0.1f; return 0.012f + 0.988f * std::pow (t, 2.4f); }
    float masterPot() const noexcept { const float t = v[pMaster] * 0.1f; return 0.02f + 2.2f * t * t; }
    void update() noexcept override
    {
        const auto& a = voice();
        for (size_t i = 0; i < 4; ++i) { hp[i].set (a.hp[i], hi); lp[i].set (a.lp[i], hi); }
        const auto taper = [] (float x) { return std::pow (std::clamp ((double) x * 0.1, 0.0, 1.0), 2.0) * 0.99 + 0.005; };
        stack.set (a.stack, std::clamp (v[pTreble] * 0.1, 0.02, 0.98), std::clamp (v[pMid] * 0.1, 0.02, 0.98), taper (v[pBass]), hi);
        presence.highShelf (a.presenceHz, (v[pPresence] - 5.0) * 1.5, hi, 0.6);
        depth.lowShelf (a.depthHz, (v[pDepth] - 5.0) * 1.4, hi, 0.9);
        brightLp.set (1400, hi);
        dc.highpass (24, 0.707, sr);
        supply.set (4.0, a.sagMs * 4.0, hi);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        const auto& a = voice();
        const float sagAmount = v[pSag] * 0.075f;
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            const float m0 = master.current, mStep = (masterPot() - m0) / (float) n;
            master.current = masterPot();
            gain.run (gainPot(), n, [&] (int i, float pot)
            {
                float y = x[i];
                for (int st = 0; st < a.stages; ++st)
                {
                    const auto k = (size_t) st;
                    y = hp[k].hp (y) * a.gain[k];
                    if (st == 1)
                    {
                        const float dark = brightLp.lp (y);
                        y = dark * pot + (y - dark) * (pot + a.bright * std::sqrt (pot) * (1.0f - pot));
                    }
                    y = lp[k].lp (triode (y, a.bias[k]));
                    if (st + 1 == a.stackAfter) y = stack (y) * a.stackMakeup;
                }
                y = depth (presence (y)) * (m0 + mStep * (float) i) * a.power;
                const float sag = 1.0f / (1.0f + sagAmount * supply (std::abs (y)));
                x[i] = sag * diode2 (y);
            });
        });
        level.run (dbToGain (v[pLevel]) * a.output, s.n, [&] (int i, float g) { s.L[i] = dc (s.L[i]) * g; });
        s.copyLeft();
    }

    Oversampled4 os;
    double hi = 192000;
    std::array<OnePole, 4> hp, lp;
    OnePole brightLp; ToneStack stack; Biquad presence, depth, dc; Envelope supply;
    Ramp gain, master, level;
};
} // namespace

std::vector<BlockType> gainBlocks()
{
    const ParamInfo nivel { "nivel", "Nivel", -20, 12, 0, Unit::dB };
    return {
        { "boost", "Boost", "Boost", "Empuje limpio para la entrada del amplificador.", Group::gain, FileKind::none,
          { { "ganancia", "Ganancia", 0, 24, 6, Unit::dB }, { "graves", "Graves", -12, 12, 0, Unit::dB }, { "agudos", "Agudos", -12, 12, 0, Unit::dB } },
          maker<Boost>() },
        { "overdrive", "Overdrive", "Drive", "Saturación suave que respeta el ataque y adelanta los medios.", Group::gain, FileKind::none,
          { { "drive", "Drive", 0, 10, 4 }, { "tono", "Tono", 0, 10, 5 }, nivel, { "cuerpo", "Cuerpo", 0, 10, 2 } }, maker<Overdrive>() },
        { "distorsion", "Distorsión", "Dist", "Recorte duro con mucha ganancia.", Group::gain, FileKind::none,
          { { "drive", "Drive", 0, 10, 5 }, { "tono", "Tono", 0, 10, 6 }, nivel, { "graves", "Graves", 0, 10, 5 } }, maker<Distortion>() },
        { "fuzz", "Fuzz", "Fuzz", "Dos etapas de recorte y medios recogidos.", Group::gain, FileKind::none,
          { { "fuzz", "Fuzz", 0, 10, 6 }, { "tono", "Tono", 0, 10, 4.5f }, nivel }, maker<Fuzz>() },
        { "amp", "Amplificador", "Amp", "Amplificador de válvulas calculado. No es una captura.", Group::amp, FileKind::none,
          { { "voz", "Voz", 0, 3, 0, Unit::choice, 0, { "Cristal", "Campana", "Británico", "Moderno" } },
            { "ganancia", "Ganancia", 0, 10, 5 }, { "graves", "Graves", 0, 10, 5 }, { "medios", "Medios", 0, 10, 5 },
            { "agudos", "Agudos", 0, 10, 5 }, { "presencia", "Presencia", 0, 10, 5 }, { "profundidad", "Profundidad", 0, 10, 5 },
            { "master", "Máster", 0, 10, 5 }, { "sag", "Compresión", 0, 10, 4 }, { "nivel", "Nivel", -20, 12, 0, Unit::dB } },
          maker<Amp>() },
    };
}
} // namespace gsc
