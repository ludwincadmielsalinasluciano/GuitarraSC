#include "Blocks.h"

namespace gsc
{
float delayFigureMs (int figure, float bpm) noexcept
{
    static constexpr float beats[] = { 0, 2.0f, 1.5f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f };
    return beats[(size_t) std::clamp (figure, 0, 7)] * 60000.0f / std::clamp (bpm, 30.0f, 300.0f);
}

const std::vector<BlockType>& blockTypes()
{
    static const std::vector<BlockType> all = []
    {
        std::vector<BlockType> v;
        for (auto* make : { toneBlocks, gainBlocks, captureBlocks, modulationBlocks, timeBlocks })
            for (auto& t : make()) v.push_back (std::move (t));
        return v;
    }();
    return all;
}
} // namespace gsc
