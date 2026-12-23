#include "Blocks.h"
#include "Convolver.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <fstream>
#include "NAM/get_dsp.h"
// AudioDSPTools espera estas dos constantes de iPlug2.
namespace iplug { constexpr double PI = 3.14159265358979323846; }
constexpr int DEFAULT_BLOCK_SIZE = 1024;
// El contenedor de AudioDSPTools (zlib/MIT) adapta modelos de 48 kHz a otras frecuencias.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include "third_party/NeuralAmpModelerCore/Dependencies/AudioDSPTools/dsp/ResamplingContainer/ResamplingContainer.h"
#pragma clang diagnostic pop

namespace gsc
{
namespace
{
constexpr float kReferenceDbu = 12.0f;     // 0 dBFS dentro del motor equivale a +12 dBu
constexpr float kTargetLoudness = -18.0f;

// ---------------------------------------------------------------------------------------------
class Capture final : public Block
{
public:
    using Block::Block;

    bool load (const std::filesystem::path& path, std::string& error) override
    {
        try
        {
            std::ifstream in (path, std::ios::binary);
            if (! in) { error = "No se pudo abrir el archivo"; return false; }
            const auto json = nlohmann::json::parse (in);
            // La misma aproximación de tanh que usa el plugin oficial: inaudible y mucho más ligera.
            static const bool fast = [] { nam::activations::Activation::enable_fast_tanh(); return true; }();
            (void) fast;
            nam::DspLoadOptions options; options.prewarm = false;
            auto loaded = nam::get_dsp (json, options);
            if (loaded == nullptr) { error = "El modelo no se pudo interpretar"; return false; }
            if (loaded->NumInputChannels() != 1 || loaded->NumOutputChannels() != 1)
            { error = "Solo se admiten modelos de una entrada y una salida"; return false; }

            file = {};
            file.modelRate = loaded->GetExpectedSampleRate() > 0 ? loaded->GetExpectedSampleRate() : 48000.0;
            const auto text = [] (const nlohmann::json& j, const char* key) -> std::string
            { return j.contains (key) && j[key].is_string() ? j[key].get<std::string>() : std::string(); };
            file.detail = text (json, "architecture");
            if (json.contains ("metadata") && json["metadata"].is_object())
            {
                const auto& m = json["metadata"];
                file.title = text (m, "name");
                const auto gear = text (m, "gear_type");
                file.includesCab = gear.find ("cab") != std::string::npos;
                for (const auto& extra : { gear, text (m, "gear_make"), text (m, "gear_model"), text (m, "modeled_by") })
                    if (! extra.empty()) file.detail += " · " + extra;
            }
            loudness = loaded->HasLoudness() ? (float) loaded->GetLoudness() : kTargetLoudness;
            inputDbu = loaded->HasInputLevel() ? (float) loaded->GetInputLevel() : kReferenceDbu;
            file.calibrated = loaded->HasInputLevel();
            file.loaded = true;
            model = std::move (loaded);
            return true;
        }
        catch (const std::exception& e) { error = std::string ("Captura no válida: ") + e.what(); return false; }
    }

private:
    enum { pIn, pBass, pMid, pTreble, pPresence, pOut, pMix, pNormalise, pCalibrate };
    int chunk() const noexcept override { return kMaxBlockSize; }

    void doPrepare() override
    {
        input.assign ((size_t) maxBlock, 0.0f); output.assign ((size_t) maxBlock, 0.0f);
        if (model == nullptr) return;
        converter.reset();
        if (std::abs (file.modelRate - sr) < 1.0 || model->SupportsArbitrarySampleRate())
            model->Reset (sr, maxBlock);
        else
        {
            model->Reset (file.modelRate, (int) std::ceil (maxBlock * file.modelRate / sr) + 16);
            converter = std::make_unique<Converter> (file.modelRate);
            converter->Reset (sr, maxBlock);
        }
    }
    void doReset() noexcept override
    {
        for (auto* f : { &bass, &mid, &treble, &presence, &dc }) f->reset();
        in.snap (inGain()); out.snap (outGain()); mix.snap (v[pMix] * 0.01f);
    }
    float inGain() const noexcept { return dbToGain (v[pIn] + (v[pCalibrate] > 0.5f ? kReferenceDbu - inputDbu : 0.0f)); }
    float outGain() const noexcept { return dbToGain (v[pOut] + (v[pNormalise] > 0.5f ? kTargetLoudness - loudness : 0.0f)); }
    void update() noexcept override
    {
        bass.lowShelf (150, v[pBass], sr); mid.peak (650, 0.7, v[pMid], sr);
        treble.highShelf (2200, v[pTreble], sr); presence.peak (4200, 0.8, v[pPresence], sr); dc.highpass (12, 0.707, sr);
    }
    void process (Signal& s) noexcept override
    {
        if (model == nullptr) return;          // sin archivo, la señal pasa intacta
        s.toMono();
        in.run (inGain(), s.n, [&] (int i, float g) { input[(size_t) i] = s.L[i] * g; });
        float* ip = input.data(); float* op = output.data();
        if (converter)
            converter->ProcessBlock (&ip, &op, s.n, [this] (float** a, float** b, int n) { model->process (a, b, n); });
        else
            model->process (&ip, &op, s.n);

        const float m0 = mix.current, m1 = v[pMix] * 0.01f, step = (m1 - m0) / (float) s.n;
        mix.snap (m1);
        out.run (outGain(), s.n, [&] (int i, float g)
        {
            float y = output[(size_t) i];
            if (! std::isfinite (y)) y = 0.0f;
            y = presence (treble (mid (bass (dc (y))))) * g;
            s.L[i] = lerp (s.L[i], y, m0 + step * (float) (i + 1));
        });
        s.copyLeft();
    }

    using Converter = dsp::ResamplingContainer<float, 1, 12>;
    std::unique_ptr<nam::DSP> model;
    std::unique_ptr<Converter> converter;
    float loudness = kTargetLoudness, inputDbu = kReferenceDbu;
    std::vector<float> input, output;
    Biquad bass, mid, treble, presence, dc;
    Ramp in, out, mix;
};

// ---------------------------------------------------------------------------------------------
// Cabinas propias: respuestas de fase mínima generadas con filtros. No proceden de mediciones de marcas.
struct Eq { double hz, q, db; };
struct Speaker { double lowHz, lowQ, highHz, highQ; std::vector<Eq> bands; double reflectionMs, reflection; };
const std::array<Speaker, 4> speakers { {
    { 88, 0.75, 5200, 0.85, { { 125, 1.3, 3.0 }, { 420, 1.0, -4.0 }, { 900, 2.0, -1.5 }, { 1600, 2.2, 1.5 }, { 2700, 1.6, 5.5 }, { 3900, 3.0, 3.0 }, { 6100, 4.0, -7.0 } }, 1.10, 0.10 },
    { 82, 0.80, 5600, 0.90, { { 118, 1.4, 3.5 }, { 380, 1.1, -3.0 }, { 760, 1.8, 1.0 }, { 1500, 2.0, -1.0 }, { 2350, 1.5, 6.0 }, { 3500, 2.6, 3.5 }, { 4700, 4.0, -3.0 }, { 7000, 3.0, -8.0 } }, 1.45, 0.09 },
    { 72, 0.95, 4700, 0.95, { { 108, 1.6, 4.5 }, { 310, 1.2, -2.5 }, { 560, 1.4, 1.5 }, { 1250, 1.8, -1.5 }, { 2100, 1.6, 4.0 }, { 3100, 2.4, 5.0 }, { 4300, 5.0, -4.0 }, { 6300, 3.0, -9.0 } }, 0.85, 0.12 },
    { 68, 1.05, 5000, 1.05, { { 98, 1.8, 5.0 }, { 400, 1.0, -4.5 }, { 800, 2.0, -1.0 }, { 1700, 1.6, 2.5 }, { 2900, 1.5, 6.0 }, { 4100, 2.8, 3.0 }, { 5300, 5.0, -5.0 }, { 7200, 3.0, -9.0 } }, 0.70, 0.13 },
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
    std::vector<float> ir ((size_t) (sr * 0.045), 0.0f);
    ir[0] = 1.0f;
    const auto reflectionAt = (size_t) (sp.reflectionMs * 0.001 * sr);
    ir[reflectionAt] += (float) sp.reflection;
    std::vector<Biquad> chain (sp.bands.size() + 4);
    chain[0].highpass (sp.lowHz, sp.lowQ, sr);
    chain[1].lowpass (sp.highHz, sp.highQ, sr); chain[2].lowpass (sp.highHz * 1.25, 0.6, sr); chain[3].highpass (sp.lowHz * 0.6, 0.6, sr);
    for (size_t i = 0; i < sp.bands.size(); ++i) chain[i + 4].peak (sp.bands[i].hz, sp.bands[i].q, sp.bands[i].db, sr);
    for (auto& x : ir) for (auto& f : chain) x = f (x);
    const auto fade = ir.size() / 4;
    for (size_t i = 0; i < fade; ++i) ir[ir.size() - 1 - i] *= (float) i / (float) fade;
    normaliseEnergy (ir, sr);
    return ir;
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
        const auto& ir = irs[(size_t) selected()];
        gain.assign (hz.size(), 0.0f);
        if (ir.empty()) return false;
        std::array<Biquad, 4> f; design (f, param[pLowCut], param[pHighCut], param[pMic], param[pDistance]);
        const auto used = std::min (ir.size(), (size_t) (sr * 0.03));
        for (size_t k = 0; k < hz.size(); ++k)
        {
            double re = 0, im = 0; const double w = 2 * kPi * hz[k] / sr;
            for (size_t i = 0; i < used; ++i) { re += ir[i] * std::cos (w * (double) i); im -= ir[i] * std::sin (w * (double) i); }
            double g = std::sqrt (re * re + im * im);
            for (auto& b : f) g *= b.magnitude (hz[k], sr);
            gain[k] = (float) g;
        }
        return true;
    }

private:
    enum { pModel, pMic, pDistance, pLowCut, pHighCut, pComp, pLevel };
    int chunk() const noexcept override { return 64; }
    int selected() const noexcept { return file.loaded ? 4 : std::clamp ((int) v[pModel], 0, 3); }

    void design (std::array<Biquad, 4>& f, float low, float high, float mic, float distance) const noexcept
    {
        f[0].highpass (low, 0.707, sr); f[1].lowpass (high, 0.707, sr);
        f[2].highShelf (2400, -1.1 * mic + 2.0, sr, 0.5);          // del centro al borde del cono
        f[3].lowShelf (170, 2.5 - 0.6 * distance, sr, 0.7);        // efecto de proximidad
    }
    void doPrepare() override
    {
        for (size_t i = 0; i < 4; ++i) irs[i] = makeSpeaker (speakers[i], sr);
        irs[4].clear();
        if (file.loaded)
        {
            irs[4] = resampleOffline (userIr, userRate, sr);
            irs[4].resize (std::min (irs[4].size(), (size_t) (sr * 0.171)));     // 8192 muestras a 48 kHz
            normaliseEnergy (irs[4], sr);
        }
        for (size_t i = 0; i < 5; ++i)
        {
            const bool needed = file.loaded ? i == 4 : i < 4;
            for (auto& c : conv[i]) { c = needed ? std::make_unique<Convolver>() : nullptr; if (c) c->load (irs[i].data(), (int) irs[i].size()); }
        }
        tmp.assign ((size_t) maxBlock, 0.0f);
    }
    void doReset() noexcept override
    {
        for (auto& pair : conv) for (auto& c : pair) if (c) c->reset();
        for (auto& ch : post) for (auto& f : ch) f.reset();
        env.reset(); level.snap (dbToGain (v[pLevel])); current = selected(); right = false;
    }
    void update() noexcept override
    {
        std::array<Biquad, 4> f; design (f, v[pLowCut], v[pHighCut], v[pMic], v[pDistance]);
        for (auto& ch : post) for (size_t i = 0; i < 4; ++i)
        { ch[i].b0 = f[i].b0; ch[i].b1 = f[i].b1; ch[i].b2 = f[i].b2; ch[i].a1 = f[i].a1; ch[i].a2 = f[i].a2; }
        env.set (12, 140, sr);
        if (selected() != current) { current = selected(); for (auto& c : conv[(size_t) current]) if (c) c->reset(); }
    }
    void process (Signal& s) noexcept override
    {
        auto& pair = conv[(size_t) current];
        if (! pair[0]) return;
        if (s.stereo && ! right) { pair[1]->reset(); post[1] = post[0]; }
        right = s.stereo;
        for (int ch = 0; ch < (s.stereo ? 2 : 1); ++ch)
        {
            float* x = ch == 0 ? s.L : s.R;
            pair[(size_t) ch]->process (x, tmp.data(), s.n);
            for (int i = 0; i < s.n; ++i)
            {
                float y = tmp[(size_t) i];
                for (auto& f : post[(size_t) ch]) y = f (y);
                x[i] = y;
            }
        }
        // Compresión del altavoz: el cono cede con el nivel sostenido.
        const float amount = v[pComp] * 0.55f;
        level.run (dbToGain (v[pLevel]), s.n, [&] (int i, float g)
        {
            const float e = env (s.stereo ? std::max (std::abs (s.L[i]), std::abs (s.R[i])) : std::abs (s.L[i]));
            const float c = g * (1.0f + 0.06f * amount) / std::sqrt (1.0f + amount * e);
            s.L[i] *= c; if (s.stereo) s.R[i] *= c;
        });
        if (! s.stereo) s.copyLeft();
    }

    std::array<std::vector<float>, 5> irs;
    std::array<std::array<std::unique_ptr<Convolver>, 2>, 5> conv;
    std::array<std::array<Biquad, 4>, 2> post;
    std::vector<float> userIr, tmp;
    double userRate = 48000;
    Envelope env; Ramp level;
    int current = 0; bool right = false;
};
} // namespace

std::vector<BlockType> captureBlocks()
{
    return {
        { "nam", "Captura NAM", "NAM", "Reproduce un archivo .nam: amplificador, pedal o equipo completo.", Group::amp, FileKind::nam,
          { { "entrada", "Entrada", -24, 24, 0, Unit::dB }, { "graves", "Graves", -12, 12, 0, Unit::dB }, { "medios", "Medios", -12, 12, 0, Unit::dB },
            { "agudos", "Agudos", -12, 12, 0, Unit::dB }, { "presencia", "Presencia", -12, 12, 0, Unit::dB }, { "salida", "Salida", -24, 24, 0, Unit::dB },
            { "mezcla", "Mezcla", 0, 100, 100, Unit::percent }, { "normalizar", "Igualar volumen", 0, 1, 1, Unit::toggle },
            { "calibrar", "Calibrar entrada", 0, 1, 1, Unit::toggle } }, maker<Capture>() },
        { "cabina", "Cabina", "Cab", "Altavoz y micrófono. Usa una cabina incluida o tu propia IR.", Group::cab, FileKind::ir,
          { { "modelo", "Modelo", 0, 3, 1, Unit::choice, 0, { "1×12 abierta", "2×12 combo", "4×12 clásica", "4×12 moderna" } },
            { "micro", "Micrófono", 0, 10, 3 }, { "distancia", "Distancia", 0, 10, 4 }, { "corte_bajo", "Corte bajo", 20, 400, 70, Unit::hz, 90 },
            { "corte_alto", "Corte alto", 2000, 20000, 11000, Unit::hz, 7000 }, { "compresion", "Compresión", 0, 10, 3 },
            { "nivel", "Nivel", -20, 12, 0, Unit::dB } }, maker<Cabinet>() },
    };
}
} // namespace gsc
