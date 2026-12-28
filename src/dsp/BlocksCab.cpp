#include "Blocks.h"
#include "Convolver.h"
#include "Trims.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <mutex>
#include <random>

// Cabinas calculadas, no medidas. Un altavoz real no es una curva suave: el cono se parte en decenas de resonancias estrechas,
// el micrófono oye también a los altavoces vecinos, el rebote del suelo y la onda trasera, y todo eso ocurre en una sala.
namespace gsc
{
namespace
{
struct Eq { double hz, q, db; };
struct Path { double ms, gain, hz; };           // otra llegada al micrófono: retraso, nivel y agudos que conserva
struct Speaker { double lowHz, lowQ, highHz, highQ; std::vector<Eq> bands; std::vector<Path> paths; unsigned seed; double rough; };

const std::array<Speaker, 12> speakers { {
    // Fender Deluxe Reverb: un solo altavoz y caja abierta
    { 88, 0.75, 5200, 0.85, { { 125, 1.3, 3.0 }, { 420, 1.0, -4.0 }, { 900, 2.0, -1.5 }, { 1600, 2.2, 1.5 }, { 2700, 1.6, 5.0 }, { 3900, 3.0, 2.5 }, { 6100, 4.0, -7.0 } },
      { { 1.55, -0.22, 900 }, { 3.70, 0.09, 2500 } }, 11, 1.0 },
    // Vox AC30: Alnico Blue, campana entre 2 y 4 kHz
    { 82, 0.80, 5600, 0.90, { { 118, 1.4, 3.5 }, { 380, 1.1, -3.0 }, { 760, 1.8, 1.0 }, { 1500, 2.0, -1.0 }, { 2350, 1.5, 5.5 }, { 3500, 2.6, 3.5 }, { 4700, 4.0, -3.0 }, { 7000, 3.0, -8.0 } },
      { { 0.62, 0.20, 2600 }, { 1.80, -0.20, 1000 }, { 4.10, 0.08, 2600 } }, 23, 1.15 },
    // Marshall 1960AX: Greenback, medios lanudos
    { 72, 0.95, 4700, 0.95, { { 108, 1.6, 4.5 }, { 310, 1.2, -2.5 }, { 560, 1.4, 1.5 }, { 1250, 1.8, -1.5 }, { 2100, 1.6, 4.0 }, { 3100, 2.4, 4.5 }, { 4300, 5.0, -4.0 }, { 6300, 3.0, -9.0 } },
      { { 0.48, 0.22, 2400 }, { 0.86, 0.15, 1900 }, { 5.20, 0.10, 2200 } }, 37, 1.1 },
    // Mesa Rectifier: Vintage 30 en caja grande y cerrada
    { 68, 1.05, 5000, 1.05, { { 98, 1.8, 5.0 }, { 400, 1.0, -4.5 }, { 800, 2.0, -1.0 }, { 1700, 1.6, 2.5 }, { 2900, 1.5, 5.5 }, { 4100, 2.8, 3.0 }, { 5300, 5.0, -5.0 }, { 7200, 3.0, -9.0 } },
      { { 0.52, 0.20, 2600 }, { 0.93, 0.14, 2000 }, { 5.60, 0.10, 2200 } }, 41, 1.2 },
    // Fender Twin: Jensen C12N, limpio y con brillo
    { 78, 0.80, 6200, 0.85, { { 115, 1.4, 2.5 }, { 450, 0.9, -3.5 }, { 1100, 1.8, -1.0 }, { 2500, 1.4, 4.0 }, { 4300, 2.2, 4.0 }, { 5600, 4.0, -2.0 }, { 7800, 3.0, -6.0 } },
      { { 0.66, 0.20, 3000 }, { 1.70, -0.18, 1000 }, { 3.90, 0.09, 2800 } }, 53, 1.0 },
    // Fender Bassman: cuatro de diez, rápidos y con ladrido
    { 84, 0.85, 5900, 0.85, { { 130, 1.4, 3.0 }, { 500, 1.0, -2.0 }, { 1000, 1.6, 1.5 }, { 2000, 1.5, 3.0 }, { 3300, 2.0, 4.5 }, { 5000, 3.0, 1.0 }, { 7000, 3.0, -7.0 } },
      { { 0.44, 0.24, 2900 }, { 0.78, 0.17, 2300 }, { 1.60, -0.16, 1000 }, { 4.00, 0.08, 2600 } }, 67, 1.1 },
    // Roland JC-120: respuesta ancha y limpia
    { 74, 0.75, 6800, 0.80, { { 110, 1.2, 2.0 }, { 350, 1.0, -2.5 }, { 900, 1.4, -1.5 }, { 2200, 1.3, 2.5 }, { 4000, 1.6, 4.0 }, { 6000, 2.5, 1.0 }, { 9000, 2.0, -5.0 } },
      { { 0.60, 0.18, 3400 }, { 1.60, -0.14, 1000 } }, 71, 0.85 },
    // Marshall 1960A: G12T-75, medios hundidos y punta arriba
    { 70, 1.00, 5400, 1.00, { { 104, 1.7, 5.0 }, { 480, 0.9, -5.0 }, { 1300, 1.6, -1.5 }, { 2600, 1.6, 4.0 }, { 4200, 2.0, 5.0 }, { 5800, 4.0, -4.0 }, { 7500, 3.0, -8.0 } },
      { { 0.48, 0.21, 2600 }, { 0.86, 0.15, 2000 }, { 5.20, 0.10, 2200 } }, 83, 1.15 },
    // Hiwatt SE4123: Fane, firme y claro
    { 70, 0.95, 5700, 0.90, { { 100, 1.5, 3.5 }, { 340, 1.1, -2.0 }, { 800, 1.6, 1.0 }, { 1800, 1.5, 2.0 }, { 3000, 1.6, 4.0 }, { 4600, 2.6, 2.0 }, { 6600, 3.0, -7.0 } },
      { { 0.50, 0.20, 2700 }, { 0.90, 0.14, 2100 }, { 5.50, 0.09, 2300 } }, 97, 0.95 },
    // Orange PPC212: caja cerrada y Vintage 30, medios gruesos
    { 76, 1.05, 4800, 1.00, { { 112, 1.7, 4.5 }, { 330, 1.1, -2.0 }, { 700, 1.4, 2.5 }, { 1600, 1.6, 2.0 }, { 2700, 1.7, 4.5 }, { 4000, 3.0, 1.5 }, { 5400, 4.0, -5.0 }, { 7000, 3.0, -8.0 } },
      { { 0.58, 0.21, 2400 }, { 4.60, 0.10, 2200 } }, 101, 1.1 },
    // Fender Tweed Deluxe: P12R pequeño, cartón y calor
    { 94, 0.80, 4600, 0.85, { { 140, 1.3, 4.0 }, { 480, 1.0, -1.5 }, { 950, 1.6, 2.0 }, { 1900, 1.6, 3.0 }, { 3000, 2.0, 4.0 }, { 4400, 3.0, -2.0 }, { 6200, 3.0, -8.0 } },
      { { 1.40, -0.26, 900 }, { 3.40, 0.10, 2300 } }, 113, 1.25 },
    // Ampeg SVT-810E: ocho de diez para bajo
    { 52, 0.90, 4200, 0.80, { { 75, 1.4, 3.0 }, { 160, 1.2, 1.5 }, { 420, 1.0, -3.5 }, { 900, 1.4, 1.0 }, { 2000, 1.5, 3.5 }, { 3200, 2.4, 2.0 }, { 5000, 3.0, -8.0 } },
      { { 0.40, 0.24, 2300 }, { 0.72, 0.18, 1900 }, { 1.05, 0.13, 1500 }, { 5.90, 0.08, 1800 } }, 127, 1.0 },
} };

// Lo que cada micrófono cambia respecto al dinámico de siempre, que ya va en la curva de cada cabina.
struct Mic { double lowHz, lowDb, midHz, midQ, midDb, highHz, highDb; };
constexpr std::array<Mic, 6> mics { {
    { 150, 0, 3000, 1, 0, 8000, 0 }, { 180, 2.5, 4200, 0.7, -4.5, 8000, -3.0 }, { 140, 2.0, 2200, 0.8, -1.5, 5500, 1.5 },
    { 120, 2.5, 3800, 0.8, -3.5, 9000, 4.0 }, { 110, 3.0, 3000, 0.7, -2.5, 10000, 5.5 }, { 180, 1.4, 4200, 0.7, -2.2, 8000, -1.0 },
} };

void normaliseEnergy (std::vector<float>& ir, double sr)
{
    // Ganancia media igual a 1 entre 150 Hz y 4 kHz, para que cambiar de cabina no cambie el volumen.
    double sum = 0; int count = 0;
    const int used = std::min ((int) ir.size(), (int) (sr * 0.04));
    for (double f = 150; f < 4000; f *= 1.12, ++count)
    {
        double re = 0, im = 0;
        for (int i = 0; i < used; ++i) { const double w = 2 * kPi * f * i / sr; re += ir[(size_t) i] * std::cos (w); im -= ir[(size_t) i] * std::sin (w); }
        sum += re * re + im * im;
    }
    const double g = 1.0 / std::sqrt (std::max (sum / std::max (count, 1), 1e-12));
    for (auto& x : ir) x = (float) (x * g);
}

std::vector<float> makeSpeaker (const Speaker& sp, double sr)
{
    const auto size = (size_t) (sr * 0.045);
    std::vector<float> ir (size, 0.0f); ir[0] = 1.0f;
    std::vector<Biquad> chain (sp.bands.size() + 4);
    chain[0].highpass (sp.lowHz, sp.lowQ, sr); chain[1].lowpass (sp.highHz, sp.highQ, sr); chain[2].lowpass (sp.highHz * 1.25, 0.6, sr); chain[3].highpass (sp.lowHz * 0.6, 0.6, sr);
    for (size_t i = 0; i < sp.bands.size(); ++i) chain[i + 4].peak (sp.bands[i].hz, sp.bands[i].q, sp.bands[i].db, sr);
    // Modos del cono: resonancias estrechas repartidas de 300 Hz a 9 kHz, cada vez más juntas y marcadas.
    std::mt19937 rng (sp.seed); const auto random = [&] { return (double) (rng() % 100000) / 100000.0; };
    for (int i = 0; i < 46; ++i)
    {
        const double t = (i + random()) / 46.0, hz = 300 * std::pow (30.0, std::pow (t, 0.8)), sign = i & 1 ? 1.0 : -1.0;
        Biquad b; b.peak (hz, 5 + 15 * random(), sp.rough * sign * (1.2 + 3.4 * random()) * (0.45 + 0.75 * t), sr); chain.push_back (b);
    }
    for (auto& x : ir) for (auto& f : chain) x = f (x);
    const auto direct = ir;
    for (const auto& path : sp.paths)
    {
        const auto at = (size_t) std::lround (path.ms * 0.001 * sr); OnePole soft, softer; soft.set (path.hz, sr); softer.set (path.hz * 1.6, sr);
        for (size_t i = at; i < size; ++i) ir[i] += (float) path.gain * softer.lp (soft.lp (direct[i - at]));
    }
    const auto fade = size / 4;
    for (size_t i = 0; i < fade; ++i) ir[size - 1 - i] *= (float) i / (float) fade;
    normaliseEnergy (ir, sr);
    return ir;
}

// Sala de grabación mediana: unos rebotes claros y una cola corta que se apaga antes en los agudos.
std::vector<float> makeRoom (double sr, unsigned seed)
{
    std::vector<float> ir ((size_t) (sr * 0.26), 0.0f); std::mt19937 rng (seed); const auto random = [&] { return (double) (rng() % 100000) / 50000.0 - 1.0; };
    for (int i = 0; i < 14; ++i) { const double ms = 3.5 + 32 * std::pow ((i + 0.5 + 0.45 * random()) / 14.0, 1.25); ir[(size_t) (ms * 0.001 * sr)] += (float) ((random() > 0 ? 1 : -1) * 0.75 * std::exp (-ms / 24)); }
    const double scale = std::sqrt (48000.0 / sr);
    for (size_t i = (size_t) (sr * 0.007); i < ir.size(); ++i) { const double t = (double) i / sr; ir[i] += (float) (0.055 * scale * random() * std::min (1.0, (t - 0.007) * 90) * std::pow (10.0, -3.0 * t / 0.34)); }
    OnePole high; high.set (130, sr); float z = 0;
    for (size_t i = 0; i < ir.size(); ++i) { const double t = (double) i / sr, hz = 1400 + 6200 * std::exp (-t / 0.05); z += (float) (1 - std::exp (-2 * kPi * hz / sr)) * (ir[i] - z); ir[i] = high.hp (z); }
    double energy = 0; for (float x : ir) energy += x * x;
    const auto g = (float) (1.0 / std::sqrt (std::max (energy, 1e-12))); for (float& x : ir) x *= g;
    const auto fade = ir.size() / 8; for (size_t i = 0; i < fade; ++i) ir[ir.size() - 1 - i] *= (float) i / (float) fade;
    return ir;
}

// Calcularlas cuesta unas décimas: se guardan por frecuencia de muestreo y las comparten todos los bloques.
struct Responses { std::array<std::vector<float>, 12> cab; std::array<std::vector<float>, 2> room; };
std::shared_ptr<const Responses> responsesFor (double sr)
{
    static std::mutex lock; static std::map<int, std::shared_ptr<const Responses>> made;
    const std::scoped_lock hold (lock); auto& r = made[(int) std::lround (sr)];
    if (r == nullptr)
    {
        auto fresh = std::make_shared<Responses>();
        for (size_t i = 0; i < speakers.size(); ++i) fresh->cab[i] = makeSpeaker (speakers[i], sr);
        fresh->room = { makeRoom (sr, 7), makeRoom (sr, 19) }; r = fresh;
    }
    return r;
}

class Cabinet final : public Block
{
public:
    using Block::Block;

    bool load (const std::filesystem::path& path, std::string& error) override
    {
        juce::AudioFormatManager formats; formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (juce::File (juce::String (path.wstring().c_str()))));
        if (reader == nullptr) { error = "No es un archivo de audio compatible"; return false; }
        if (reader->sampleRate < 8000 || reader->lengthInSamples < 8) { error = "La respuesta de cabina está vacía"; return false; }
        const auto wanted = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 0.5));
        juce::AudioBuffer<float> audio ((int) reader->numChannels, wanted);
        reader->read (&audio, 0, wanted, 0, true, true);
        const float peak = audio.getMagnitude (0, wanted);
        if (! (peak > 1.0e-6f) || ! std::isfinite (peak)) { error = "La respuesta de cabina no contiene señal"; return false; }

        userIr.assign (audio.getReadPointer (0), audio.getReadPointer (0) + wanted);
        // El silencio inicial solo añade latencia: se recorta hasta poco antes del primer transitorio.
        size_t start = 0;
        while (start < userIr.size() && std::abs (userIr[start]) < peak * 0.01f) ++start;
        userIr.erase (userIr.begin(), userIr.begin() + (std::ptrdiff_t) (start > 8 ? start - 8 : 0));
        userRate = reader->sampleRate;
        file = {};
        file.loaded = true;
        file.modelRate = userRate;
        file.detail = "IR · " + std::to_string ((int) std::lround (1000.0 * (double) userIr.size() / userRate)) + " ms";
        return true;
    }

    bool response (const std::vector<float>& hz, std::vector<float>& gain) const override
    {
        gain.assign (hz.size(), 0.0f);
        const auto ask = [this] (int i) { return param[(size_t) i].load (std::memory_order_relaxed); };
        if (! file.loaded && made == nullptr) return false;
        const auto& ir = file.loaded ? ownIr : made->cab[(size_t) std::clamp ((int) ask (pModel), 0, (int) speakers.size() - 1)];
        if (ir.empty()) return false;
        Tone f; design (f, ask (pLowCut), ask (pHighCut), ask (pMic), ask (pDistance), (int) ask (pMicType));
        const float comb = edge (ask (pMic)), late = edgeMs (ask (pMic));
        const auto used = std::min (ir.size(), (size_t) (sr * 0.03));
        for (size_t k = 0; k < hz.size(); ++k)
        {
            double re = 0, im = 0; const double w = 2 * kPi * hz[k] / sr;
            for (size_t i = 0; i < used; ++i) { re += ir[i] * std::cos (w * (double) i); im -= ir[i] * std::sin (w * (double) i); }
            double g = std::sqrt (re * re + im * im);
            for (auto& b : f) g *= b.magnitude (hz[k], sr);
            const double p = 2 * kPi * hz[k] * late * 0.001; g *= std::sqrt (1 + comb * comb + 2 * comb * std::cos (p)) / (1 + comb);
            gain[k] = (float) g;
        }
        return true;
    }

private:
    enum { pModel, pMic, pDistance, pLowCut, pHighCut, pComp, pLevel, pMicType, pRoom };
    using Tone = std::array<Biquad, 7>;
    static constexpr size_t own = speakers.size();
    int chunk() const noexcept override { return 64; }
    size_t selected() const noexcept { return file.loaded ? own : (size_t) std::clamp ((int) v[pModel], 0, (int) own - 1); }
    // Lejos del centro del cono, el borde cercano y el lejano llegan desfasados y abren una muesca.
    static float edge (float mic) noexcept { return 0.045f * mic; }
    static float edgeMs (float mic) noexcept { return 0.05f + 0.013f * mic; }

    void design (Tone& f, float low, float high, float mic, float distance, int kind) const noexcept
    {
        f[0].highpass (low, 0.707, sr); f[1].lowpass (high, 0.707, sr);
        f[2].highShelf (2400, -1.0 * mic + 2.0, sr, 0.5);          // del centro al borde del cono
        f[3].lowShelf (170, 2.5 - 0.6 * distance, sr, 0.7);        // efecto de proximidad
        if (file.loaded) return;                                   // una respuesta propia ya trae su micrófono
        const auto& m = mics[(size_t) std::clamp (kind, 0, (int) mics.size() - 1)];
        f[4].lowShelf (m.lowHz, m.lowDb, sr); f[5].peak (m.midHz, m.midQ, m.midDb, sr); f[6].highShelf (m.highHz, m.highDb, sr);
    }
    float levelGain() const noexcept
    {
        const float trim = file.loaded ? 0.0f : trims::cabina[(size_t) std::clamp ((int) v[pModel], 0, (int) own - 1)] + trims::micro[(size_t) std::clamp ((int) v[pMicType], 0, (int) mics.size() - 1)];
        return dbToGain (v[pLevel] + trim);
    }
    float roomGain() const noexcept { return file.loaded ? 0.0f : 0.85f * std::pow (v[pRoom] * 0.1f, 1.5f); }
    void doPrepare() override
    {
        made = responsesFor (sr); ownIr.clear();
        if (file.loaded)
        {
            ownIr = resampleOffline (userIr, userRate, sr);
            ownIr.resize (std::min (ownIr.size(), (size_t) (sr * 0.171)));     // 8192 muestras a 48 kHz
            normaliseEnergy (ownIr, sr);
        }
        for (size_t i = 0; i <= own; ++i)
        {
            const bool needed = file.loaded == (i == own); const auto& ir = i == own ? ownIr : made->cab[i];
            for (auto& c : conv[i]) { c = needed ? std::make_unique<Convolver>() : nullptr; if (c) c->load (ir.data(), (int) ir.size()); }
        }
        for (size_t ch = 0; ch < 2; ++ch) { room[ch] = file.loaded ? nullptr : std::make_unique<Convolver>(); if (room[ch]) room[ch]->load (made->room[ch].data(), (int) made->room[ch].size()); rim[ch].prepare ((int) (sr * 0.001)); }
        tmp.assign ((size_t) maxBlock, 0.0f); send.assign ((size_t) maxBlock, 0.0f); back.assign ((size_t) maxBlock, 0.0f);
    }
    void doReset() noexcept override
    {
        for (auto& pair : conv) for (auto& c : pair) if (c) c->reset();
        for (auto& c : room) if (c) c->reset();
        for (auto& ch : post) for (auto& f : ch) f.reset();
        for (auto& l : rim) l.reset();
        env.reset(); level.snap (levelGain()); air.snap (roomGain()); current = selected(); right = false; roomy = air.current > 0;
    }
    void update() noexcept override
    {
        Tone f; design (f, v[pLowCut], v[pHighCut], v[pMic], v[pDistance], (int) v[pMicType]);
        for (auto& ch : post) for (size_t i = 0; i < f.size(); ++i)
        { ch[i].b0 = f[i].b0; ch[i].b1 = f[i].b1; ch[i].b2 = f[i].b2; ch[i].a1 = f[i].a1; ch[i].a2 = f[i].a2; }
        env.set (12, 140, sr);
        if (selected() != current) { current = selected(); for (auto& c : conv[current]) if (c) c->reset(); level.snap (levelGain()); }
    }
    void process (Signal& s) noexcept override
    {
        auto& pair = conv[current];
        if (! pair[0]) return;
        if (s.stereo && ! right) { pair[1]->reset(); post[1] = post[0]; rim[1] = rim[0]; }
        right = s.stereo;
        const float comb = edge (v[pMic]), late = edgeMs (v[pMic]) * 0.001f * (float) sr, even = 1.0f / (1.0f + comb);
        for (size_t ch = 0; ch < (s.stereo ? 2u : 1u); ++ch)
        {
            float* x = ch == 0 ? s.L : s.R;
            pair[ch]->process (x, tmp.data(), s.n);
            for (int i = 0; i < s.n; ++i)
            {
                float y = tmp[(size_t) i]; rim[ch].push (y); y = (y + comb * rim[ch].read (late)) * even;
                for (auto& f : post[ch]) y = f (y);
                x[i] = y;
            }
        }
        // Compresión del altavoz: el cono cede con el nivel sostenido.
        const float amount = v[pComp] * 0.55f;
        level.run (levelGain(), s.n, [&] (int i, float g)
        {
            const float e = env (s.stereo ? std::max (std::abs (s.L[i]), std::abs (s.R[i])) : std::abs (s.L[i]));
            const float c = g * (1.0f + 0.06f * amount) / std::sqrt (1.0f + amount * e);
            s.L[i] *= c; if (s.stereo) s.R[i] *= c;
        });
        if (! s.stereo) s.copyLeft();

        const float want = roomGain(); if (want <= 0 && air.current <= 0) { roomy = false; return; }
        if (! roomy) { for (auto& c : room) if (c) c->reset(); roomy = true; }
        if (! room[0]) return;
        for (int i = 0; i < s.n; ++i) send[(size_t) i] = 0.5f * (s.L[i] + s.R[i]);
        const float from = air.current;
        for (size_t ch = 0; ch < 2; ++ch) { float* x = ch == 0 ? s.L : s.R; air.current = from; room[ch]->process (send.data(), back.data(), s.n); air.run (want, s.n, [&] (int i, float g) { x[i] += g * back[(size_t) i]; }); }
        s.stereo = true;
    }

    std::shared_ptr<const Responses> made;
    std::array<std::array<std::unique_ptr<Convolver>, 2>, speakers.size() + 1> conv; std::array<std::unique_ptr<Convolver>, 2> room;
    std::array<Tone, 2> post; std::array<DelayLine, 2> rim;
    std::vector<float> userIr, ownIr, tmp, send, back;
    double userRate = 48000;
    Envelope env; Ramp level, air;
    size_t current = 0; bool right = false, roomy = false;
};
} // namespace

std::vector<BlockType> cabBlocks()
{
    return {
        withModels ({ "cabina", "Cabina", "Cab", "Altavoz, micrófono y sala. Usa una cabina incluida o tu propia IR.", Group::cab, FileKind::ir,
          { { "modelo", "Modelo", 0, 3, 1, Unit::choice, 0, {} },
            { "micro", "Posición", 0, 10, 3 }, { "distancia", "Distancia", 0, 10, 4 }, { "corte_bajo", "Corte bajo", 20, 400, 70, Unit::hz, 90 },
            { "corte_alto", "Corte alto", 2000, 20000, 11000, Unit::hz, 7000 }, { "compresion", "Compresión", 0, 10, 3 },
            { "nivel", "Nivel", -20, 12, 0, Unit::dB },
            { "tipo_micro", "Micrófono", 0, 5, 0, Unit::choice, 0, { "Shure SM57", "Royer R-121", "Sennheiser MD 421", "Neumann U 87", "AKG C414", "SM57 + R-121" } },
            { "sala", "Sala", 0, 10, 2 } }, maker<Cabinet>() },
          { { "1×12 abierta", "Fender", "Deluxe Reverb 1×12", "Un altavoz y caja abierta: aire y poco grave.", 0xff8d9399, 0xffbfe4ff },
            { "2×12 combo", "Vox", "AC30, Celestion Alnico Blue", "Campana entre 2 y 4 kHz.", 0xff7a3b2b, 0xffffa35c },
            { "4×12 clásica", "Marshall", "1960AX, Celestion Greenback", "Medios lanudos para rock.", 0xffb58f3e, 0xffffc861 },
            { "4×12 moderna", "Mesa/Boogie", "Rectifier 4×12, Vintage 30", "Grande, cerrada y con golpe.", 0xff3b3f45, 0xffff6b4a },
            { "2×12 cristalina", "Fender", "Twin Reverb, Jensen C12N", "Limpia y brillante.", 0xff8d9399, 0xffbfe4ff },
            { "4×10 de paño", "Fender", "Bassman, Jensen P10R", "Rápida, con ladrido en los medios.", 0xffa57f45, 0xffffb95a },
            { "2×12 de hielo", "Roland", "JC-120", "Ancha y sin color.", 0xff5e666e, 0xffa9d8ff },
            { "4×12 punzante", "Marshall", "1960A, Celestion G12T-75", "Medios hundidos y filo arriba.", 0xffb58f3e, 0xffffc861 },
            { "4×12 firme", "Hiwatt", "SE4123, Fane", "Clara y con mucho margen.", 0xff2c2f35, 0xffd7dde6 },
            { "2×12 naranja", "Orange", "PPC212, Vintage 30", "Cerrada, de medios gruesos.", 0xffc9642a, 0xffff9550 },
            { "1×12 de paño", "Fender", "Tweed Deluxe, Jensen P12R", "Cartón y calor.", 0xffb08a4a, 0xffffc46b },
            { "8×10 de bajo", "Ampeg", "SVT-810E", "La nevera: para bajo.", 0xff3f5b73, 0xff8cc8ff } }, "modelo", "Modelo"),
    };
}
} // namespace gsc
