#include "Blocks.h"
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

} // namespace

std::vector<BlockType> captureBlocks()
{
    return {
        withModels ({ "nam", "Captura NAM", "NAM", "Reproduce un archivo .nam: amplificador, pedal o equipo completo.", Group::amp, FileKind::nam,
          { { "entrada", "Entrada", -24, 24, 0, Unit::dB }, { "graves", "Graves", -12, 12, 0, Unit::dB }, { "medios", "Medios", -12, 12, 0, Unit::dB },
            { "agudos", "Agudos", -12, 12, 0, Unit::dB }, { "presencia", "Presencia", -12, 12, 0, Unit::dB }, { "salida", "Salida", -24, 24, 0, Unit::dB },
            { "mezcla", "Mezcla", 0, 100, 100, Unit::percent }, { "normalizar", "Igualar volumen", 0, 1, 1, Unit::toggle },
            { "calibrar", "Calibrar entrada", 0, 1, 1, Unit::toggle } }, maker<Capture>() },
          { { "Captura NAM", "Steven Atkinson", "Neural Amp Modeler", "Suena como el equipo con el que se grabó el archivo que cargues." } }),
    };
}
} // namespace gsc
