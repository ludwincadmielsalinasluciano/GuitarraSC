#pragma once
#include "engine/Block.h"

namespace gsc
{
std::vector<BlockType> gainBlocks();        // Boost, Overdrive, Distorsión, Fuzz
std::vector<BlockType> ampBlocks();         // Amplificador
std::vector<BlockType> captureBlocks();     // Captura NAM
std::vector<BlockType> cabBlocks();         // Cabina
std::vector<BlockType> toneBlocks();        // Compresor, Puerta, Volumen, Wah
std::vector<BlockType> eqBlocks();          // Paramétrico, gráficos, pasivo y de consola
std::vector<BlockType> matchBlocks();       // Igualador
std::vector<BlockType> modulationBlocks();  // Chorus, Vibrato, Flanger, Phaser, Trémolo, Altavoz giratorio
std::vector<BlockType> timeBlocks();        // Delay, Transpositor, Octavador
std::vector<BlockType> reverbBlocks();      // Reverb
std::vector<BlockType> freezeBlocks();      // Sostener
std::vector<BlockType> routeBlocks();       // Separar, Unir

const std::vector<const char*>& figureNames();      // figuras musicales que comparten delay y trémolo

// Milisegundos que dura la figura elegida en el delay. 0 = libre, manda la perilla de tiempo.
constexpr float kDelayMaxMs = 4000.0f;
float delayFigureMs (int figure, float bpm) noexcept;

// Da modelos a un tipo de bloque. Si el control que los elige no existe, lo agrega al final: el orden de los demás no debe cambiar.
inline BlockType withModels (BlockType t, std::vector<ModelInfo> models, const char* id = "modelo", const char* label = "Modelo")
{
    std::vector<const char*> names; for (auto& m : models) names.push_back (m.name);
    if (models.size() > 1)
    {
        t.modelId = id; const int at = t.indexOf (id);
        if (at < 0) t.params.push_back ({ id, label, 0, (float) models.size() - 1, 0, Unit::choice, 0, names });
        else { auto& p = t.params[(size_t) at]; p.choices = names; p.max = (float) models.size() - 1; }
    }
    t.models = std::move (models);
    return t;
}

template <class T, class... Args>
std::function<std::shared_ptr<Block> (const BlockType&)> maker (Args... args)
{
    return [=] (const BlockType& t) { return std::make_shared<T> (t, args...); };
}
} // namespace gsc
