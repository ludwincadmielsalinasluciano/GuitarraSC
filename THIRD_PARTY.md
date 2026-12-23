# Componentes de terceros

| Componente | Versión | Licencia | Uso |
|---|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) | 8.0.12 | AGPLv3 o licencia comercial de JUCE | Ventanas, audio, MIDI, VST3 y lectura de WAV, FLAC y MP3 |
| SDK de ASIO, incluido en JUCE | el de JUCE 8.0.12 | GPLv3 o licencia de Steinberg | Controladores ASIO |
| SDK de VST3, incluido en JUCE | el de JUCE 8.0.12 | MIT | Plugin |
| [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) | 0.6.2 | MIT | Capturas `.nam` |
| [AudioDSPTools](https://github.com/sdatkinson/AudioDSPTools) | 0827c6c | MIT, con partes de iPlug 2 | Cambio de frecuencia de las capturas |
| [Eigen](https://gitlab.com/libeigen/eigen) | bc3b398 | MPL2 | Álgebra de NeuralAmpModelerCore |
| [nlohmann/json](https://github.com/nlohmann/json) | incluido en NAM Core | MIT | Lectura de `.nam` |

`patches/llvm-mingw.patch` modifica cuatro archivos de JUCE para compilar con LLVM-MinGW. `build.ps1` lo aplica solo.

## Qué implica para distribuir GuitarraSC

- Para uso propio no hay que hacer nada.
- Para repartir el programa gratis, la vía sin coste es publicar GuitarraSC bajo **AGPLv3**, que cubre JUCE y ASIO.
- Para venderlo con el código cerrado hacen falta la licencia comercial de JUCE y el acuerdo de ASIO con Steinberg.

El repositorio todavía no tiene archivo `LICENSE`: es una decisión del autor.

VST es una marca de Steinberg Media Technologies GmbH. Los amplificadores, cabinas, presets y gráficos de GuitarraSC son propios. No incluye capturas NAM ni respuestas de cabina de terceros.
