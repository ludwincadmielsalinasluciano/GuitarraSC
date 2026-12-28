#include "Blocks.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace gsc
{
namespace
{
constexpr int kBands = 24;                          // tercios de octava, de 63 Hz a 12.7 kHz
constexpr float kMeasureS = 15.0f;
double bandHz (int k) noexcept { return 1000.0 * std::pow (2.0, (k - 12) / 3.0); }

// Energía por tercios de octava. Dos filtros por banda para que los medios no se cuelen en los graves.
struct Analyser
{
    std::array<std::array<Biquad, 2>, kBands> filter; std::array<double, kBands> energy {};
    void prepare (double sr) noexcept { for (int k = 0; k < kBands; ++k) for (auto& f : filter[(size_t) k]) f.bandpass (std::min (bandHz (k), sr * 0.45), 3.6, sr); clear(); }
    void clear() noexcept { for (auto& pair : filter) for (auto& f : pair) f.reset(); energy.fill (0); }
    void add (float x) noexcept { for (size_t k = 0; k < kBands; ++k) { const double y = filter[k][1] (filter[k][0] (x)); energy[k] += y * y; } }
    float db (int k) const noexcept { return (float) (10.0 * std::log10 (energy[(size_t) k] + 1.0e-12)); }
};

// Acerca el balance de graves, medios y agudos al de una grabación. Solo ecualiza: no copia la distorsión ni el ambiente.
class Matcher final : public Block
{
public:
    using Block::Block;

    bool load (const std::filesystem::path& path, std::string& error) override
    {
        juce::AudioFormatManager formats; formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (juce::File (juce::String (path.wstring().c_str()))));
        if (reader == nullptr || reader->lengthInSamples < 2048 || reader->sampleRate < 8000) { error = "No se pudo leer la grabación de referencia"; return false; }
        // Cuarenta ventanas de medio segundo repartidas por la grabación; las casi mudas no cuentan.
        const double rate = reader->sampleRate; const auto total = reader->lengthInSamples; const int size = (int) std::min<juce::int64> (total, (juce::int64) (rate * 0.5)), windows = (int) std::clamp<juce::int64> (total / size, 1, 40);
        std::vector<std::array<double, kBands>> found; std::vector<double> loud; juce::AudioBuffer<float> b (2, size); Analyser a; a.prepare (rate);
        for (int w = 0; w < windows; ++w)
        {
            const auto at = windows == 1 ? 0 : (total - size) * w / (windows - 1); b.clear(); if (! reader->read (&b, 0, size, at, true, true)) continue;
            a.clear(); double power = 0;
            for (int i = 0; i < size; ++i) { const float x = 0.5f * (b.getSample (0, i) + b.getSample (1, i)); if (! std::isfinite (x)) { error = "La grabación de referencia está dañada"; return false; } power += x * x; a.add (x); }
            found.push_back (a.energy); loud.push_back (power);
        }
        const double top = loud.empty() ? 0.0 : *std::max_element (loud.begin(), loud.end()); if (top < 1.0e-6) { error = "La grabación de referencia está en silencio"; return false; }
        std::array<double, kBands> sum {}; for (size_t w = 0; w < found.size(); ++w) if (loud[w] > top * 0.003) for (size_t k = 0; k < kBands; ++k) sum[k] += found[w][k];
        for (size_t k = 0; k < kBands; ++k) reference[k] = (float) (10.0 * std::log10 (sum[k] + 1.0e-12));
        levelOut (reference);
        const int seconds = (int) ((double) total / rate); file.title = juce::File (juce::String (path.wstring().c_str())).getFileNameWithoutExtension().toStdString();
        file.detail = "Referencia de " + std::to_string (seconds / 60) + ":" + (seconds % 60 < 10 ? "0" : "") + std::to_string (seconds % 60); file.loaded = true;
        return true;
    }
    bool response (const std::vector<float>& hz, std::vector<float>& gain) const override
    {
        const auto g = solve (target (param[pAmount].load (std::memory_order_relaxed) * 0.01f, param[pLimit].load (std::memory_order_relaxed))); std::array<Biquad, kBands> f; design (f, g);
        gain.assign (hz.size(), dbToGain (param[pLevel].load (std::memory_order_relaxed))); for (size_t i = 0; i < hz.size(); ++i) for (auto& b : f) gain[i] *= (float) b.magnitude (hz[i], sr);
        return true;
    }
    bool spectra (Spectra& s) const override
    {
        const bool known = seconds.load (std::memory_order_relaxed) > 0.0f; s.hz.clear(); s.mine.clear(); s.reference.clear();
        for (int k = 0; k < kBands; ++k) { s.hz.push_back ((float) bandHz (k)); if (known) s.mine.push_back (mine[(size_t) k].load (std::memory_order_relaxed)); if (file.loaded) s.reference.push_back (reference[(size_t) k]); }
        return true;
    }
    std::vector<float> memory() const override
    {
        std::vector<float> m; const float t = seconds.load (std::memory_order_relaxed); if (t <= 0.0f) return m;
        for (auto& x : mine) m.push_back (x.load (std::memory_order_relaxed)); m.push_back (t); return m;
    }
    void restore (const std::vector<float>& m) override
    {
        if (m.size() != kBands + 1) return; for (float x : m) if (! std::isfinite (x)) return;
        for (size_t k = 0; k < kBands; ++k) mine[k] = std::clamp (m[k], -120.0f, 120.0f); seconds = std::clamp (m.back(), 0.0f, kMeasureS); wasMeasuring = true; current = wanted();
    }
    std::string status() const override
    {
        const float t = seconds.load (std::memory_order_relaxed); const bool measuring = param[pMeasure].load (std::memory_order_relaxed) > 0.5f;
        if (! file.loaded) return "Arrastra aquí una grabación (WAV, FLAC o MP3) con el sonido al que te quieres acercar. Mejor un trozo con la guitarra sola.";
        if (measuring && t < kMeasureS) return "Toca algo parecido a la referencia: " + std::to_string ((int) t) + " de " + std::to_string ((int) kMeasureS) + " segundos medidos";
        if (t <= 0.0f) return "Enciende «Medir mi sonido» y toca unos " + std::to_string ((int) kMeasureS) + " segundos";
        return "Listo. Ajusta la cantidad a tu gusto. Para medir otra vez, apaga y enciende «Medir mi sonido»";
    }

private:
    enum { pMeasure, pAmount, pLimit, pLevel };
    using Curve = std::array<float, kBands>;

    // Quita el volumen: solo interesa la forma, contada entre 100 Hz y 5 kHz.
    static void levelOut (Curve& c) noexcept { float m = 0; for (size_t k = 2; k < 20; ++k) m += c[k] / 18.0f; for (auto& x : c) x -= m; }
    Curve target (float amount, float limit) const noexcept
    {
        Curve d {}, o {}; if (! file.loaded || seconds.load (std::memory_order_relaxed) <= 0.0f) return o;
        for (size_t k = 0; k < kBands; ++k) d[k] = std::clamp (reference[k] - mine[k].load (std::memory_order_relaxed), -30.0f, 30.0f);
        for (size_t k = 0; k < kBands; ++k) o[k] = 0.25f * d[k == 0 ? 0 : k - 1] + 0.5f * d[k] + 0.25f * d[k + 1 == kBands ? k : k + 1];
        levelOut (o); for (auto& x : o) x = std::clamp (x, -limit, limit) * amount;
        return o;
    }
    Curve wanted() const noexcept { return target (v[pAmount] * 0.01f, v[pLimit]); }
    // Las bandas vecinas se pisan: se resuelve qué ganancia dar a cada filtro para que la suma dé la curva pedida.
    Curve solve (const Curve& t) const noexcept { Curve g {}; for (size_t i = 0; i < kBands; ++i) { float s = 0; for (size_t k = 0; k < kBands; ++k) s += inverse[i][k] * t[k]; g[i] = std::clamp (s, -24.0f, 24.0f); } return g; }
    void design (std::array<Biquad, kBands>& f, const Curve& g) const noexcept { for (int k = 0; k < kBands; ++k) f[(size_t) k].peak (bandHz (k), 2.9, g[(size_t) k], sr); }

    void doPrepare() override
    {
        analyser.prepare (sr);
        std::array<std::array<double, 2 * kBands>, kBands> m {};
        for (int j = 0; j < kBands; ++j) { Biquad b; b.peak (bandHz (j), 2.9, 6.0, sr); for (int i = 0; i < kBands; ++i) m[(size_t) i][(size_t) j] = 20.0 * std::log10 (b.magnitude (std::min (bandHz (i), sr * 0.45), sr)) / 6.0; m[(size_t) j][(size_t) (kBands + j)] = 1.0; }
        for (size_t c = 0; c < kBands; ++c)         // Gauss-Jordan con pivote
        {
            size_t p = c; for (size_t r = c + 1; r < kBands; ++r) if (std::abs (m[r][c]) > std::abs (m[p][c])) p = r; std::swap (m[c], m[p]);
            const double d = m[c][c]; for (auto& x : m[c]) x /= d; for (size_t r = 0; r < kBands; ++r) if (r != c) { const double q = m[r][c]; for (size_t k = 0; k < 2 * kBands; ++k) m[r][k] -= q * m[c][k]; }
        }
        for (size_t i = 0; i < kBands; ++i) for (size_t k = 0; k < kBands; ++k) inverse[i][k] = (float) m[i][k + kBands];
    }
    void doReset() noexcept override
    {
        for (auto& ch : bands) for (auto& f : ch) f.reset(); analyser.clear(); active = 0; sincePublish = 0; gate.set (2, 120, sr); gate.reset(); level.snap (dbToGain (v[pLevel]));
        wasMeasuring = v[pMeasure] > 0.5f && seconds.load (std::memory_order_relaxed) > 0.0f; measuring = false; current = wanted(); refresh();
    }
    void refresh() noexcept { std::array<Biquad, kBands> f; design (f, solve (current)); for (auto& ch : bands) for (size_t k = 0; k < kBands; ++k) { f[k].z1 = ch[k].z1; f[k].z2 = ch[k].z2; ch[k] = f[k]; } }
    void process (Signal& s) noexcept override
    {
        const bool on = v[pMeasure] > 0.5f;
        if (on && ! wasMeasuring) { analyser.clear(); active = 0; sincePublish = 0; measuring = true; seconds.store (0.0f, std::memory_order_relaxed); }
        if (! on) measuring = false; wasMeasuring = on;
        if (measuring)
        {
            for (int i = 0; i < s.n; ++i) { const float x = s.stereo ? 0.5f * (s.L[i] + s.R[i]) : s.L[i]; if (gate (std::abs (x)) < 0.0015f) continue; analyser.add (x); ++active; ++sincePublish; }
            if (sincePublish > (int) (sr * 0.5))
            {
                Curve c; for (int k = 0; k < kBands; ++k) c[(size_t) k] = analyser.db (k); levelOut (c); for (size_t k = 0; k < kBands; ++k) mine[k].store (c[k], std::memory_order_relaxed);
                seconds.store (std::min (kMeasureS, (float) active / (float) sr), std::memory_order_relaxed); sincePublish = 0; if ((float) active > kMeasureS * (float) sr) measuring = false;
            }
        }
        // La curva se desliza hacia la nueva en unas décimas para que no se note el salto.
        const auto to = wanted(); bool moved = false; const float a = 1.0f - std::exp (-(float) s.n / (0.15f * (float) sr));
        for (size_t k = 0; k < kBands; ++k) if (current[k] != to[k]) { current[k] += a * (to[k] - current[k]); if (std::abs (to[k] - current[k]) < 0.01f) current[k] = to[k]; moved = true; }
        if (moved) refresh();
        level.run (dbToGain (v[pLevel]), s.n, [&] (int i, float g)
        {
            float l = s.L[i], r = s.R[i]; for (auto& f : bands[0]) l = f (l); if (s.stereo) for (auto& f : bands[1]) r = f (r);
            s.L[i] = l * g; s.R[i] = r * g;
        });
        if (! s.stereo) { bands[1] = bands[0]; s.copyLeft(); }
    }

    Curve reference {}, current {}; std::array<std::atomic<float>, kBands> mine {}; std::atomic<float> seconds { 0 };
    std::array<Curve, kBands> inverse {}; std::array<std::array<Biquad, kBands>, 2> bands; Analyser analyser; Envelope gate; Ramp level;
    int active = 0, sincePublish = 0; bool measuring = false, wasMeasuring = false;
};
} // namespace

std::vector<BlockType> matchBlocks()
{
    return {
        withModels ({ "igualar", "Igualador", "Igualar", "Acerca tu tono al de una grabación. Al principio de la cadena imita otra guitarra; al final, un disco.", Group::tone, FileKind::reference,
          { { "medir", "Medir mi sonido", 0, 1, 0, Unit::toggle, 0, {}, true }, { "cantidad", "Cantidad", 0, 100, 80, Unit::percent }, { "limite", "Límite", 3, 18, 12, Unit::dB }, { "nivel", "Nivel", -15, 15, 0, Unit::dB } }, maker<Matcher>() },
          { { "Igualador", "Fractal Audio", "Axe-Fx (Tone Match)", "Compara dos espectros y corrige la diferencia." } }),
    };
}
} // namespace gsc
