#pragma once
#include "dsp/Dsp.h"
#include <filesystem>
#include <functional>
#include <string>

namespace gsc
{
constexpr int kMaxParams = 16, kMaxBlocks = 20, kScenes = 8, kMaxBlockSize = 512;

enum class Unit { ten, percent, dB, hz, ms, seconds, semitones, cents, ratio, degrees, choice, toggle, dBu, pan };
enum class Group { dynamics, gain, amp, cab, tone, modulation, time, pitch, routing };
enum class FileKind { none, nam, ir, reference };
enum class Role { normal, split, join };     // separar y unir abren y cierran dos caminos en paralelo

struct ParamInfo
{
    const char* id;
    const char* name;                       // UTF-8
    float min, max, def;
    Unit unit = Unit::ten;
    float centre = 0.0f;                    // valor a mitad de recorrido; 0 = lineal
    std::vector<const char*> choices {};
    bool live = false;                      // elección que el bloque cambia sin silenciarse un instante
    bool stepped() const noexcept { return unit == Unit::choice || unit == Unit::toggle; }
};

// Un aparato concreto dentro de un tipo de bloque: el nombre que lleva aquí y de qué equipo real toma la idea.
struct ModelInfo
{
    const char* name;
    const char* maker;                      // marca
    const char* gear;                       // modelo
    const char* note;                       // qué lo distingue, en una frase
    std::uint32_t body = 0, light = 0;      // colores propios; 0 = los del tipo
};

class Block;
struct BlockType
{
    const char* id;
    const char* name;
    const char* shortName;
    const char* description;
    Group group;
    FileKind file;
    std::vector<ParamInfo> params;
    std::function<std::shared_ptr<Block> (const BlockType&)> create;
    Role role = Role::normal;
    const char* stomp = nullptr;            // control que mueve el pedal al pisarlo, entre `rest` y `held`; si no hay, enciende y apaga
    float rest = 0, held = 1;
    std::vector<ModelInfo> models {};       // con más de uno, los elige el control `modelId`
    const char* modelId = nullptr;
    int indexOf (const char* paramId) const noexcept;
    int modelParam() const noexcept { return modelId != nullptr ? indexOf (modelId) : -1; }
    const ModelInfo* model (int i) const noexcept { return models.empty() ? nullptr : &models[(size_t) std::clamp (i, 0, (int) models.size() - 1)]; }
    int stompParam() const noexcept { return stomp != nullptr ? indexOf (stomp) : -1; }
};

const std::vector<BlockType>& blockTypes();
const BlockType* findBlockType (const std::string& id);

// L y R siempre son válidos. `stereo` indica si pueden ser distintos; si no, basta con procesar L.
struct Signal
{
    float* L; float* R; int n; bool stereo;
    void toMono() noexcept
    {
        if (stereo) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);
    }
    void copyLeft() noexcept { std::memcpy (R, L, sizeof (float) * (size_t) n); stereo = false; }
};

// Lo que se sabe del archivo de un bloque (captura NAM o respuesta de cabina).
struct FileInfo
{
    std::string title, detail;
    double modelRate = 0;
    bool loaded = false, includesCab = false, calibrated = false;
};

// Espectros por bandas que el bloque quiere enseñar, en dB.
struct Spectra { std::vector<float> hz, mine, reference; };

struct Shared { std::atomic<float> bpm { 120.0f }; };

class Block
{
public:
    explicit Block (const BlockType&);
    virtual ~Block() = default;

    const BlockType& type;
    std::uint32_t uid = 0;
    const Shared* shared = nullptr;
    std::array<std::atomic<float>, kMaxParams> param {};
    std::atomic<bool> on { true };
    std::atomic<float> meter { 0.0f };      // pico de salida, para la interfaz
    std::atomic<float> aux { 0.0f };        // dato propio del bloque: reducción del compresor, etc.

    // Fuera del hilo de audio.
    void prepare (double sampleRate, int maxBlock);
    virtual bool load (const std::filesystem::path&, std::string& error) { error = "Este bloque no usa archivos"; return false; }
    // Respuesta en frecuencia para dibujarla (lineal). Devuelve falso si el bloque no la ofrece.
    virtual bool response (const std::vector<float>& hz, std::vector<float>& gain) const { (void) hz; (void) gain; return false; }
    virtual bool spectra (Spectra&) const { return false; }
    // Lo que el bloque aprende tocando y debe guardarse con el preset, aparte de sus controles.
    virtual std::vector<float> memory() const { return {}; }
    virtual void restore (const std::vector<float>&) {}
    virtual std::string status() const { return {}; }       // frase para el panel; vacía si no hay nada que contar
    bool engaged() const noexcept { const int i = type.stompParam(); return on.load (std::memory_order_relaxed) && (i < 0 || param[(size_t) i].load (std::memory_order_relaxed) == type.held); }     // luz del pulsador
    const ModelInfo* model() const noexcept { const int i = type.modelParam(); return type.model (i < 0 ? 0 : (int) std::lround (param[(size_t) i].load (std::memory_order_relaxed))); }
    FileInfo file;
    double sampleRate() const noexcept { return sr; }

    // Hilo de audio.
    void run (Signal&) noexcept;
    void reset() noexcept;
    virtual bool hasTail() const noexcept { return false; }
    void setSide (Signal& other) noexcept { sideL = other.L; sideR = other.R; sideStereo = other.stereo; }     // segundo camino, antes de cada run()
    void setFeed (bool shouldFeed) noexcept { feedAllowed = shouldFeed; }
    bool isAsleep() const noexcept { return asleep; }

protected:
    virtual void doPrepare() = 0;
    virtual void doReset() noexcept = 0;
    virtual void update() noexcept {}
    virtual void process (Signal&) noexcept = 0;
    virtual int chunk() const noexcept { return 32; }
    virtual float warmUpMs() const noexcept { return 0.0f; }   // lo que tarda en llenarse una línea de retardo interna

    std::array<float, kMaxParams> v {};     // valores suavizados que usa process()
    float feed = 1.0f;                      // solo bloques con cola: cuánto de la entrada alimenta el efecto
    float wetPeak = 0.0f;                   // solo bloques con cola: nivel del efecto sin la señal directa
    float* sideL = nullptr; float* sideR = nullptr; bool sideStereo = false;     // solo separar y unir; avanzan al procesar
    double sr = 48000.0;
    int maxBlock = kMaxBlockSize;

private:
    void snapParams() noexcept;
    bool smoothParams (int n) noexcept;     // true si algo se movió
    std::vector<float> dryL, dryR;
    float wet = 1.0f, duck = 1.0f;
    bool asleep = false, feedAllowed = true;
    int quiet = 0, warming = 0;
};

} // namespace gsc
