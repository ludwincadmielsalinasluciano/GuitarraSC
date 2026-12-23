# GuitarraSC

Procesador de guitarra y bajo para Windows. Carga capturas de [Neural Amp Modeler](https://www.neuralampmodeler.com/) y respuestas de cabina, trae amplificadores y efectos propios, y tiene una vista para tocar en vivo. Funciona como aplicación y como plugin VST3.

![Ventana principal](docs/principal.png)

## Qué hace

- **Cadena libre.** Hasta 14 bloques en cualquier orden: compresor, boost, overdrive, distorsión, fuzz, wah, amplificador, cabina, ecualizador, chorus, flanger, phaser, trémolo, delay, reverb, volumen y transpositor.
- **Capturas NAM** A1 y A2, con volumen igualado y calibración de entrada. Se adaptan a la frecuencia de tu interfaz.
- **Cabinas** incluidas o tus propias IR en WAV, AIFF o FLAC.
- **12 presets de fábrica** que suenan sin descargar nada.
- **Cuatro escenas por preset.** Cada una recuerda qué bloques suenan y sus valores. Al cambiar, el delay y la reverb terminan su cola.
- **Afinador, tempo por toques, grabación a WAV** y puerta de ruido.
- **MIDI.** Program Change elige el preset. Con clic derecho en una perilla la asignas a un pedal.

![Vista Escenario](docs/escenario.png)

## Primer uso

1. Conecta la guitarra a tu interfaz y ponte audífonos.
2. Abre `GuitarraSC.exe` y entra en **Audio**. Elige tu interfaz, con ASIO si tiene controlador propio, y un bloque de 64 o 128 muestras.
3. Vuelve y pulsa **Activar entrada**. Arranca apagada para que el micrófono del portátil no acople. También se apaga sola si la interfaz se desconecta.
4. Haz clic en **Entrada** y ajusta la ganancia: tocando fuerte, el medidor debe quedar en verde o ámbar.

Para usar capturas, pulsa **TONE3000** en la pestaña NAM, descarga archivos `.nam` y arrástralos a la ventana. Si la captura ya incluye cabina, apaga el bloque Cabina.

| Atajo | Acción |
|---|---|
| 1 a 4 | Escena A a D |
| Re Pág / Av Pág | Preset anterior / siguiente |
| T | Afinador |
| F11 | Vista Escenario |
| Ctrl+S | Guardar preset |
| Doble clic en una perilla | Volver al valor inicial |
| Doble clic en un número | Escribir el valor |

Tus archivos quedan en `Documentos/GuitarraSC`, en las carpetas `Presets`, `NAM`, `IR` y `Grabaciones`.

## Compilar

Requisitos: Windows 10 u 11 de 64 bits, procesador con AVX2, Git, CMake 3.24 o superior, Ninja y [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw) (UCRT, x86_64).

```powershell
git clone --recurse-submodules https://github.com/ludwincadmielsalinasluciano/GuitarraSC.git
```

```powershell
.\build.ps1
```

El resultado es `build\GuitarraSC.exe` y `build\GuitarraSC.vst3`. Con `.\build.ps1 -Instalar` el plugin se copia a tu carpeta de VST3.

### Pruebas

`ctest --test-dir build --parallel 4` ejecuta siete grupos en unos segundos:

| Grupo | Qué comprueba |
|---|---|
| dsp, bloques | Filtros, convolución y cada bloque a varias frecuencias, sin chasquidos ni valores inválidos |
| nam | Modelos de ejemplo A1 y A2, volumen y cambio de frecuencia |
| motor | Cero reservas de memoria en el hilo de audio, colas, afinador y grabación |
| presets | Guardar, abrir, escenas, MIDI y archivos dañados |
| interfaz | Dibuja las pantallas en `build/capturas` |
| vst3 | Carga el plugin como un DAW, automatiza, guarda su estado y abre su ventana |

### Modos de consola

```powershell
.\build\GuitarraSC.exe --procesar entrada.wav salida.wav "Solo cantado"
```

```powershell
.\build\GuitarraSC.exe --interfaces informe.txt
```

El primero pasa un WAV por un preset. El segundo anota qué interfaces de audio ve el programa y cuál abre.

## Documentos

- [PLAN.md](PLAN.md): decisiones, fases y riesgos.
- [THIRD_PARTY.md](THIRD_PARTY.md): componentes y licencias.
