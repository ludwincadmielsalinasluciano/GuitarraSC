#pragma once
#include "Block.h"
#include "Tuner.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace gsc
{
struct Chain
{
    std::vector<std::shared_ptr<Block>> blocks;
    std::vector<char> lower;                // 1 = camino B; solo cuenta entre separar y unir
    float level = 1.0f;                     // volumen del preset
};

enum class InputChannel { first, second, stereo };

// Recibe audio, aplica entrada, puerta, cadena y salida. No conoce presets, archivos ni interfaz.
class Engine
{
public:
    Engine();
    ~Engine();

    // Fuera del hilo de audio y con el audio detenido.
    void prepare (double sampleRate, int hostBlock);
    double sampleRate() const noexcept { return sr; }

    // Hilo de mensajes: entrega una cadena ya preparada; la anterior se retira sin cortar el sonido.
    void publish (std::unique_ptr<Chain>);
    void collectGarbage();

    // Hilo de audio. `out` puede ser el mismo búfer que `in`.
    void process (const float* const* in, int numIn, float* const* out, int numOut, int n) noexcept;

    bool startRecording (const juce::File&);
    void stopRecording();
    bool isRecording() const noexcept { return recording.load(); }

    Shared shared;
    Tuner tuner;

    // Ajustes globales; no forman parte del preset.
    std::atomic<bool>  inputEnabled { true }, tunerMute { false }, outputMute { false }, gateOn { true }, limiterOn { true };
    std::atomic<int>   inputChannel { (int) InputChannel::first };
    std::atomic<float> inputGainDb { 0 }, interfaceDbu { 12 }, outputGainDb { 0 }, gateThresholdDb { -62 }, gateReleaseMs { 90 };

    // Medidores.
    std::atomic<float> inputPeak { 0 }, outputPeakL { 0 }, outputPeakR { 0 }, gateReduction { 0 }, load { 0 };
    std::atomic<bool>  inputClipped { false }, outputLimited { false };

private:
    void processSlice (const float* const* in, int numIn, float* const* out, int numOut, int offset, int n) noexcept;
    void takePending() noexcept;
    bool retire (Chain*) noexcept;
    bool runChain (Chain&, Signal&, bool retiring) noexcept;

    juce::CriticalSection control;          // prepare, publish y collectGarbage; el audio nunca lo toma
    double sr = 48000;
    std::atomic<Chain*> pending { nullptr };
    Chain* current = nullptr;               // propiedad del hilo de audio
    Chain* leaving = nullptr;               // dejó de recibir señal; suenan sus colas
    float leavingGain = 0, enterGain = 1, editGain = 1, chainLevel = 1;
    int leavingSamples = 0;
    Chain* editTarget = nullptr;            // comparte bloques con la actual: se cambia en silencio
    juce::AbstractFifo retiredFifo { 32 };
    std::array<Chain*, 32> retired {};

    std::array<std::vector<float>, 6> scratch;
    Biquad inputDc, gateHp, gateLp;
    Envelope gateEnv; float gateGain = 0; int gateHold = 0; bool gateOpen = false;
    Ramp inRamp, outRamp, muteRamp;

    juce::TimeSliceThread diskThread { "Grabación" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    juce::SpinLock writerLock;
    std::atomic<bool> recording { false };
};
} // namespace gsc
