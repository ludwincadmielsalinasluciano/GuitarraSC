#pragma once
#include "engine/Block.h"

namespace gsc
{
std::vector<BlockType> gainBlocks();        // Boost, Overdrive, Distorsión, Fuzz, Amplificador
std::vector<BlockType> captureBlocks();     // Captura NAM, Cabina
std::vector<BlockType> toneBlocks();        // Compresor, Volumen, Ecualizador, Wah
std::vector<BlockType> matchBlocks();       // Igualador
std::vector<BlockType> modulationBlocks();  // Chorus, Flanger, Phaser, Trémolo, Altavoz giratorio
std::vector<BlockType> timeBlocks();        // Delay, Reverb, Transpositor
std::vector<BlockType> freezeBlocks();      // Sostener
std::vector<BlockType> routeBlocks();       // Separar, Unir

const std::vector<const char*>& figureNames();      // figuras musicales que comparten delay y trémolo

// Milisegundos que dura la figura elegida en el delay. 0 = libre, manda la perilla de tiempo.
constexpr float kDelayMaxMs = 4000.0f;
float delayFigureMs (int figure, float bpm) noexcept;

template <class T, class... Args>
std::function<std::shared_ptr<Block> (const BlockType&)> maker (Args... args)
{
    return [=] (const BlockType& t) { return std::make_shared<T> (t, args...); };
}
} // namespace gsc
