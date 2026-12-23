#include "Engine.h"

namespace gsc
{
Engine::Engine() { current = new Chain(); diskThread.startThread(); }

Engine::~Engine()
{
    stopRecording();
    delete pending.exchange (nullptr);
    collectGarbage();
    delete current; delete leaving; delete editTarget;
}

void Engine::prepare (double sampleRate, int)
{
    const juce::ScopedLock lock (control);
    sr = sampleRate;
    collectGarbage();
    delete leaving; leaving = nullptr;
    if (editTarget != nullptr) { delete current; current = editTarget; editTarget = nullptr; }
    if (auto* p = pending.exchange (nullptr)) { delete current; current = p; }
    for (auto& b : current->blocks) b->prepare (sr, kMaxBlockSize);
    for (auto& s : scratch) s.assign ((size_t) kMaxBlockSize, 0.0f);
    enterGain = editGain = 1; leavingGain = 0; chainLevel = current->level;
    inputDc.highpass (18, 0.707, sr); inputDc.reset();
    gateHp.highpass (90, 0.707, sr); gateLp.lowpass (4500, 0.707, sr); gateHp.reset(); gateLp.reset();
    gateEnv.set (0.3, 12, sr); gateEnv.reset(); gateGain = 0; gateOpen = false; gateHold = 0;
    inRamp.snap (0); outRamp.snap (dbToGain (outputGainDb)); muteRamp.snap (tunerMute || outputMute ? 0.0f : 1.0f);
    tuner.prepare (sr);
}

void Engine::publish (std::unique_ptr<Chain> chain)
{
    const juce::ScopedLock lock (control);
    // Si la anterior todavía no la había tomado el audio, nadie más la ve y se puede destruir aquí.
    delete pending.exchange (chain.release(), std::memory_order_acq_rel);
    collectGarbage();
}

void Engine::collectGarbage()
{
    const juce::ScopedLock lock (control);
    const auto scope = retiredFifo.read (retiredFifo.getNumReady());
    scope.forEach ([this] (int i) { delete std::exchange (retired[(size_t) i], nullptr); });
}

bool Engine::retire (Chain* c) noexcept
{
    if (c == nullptr) return true;
    if (retiredFifo.getFreeSpace() < 1) return false;
    const auto scope = retiredFifo.write (1);
    scope.forEach ([&] (int i) { retired[(size_t) i] = c; });
    return true;
}

void Engine::takePending() noexcept
{
    if (editTarget != nullptr || enterGain < 1.0f || editGain < 1.0f) return;     // termina primero la transición en curso
    if (pending.load (std::memory_order_acquire) == nullptr) return;
    if (retiredFifo.getFreeSpace() < 4) return;
    auto* next = pending.exchange (nullptr, std::memory_order_acq_rel);
    if (next == nullptr) return;

    bool shares = false;
    for (auto& a : next->blocks) for (auto& b : current->blocks) shares |= a == b;
    if (shares || current->blocks.empty()) { editTarget = next; return; }

    if (leaving != nullptr) retire (leaving);
    leaving = current; current = next;
    leavingGain = 1.0f; enterGain = 0.0f; leavingSamples = 0;
}

// Recorre la cadena, con un segundo camino entre separar y unir. Si la cadena se retira, lo que hay antes del primer
// bloque con cola se desvanece y las colas siguen solas; devuelve falso cuando ya no queda nada sonando.
bool Engine::runChain (Chain& c, Signal& main, bool retiring) noexcept
{
    struct Path { Signal s; bool passedTail = false; };
    Path a { main }, b { { scratch[4].data(), scratch[5].data(), main.n, main.stereo } };
    const bool fading = leavingGain > 0.0f;
    const float step = 1.0f / (0.02f * (float) sr);
    bool ringing = false, forked = false;

    const auto fadeOut = [&] (Signal& s)
    {
        float g = leavingGain;                  // en cero, silencio
        for (int i = 0; i < s.n; ++i) { g = std::max (0.0f, g - step); s.L[i] *= g; s.R[i] *= g; }
    };
    const auto one = [&] (Block& block, Path& p)
    {
        if (! retiring) { block.run (p.s); return; }
        if (block.hasTail())
        {
            if (! p.passedTail) { fadeOut (p.s); p.passedTail = true; }
            if (! fading) block.setFeed (false);
            block.run (p.s);
            ringing |= ! block.isAsleep() && block.on.load (std::memory_order_relaxed);
        }
        else if (fading || p.passedTail) block.run (p.s);
    };
    for (size_t i = 0; i < c.blocks.size(); ++i)
    {
        auto& block = *c.blocks[i];
        if (block.type.role == Role::split && ! forked)
        {
            const auto bytes = sizeof (float) * (size_t) main.n;
            std::memcpy (b.s.L, a.s.L, bytes); std::memcpy (b.s.R, a.s.R, bytes); b.s.stereo = a.s.stereo; b.passedTail = a.passedTail;
            block.setSide (b.s); one (block, a); forked = true;
        }
        else if (block.type.role == Role::join && forked)
        {
            if (retiring && a.passedTail != b.passedTail) { fadeOut (a.passedTail ? b.s : a.s); a.passedTail = true; }
            block.setSide (b.s); one (block, a); forked = false;
        }
        else one (block, forked && i < c.lower.size() && c.lower[i] != 0 ? b : a);
    }
    main.stereo = a.s.stereo;
    if (! retiring) return true;
    if (! a.passedTail) fadeOut (a.s);
    leavingGain = std::max (0.0f, leavingGain - step * (float) main.n);
    return fading || ringing;
}

void Engine::process (const float* const* in, int numIn, float* const* out, int numOut, int n) noexcept
{
    const juce::ScopedNoDenormals noDenormals;
    const auto start = juce::Time::getHighResolutionTicks();
    for (int pos = 0; pos < n; pos += kMaxBlockSize)
        processSlice (in, numIn, out, numOut, pos, std::min (kMaxBlockSize, n - pos));
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start) * sr / std::max (1, n);
    const float old = load.load (std::memory_order_relaxed);
    load.store (old + ((float) used > old ? 0.3f : 0.02f) * ((float) used - old), std::memory_order_relaxed);
}

void Engine::processSlice (const float* const* in, int numIn, float* const* out, int numOut, int offset, int n) noexcept
{
    float* L = scratch[0].data(); float* R = scratch[1].data();
    const auto bytes = sizeof (float) * (size_t) n;

    // --- Entrada ---
    const auto channel = (InputChannel) inputChannel.load (std::memory_order_relaxed);
    const float* first = numIn > 0 ? in[0] : nullptr;
    const float* second = numIn > 1 ? in[1] : first;
    const float* a = channel == InputChannel::second ? second : first;
    const bool stereoIn = channel == InputChannel::stereo && numIn > 1 && second != nullptr;
    if (a != nullptr) std::memcpy (L, a + offset, bytes); else std::memset (L, 0, bytes);
    if (stereoIn) std::memcpy (R, second + offset, bytes);

    float rawPeak = 0;
    for (int i = 0; i < n; ++i)
    {
        if (! std::isfinite (L[i])) L[i] = 0;        // un solo NaN quedaría para siempre dentro de los filtros
        if (stereoIn && ! std::isfinite (R[i])) R[i] = 0;
        rawPeak = std::max (rawPeak, std::abs (L[i]));
    }
    if (rawPeak > 0.985f) inputClipped.store (true, std::memory_order_relaxed);
    inputPeak.store (std::max (rawPeak, inputPeak.load (std::memory_order_relaxed) * 0.94f), std::memory_order_relaxed);

    const bool enabled = inputEnabled.load (std::memory_order_relaxed);
    const float gain = enabled ? dbToGain (inputGainDb.load (std::memory_order_relaxed) + interfaceDbu.load (std::memory_order_relaxed) - 12.0f) : 0.0f;
    inRamp.run (gain, n, [&] (int i, float g) { L[i] = inputDc (L[i]) * g; if (stereoIn) R[i] *= g; });
    if (! stereoIn) std::memcpy (R, L, bytes);
    tuner.push (L, n);

    // --- Puerta: expansor con histéresis y sostén, guiado por la señal sin procesar ---
    {
        const bool gate = gateOn.load (std::memory_order_relaxed);
        const float open = dbToGain (gateThresholdDb.load (std::memory_order_relaxed)), close = open * 0.63f;
        const float attack = Envelope::coef (0.6, sr), release = Envelope::coef (gateReleaseMs.load (std::memory_order_relaxed), sr);
        float lowest = 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const float e = gateEnv (std::abs (gateLp (gateHp (L[i]))));
            if (e > open) { gateOpen = true; gateHold = (int) (0.02 * sr); }
            else if (gateHold > 0) --gateHold;
            else if (e < close) gateOpen = false;
            const float r = e / close;
            const float want = ! gate || gateOpen ? 1.0f : std::max (1.0e-4f, r * r * r);
            gateGain += (want > gateGain ? attack : release) * (want - gateGain);
            lowest = std::min (lowest, gateGain);
            L[i] *= gateGain; R[i] *= gateGain;
        }
        gateReduction.store (-gainToDb (lowest), std::memory_order_relaxed);
    }

    // --- Cadena ---
    takePending();
    Signal s { L, R, n, stereoIn };
    float* tailL = scratch[2].data(); float* tailR = scratch[3].data();
    if (leaving != nullptr) { std::memcpy (tailL, L, bytes); std::memcpy (tailR, R, bytes); }

    if (editTarget != nullptr || editGain < 1.0f)
    {
        // Edición de la misma cadena: baja, cambia y sube en unos 8 ms.
        const float step = 1.0f / (0.004f * (float) sr);
        runChain (*current, s, false);
        const bool down = editTarget != nullptr;
        for (int i = 0; i < n; ++i)
        { editGain = std::clamp (editGain + (down ? -step : step), 0.0f, 1.0f); L[i] *= editGain; R[i] *= editGain; }
        if (down && editGain <= 0.0f && retire (current)) { current = std::exchange (editTarget, nullptr); editGain = std::max (editGain, 1.0e-6f); }
    }
    else runChain (*current, s, false);

    const float level0 = chainLevel; chainLevel = current->level;
    if (enterGain < 1.0f)
    {
        const float step = 1.0f / (0.02f * (float) sr);
        for (int i = 0; i < n; ++i) { enterGain = std::min (1.0f, enterGain + step); L[i] *= enterGain * chainLevel; R[i] *= enterGain * chainLevel; }
    }
    else
        for (int i = 0; i < n; ++i) { const float g = level0 + (chainLevel - level0) * (float) (i + 1) / (float) n; L[i] *= g; R[i] *= g; }

    if (leaving != nullptr)
    {
        Signal t { tailL, tailR, n, stereoIn };
        leavingSamples += n;
        const bool alive = runChain (*leaving, t, true) && leavingSamples < (int) (sr * 14.0);
        const float g = leaving->level;
        for (int i = 0; i < n; ++i) { L[i] += tailL[i] * g; R[i] += tailR[i] * g; }
        if (! alive && retire (leaving)) leaving = nullptr;
    }

    // --- Salida ---
    const bool muted = tunerMute.load (std::memory_order_relaxed) || outputMute.load (std::memory_order_relaxed);
    const float mute0 = muteRamp.current, muteStep = ((muted ? 0.0f : 1.0f) - mute0) / (float) n;
    muteRamp.snap (muted ? 0.0f : 1.0f);
    const bool protect = limiterOn.load (std::memory_order_relaxed);
    float peakL = 0, peakR = 0; bool limited = false;
    outRamp.run (dbToGain (outputGainDb.load (std::memory_order_relaxed)), n, [&] (int i, float g)
    {
        g *= mute0 + muteStep * (float) (i + 1);
        const auto guard = [&] (float x)
        {
            if (! std::isfinite (x)) return 0.0f;
            constexpr float knee = 0.8f;
            const float m = std::abs (x);
            if (! protect || m <= knee) return x;
            limited = limited || m > 1.0f;
            return std::copysign (knee + (0.99f - knee) * fastTanh ((m - knee) / (0.99f - knee)), x);
        };
        L[i] = guard (L[i] * g); R[i] = guard (R[i] * g);
        peakL = std::max (peakL, std::abs (L[i])); peakR = std::max (peakR, std::abs (R[i]));
    });
    if (limited) outputLimited.store (true, std::memory_order_relaxed);
    outputPeakL.store (std::max (peakL, outputPeakL.load (std::memory_order_relaxed) * 0.94f), std::memory_order_relaxed);
    outputPeakR.store (std::max (peakR, outputPeakR.load (std::memory_order_relaxed) * 0.94f), std::memory_order_relaxed);

    if (recording.load (std::memory_order_relaxed))
    {
        const juce::SpinLock::ScopedTryLockType lock (writerLock);
        if (lock.isLocked() && writer != nullptr) { const float* chans[] { L, R }; writer->write (chans, n); }
    }

    if (numOut == 1) { for (int i = 0; i < n; ++i) out[0][offset + i] = 0.5f * (L[i] + R[i]); }
    else for (int ch = 0; ch < numOut; ++ch)
    {
        if (out[ch] == nullptr) continue;
        if (ch < 2) std::memcpy (out[ch] + offset, ch == 0 ? L : R, bytes); else std::memset (out[ch] + offset, 0, bytes);
    }
}

bool Engine::startRecording (const juce::File& target)
{
    stopRecording();
    target.getParentDirectory().createDirectory();
    std::unique_ptr<juce::OutputStream> stream (target.createOutputStream());
    if (stream == nullptr) return false;
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    if (w == nullptr) return false;
    auto threaded = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (w.release(), diskThread, (int) (sr * 2));
    { const juce::SpinLock::ScopedLockType lock (writerLock); writer = std::move (threaded); }
    recording = true;
    return true;
}

void Engine::stopRecording()
{
    recording = false;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> done;
    { const juce::SpinLock::ScopedLockType lock (writerLock); done = std::move (writer); }
}
} // namespace gsc
