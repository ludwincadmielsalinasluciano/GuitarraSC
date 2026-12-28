#include "Blocks.h"

namespace gsc
{
float delayFigureMs (int figure, float bpm) noexcept
{
    static constexpr float beats[] = { 0, 2.0f, 1.5f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f };
    return beats[(size_t) std::clamp (figure, 0, 7)] * 60000.0f / std::clamp (bpm, 30.0f, 300.0f);
}

const std::vector<const char*>& figureNames()
{
    static const std::vector<const char*> names { "Libre", "1/2", "1/4.", "1/4", "1/8.", "1/8", "1/8T", "1/16" };
    return names;
}

const std::vector<BlockType>& blockTypes()
{
    static const std::vector<BlockType> all = []
    {
        std::vector<BlockType> v;
        for (auto* make : { toneBlocks, eqBlocks, matchBlocks, gainBlocks, ampBlocks, captureBlocks, cabBlocks, modulationBlocks, timeBlocks, reverbBlocks, freezeBlocks, routeBlocks })
            for (auto& t : make()) v.push_back (std::move (t));
        return v;
    }();
    return all;
}
} // namespace gsc
