#include "Block.h"

namespace gsc
{
int BlockType::indexOf (const char* paramId) const noexcept
{
    for (size_t i = 0; i < params.size(); ++i)
        if (std::strcmp (params[i].id, paramId) == 0) return (int) i;
    return -1;
}

const BlockType* findBlockType (const std::string& id)
{
    for (auto& t : blockTypes()) if (id == t.id) return &t;
    return nullptr;
}

Block::Block (const BlockType& t) : type (t)
{
    for (size_t i = 0; i < t.params.size(); ++i) param[i] = v[i] = t.params[i].def;
}

void Block::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate; maxBlock = maxBlockSize;
    dryL.assign ((size_t) maxBlock, 0.0f); dryR.assign ((size_t) maxBlock, 0.0f);
    snapParams();
    doPrepare();
    reset();
}

void Block::reset() noexcept
{
    snapParams();
    update();
    doReset();
    wet = on.load() ? 1.0f : 0.0f; feed = wet; duck = 1.0f; quiet = 0; warming = 0; asleep = false;
}

void Block::snapParams() noexcept
{
    for (size_t i = 0; i < type.params.size(); ++i) v[i] = param[i].load (std::memory_order_relaxed);
}

bool Block::smoothParams (int n) noexcept
{
    const float a = 1.0f - std::exp (-(float) n / (0.012f * (float) sr));
    bool moved = false;
    for (size_t i = 0; i < type.params.size(); ++i)
    {
        const auto& info = type.params[i];
        if (info.stepped()) continue;
        const float target = param[i].load (std::memory_order_relaxed);
        if (v[i] == target) continue;
        v[i] += a * (target - v[i]);
        if (std::abs (target - v[i]) < 1.0e-4f * (info.max - info.min)) v[i] = target;
        moved = true;
    }
    return moved;
}

void Block::run (Signal& s) noexcept
{
    const bool active = on.load (std::memory_order_relaxed) && feedAllowed;
    const bool tail = hasTail();

    if (! active && (tail ? quiet > (int) (sr * 0.4) : wet <= 0.0f))
    {
        asleep = true;
        meter.store (meter.load (std::memory_order_relaxed) * 0.9f, std::memory_order_relaxed);
        return;
    }
    if (asleep)
    {
        snapParams(); update(); doReset();
        asleep = false; quiet = 0; feed = 0.0f; wet = 0.0f;
        warming = (int) (warmUpMs() * 0.001f * (float) sr);
    }

    const float fade = 1.0f / (0.006f * (float) sr), duckStep = 1.0f / (0.004f * (float) sr);
    bool stereo = false;
    float peak = 0.0f;
    wetPeak = 0.0f;

    for (int pos = 0; pos < s.n;)
    {
        const int n = std::min (std::min (chunk(), maxBlock), s.n - pos);
        Signal c { s.L + pos, s.R + pos, n, s.stereo };

        bool stepped = false;
        for (size_t i = 0; i < type.params.size(); ++i)
            if (type.params[i].stepped() && v[i] != param[i].load (std::memory_order_relaxed))
            { if (type.params[i].live) v[i] = param[i].load (std::memory_order_relaxed); else stepped = true; }
        if (stepped && duck <= 0.0f)
        {
            for (size_t i = 0; i < type.params.size(); ++i)
                if (type.params[i].stepped()) v[i] = param[i].load (std::memory_order_relaxed);
            update();
            stepped = false;
        }
        if (smoothParams (n)) update();

        const bool crossfading = ! tail && (wet < 1.0f || ! active);
        if (crossfading)
        {
            std::memcpy (dryL.data(), c.L, sizeof (float) * (size_t) n);
            std::memcpy (dryR.data(), c.R, sizeof (float) * (size_t) n);
        }
        if (tail) feed = std::clamp (feed + (active ? fade : -fade) * (float) n, 0.0f, 1.0f);

        const bool inputStereo = c.stereo;
        process (c);

        if (stepped || duck < 1.0f)
            for (int i = 0; i < n; ++i)
            {
                duck = std::clamp (duck + (stepped ? -duckStep : duckStep), 0.0f, 1.0f);
                c.L[i] *= duck; c.R[i] *= duck;
            }
        if (crossfading)
        {
            for (int i = 0; i < n; ++i)
            {
                if (warming > 0) --warming; else wet = std::clamp (wet + (active ? fade : -fade), 0.0f, 1.0f);
                c.L[i] = dryL[(size_t) i] + wet * (c.L[i] - dryL[(size_t) i]);
                c.R[i] = dryR[(size_t) i] + wet * (c.R[i] - dryR[(size_t) i]);
            }
            c.stereo |= inputStereo;
        }
        stereo |= c.stereo;
        for (int i = 0; i < n; ++i) peak = std::max (peak, std::max (std::abs (c.L[i]), std::abs (c.R[i])));
        pos += n;
    }

    s.stereo = stereo;
    quiet = (tail ? wetPeak : peak) < 2.0e-5f ? quiet + s.n : 0;
    meter.store (std::max (peak, meter.load (std::memory_order_relaxed) * 0.92f), std::memory_order_relaxed);
}
} // namespace gsc
