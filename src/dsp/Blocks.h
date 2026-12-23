#pragma once
#include "engine/Block.h"

namespace gsc
{
std::vector<BlockType> gainBlocks();        // Boost, Overdrive, Distorsión, Fuzz, Amplificador
std::vector<BlockType> captureBlocks();     // Captura NAM, Cabina
std::vector<BlockType> toneBlocks();        // Compresor, Volumen, Ecualizador, Wah
std::vector<BlockType> modulationBlocks();  // Chorus, Flanger, Phaser, Trémolo
std::vector<BlockType> timeBlocks();        // Delay, Reverb, Transpositor

// Milisegundos que dura la figura elegida en el delay. 0 = libre, manda la perilla de tiempo.
constexpr float kDelayMaxMs = 4000.0f;
float delayFigureMs (int figure, float bpm) noexcept;

template <class T, class... Args>
std::function<std::shared_ptr<Block> (const BlockType&)> maker (Args... args)
{
    return [=] (const BlockType& t) { return std::make_shared<T> (t, args...); };
}
} // namespace gsc
