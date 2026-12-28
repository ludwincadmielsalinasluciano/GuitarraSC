# GuitarraSC

Procesador de guitarra y bajo para Windows. Carga capturas de [Neural Amp Modeler](https://www.neuralampmodeler.com/) y respuestas de cabina, trae amplificadores y efectos propios, y tiene una vista para tocar en vivo. Funciona como aplicación y como plugin VST3.

![Ventana principal](docs/principal.png)

## Qué hace

- **126 aparatos inspirados en equipos reales**, y cada uno dice en cuál: 20 amplificadores, 12 cabinas con 6 micrófonos, 30 pedales de ganancia, 7 ecualizadores, 8 delays, 8 reverbs, compresores, wahs y modulaciones. La lista completa, con marca y modelo, está en [docs/APARATOS.md](docs/APARATOS.md).
- **Cadena libre.** Hasta 20 bloques en cualquier orden.
- **Dos caminos en paralelo.** Dos amplis a la vez, uno a cada lado, o los graves limpios y los agudos con distorsión.
- **Igualador.** Acerca tu tono al de una grabación: le das un WAV, FLAC o MP3, tocas 15 segundos y corrige la diferencia de graves, medios y agudos. No copia la distorsión ni el ambiente del original.
- **Sostener.** Pisas y el acorde se queda sonando como colchón mientras tocas encima.
- **Capturas NAM** A1 y A2, con volumen igualado y calibración de entrada. Se adaptan a la frecuencia de tu interfaz.
- **Cabinas** incluidas o tus propias IR en WAV, AIFF o FLAC.
- **25 presets de fábrica** que suenan sin descargar nada.
- **Ocho escenas con nombre por preset** (Verso, Coro, Puente…). Cada una recuerda qué bloques suenan y sus valores. Al cambiar, el delay y la reverb terminan su cola.
- **Pedalera de ocho pulsadores siempre a la vista**, con tres modos: Pedales, Escenas y Presets. **En vivo** la pone a pantalla completa.
- **Afinador, tempo por toques, grabación a WAV** y puerta de ruido.
- **MIDI.** Aprende CC, notas y cambios de programa. Con clic derecho en una perilla la asignas a un pedal; los pulsadores se enseñan en **Audio**.

![En vivo, en modo Pedales](docs/en-vivo.png)

## La ventana

- **Arriba, la cadena.** Debajo de cada aparato están la marca y el modelo que lo inspiran. Haz clic en él para abrir sus controles y en su pulsador para encenderlo o apagarlo. Arrástralo para moverlo y pulsa **+** para agregar otro. A los lados están los niveles de entrada y salida.
- **Abajo, la pedalera.** Los controles del aparato elegido ocupan su sitio; **Listo** o Esc la devuelven. Un clic en el dibujo grande abre la lista de modelos para cambiarlo por otro. **Ocultar** deja más espacio a la cadena.
- **La biblioteca** se abre con el nombre del preset, con su botón o con la tecla B. Tiene presets, capturas NAM, IR y bloques; los tres últimos se arrastran a la cadena. Los bloques se filtran por familia y se buscan por nombre, marca o modelo. El código de cada preset, como 1C, es su banco y su pulsador.

![Biblioteca abierta en Bloques](docs/biblioteca.png)

![Un amplificador con sus controles](docs/ampli.png)

![Ecualizador gráfico](docs/ecualizador.png)

### Qué dicen las luces

Los colores significan lo mismo que en SecuenciasSC, PianoSC y MonitoreoSC, pero el fondo es más oscuro. Lo encendido se tiñe de su color con el borde brillante; lo apagado queda gris.

| Color | Qué indica |
|---|---|
| Verde | Lo que suena: el preset activo, la salida y el nivel. En el afinador, la cuerda está afinada |
| Cian | Lo elegido o encendido: la escena activa, el aparato que tienes abierto y los botones pulsados |
| Ámbar | Lo que sigue: la próxima escena o el próximo preset |
| Magenta | El tempo, que late al ritmo |
| Rojo | La señal satura, la entrada está apagada o se está grabando |
| Lima | El canal de la guitarra |
| Gris claro en **Silenciar** | La salida está cortada |

| Luz | Qué indica |
|---|---|
| Resplandor al pie de un aparato | Está encendido y crece con la señal. Los apagados quedan en penumbra |
| Cable | Hasta dónde llega el sonido y con cuánta fuerza. Toma el color del último aparato que lo cambió |
| Cuadros de color en los pulsadores y en la biblioteca | Los bloques de esa escena o de ese preset. Los apagados se ven grises |
| Medidores | Verde, amarillo y, en los últimos 3 dB, rojo |

La ventana se ajusta sola: se puede encoger hasta 728 x 462, y en un monitor grande crecen la letra y los controles. En una pantalla vertical los pulsadores pasan a dos columnas.

El punto junto al tempo parpadea al ritmo. Para dejar quietos ese punto y los destellos del cable, apaga **Luces en movimiento** en **Audio y MIDI**.

## Primer uso

1. Conecta la guitarra a tu interfaz y ponte audífonos.
2. Abre `GuitarraSC.exe` y entra en **Audio y MIDI**, el último botón de arriba a la derecha. Elige tu interfaz, con ASIO si tiene controlador propio, y un bloque de 64 o 128 muestras.
3. Vuelve y pulsa **Activar entrada**. Arranca apagada para que el micrófono del portátil no acople. También se apaga sola si la interfaz se desconecta.
4. Haz clic en **Entrada** y ajusta la ganancia: tocando fuerte, el medidor debe quedar en verde o amarillo.

Para usar capturas, pulsa **TONE3000** en la pestaña NAM, descarga archivos `.nam` y arrástralos a la ventana. Si la captura ya incluye cabina, apaga el bloque Cabina.

| Atajo | Acción |
|---|---|
| 1 a 8 | Pulsadores 1 a 8. Con un panel abierto o la pedalera oculta, escenas 1 a 8 |
| M | Cambiar entre Pedales, Escenas y Presets |
| B | Abrir o cerrar la biblioteca |
| Esc | Cerrar el panel o la vista abierta |
| Alt+← / Alt+→ | Mover el bloque elegido, también dentro y fuera de los caminos |
| Alt+↑ / Alt+↓ | Pasar el bloque al camino A o B |
| Clic derecho en una escena | Ponerle nombre, copiarla o vaciarla |
| Re Pág / Av Pág | Preset anterior / siguiente |
| T | Afinador |
| F11 | En vivo |
| Ctrl+S | Guardar preset |
| Doble clic en una perilla | Volver al valor inicial |
| Doble clic en un número | Escribir el valor |

Tus archivos quedan en `Documentos/GuitarraSC`, en las carpetas `Presets`, `NAM`, `IR`, `Referencias` y `Grabaciones`.

### Dos caminos

Clic derecho en un ampli y **Poner una copia en paralelo**, o pulsa **+** en un hueco y elige **Dos caminos en paralelo**. Arrastra bloques a la fila A o B. En **Unir** ajustas nivel y panorama de cada camino; en **Separar** decides si cada uno lleva todo, una banda o un lado.

![Dos amplis en estéreo](docs/caminos.png)

### Igualador

1. Agrega el bloque **Igualador**: al principio de la cadena para imitar otra guitarra, al final para acercarte a un disco.
2. Con el bloque abierto, arrastra una grabación a la ventana. Funciona mejor un trozo con la guitarra sola.
3. Enciende **Medir mi sonido** y toca algo parecido durante 15 segundos. Ajusta **Cantidad** a tu gusto y guarda el preset.

![Igualador](docs/igualador.png)

### Pedalera MIDI

En **Audio** pulsa **Pulsador 1** y pisa el primer pedal; repite con los demás y con **Cambiar de modo**.

| Modo | Qué hace cada pulsador |
|---|---|
| Pedales | Enciende o apaga su bloque. En Sostener retiene el acorde y en el altavoz giratorio cambia de lento a rápido |
| Escenas | Elige la escena 1 a 8 |
| Presets | Elige un preset del banco de ocho en el que estás |

Con clic derecho en un bloque eliges su pulsador, y si debe sonar **igual en todas las escenas**. Sostener e Igualador vienen así.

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

`ctest --test-dir build --parallel 4` ejecuta diez grupos en unos segundos:

| Grupo | Qué comprueba |
|---|---|
| dsp, bloques | Filtros, convolución y cada bloque a varias frecuencias, sin chasquidos ni valores inválidos |
| nam | Modelos de ejemplo A1 y A2, volumen y cambio de frecuencia |
| motor | Cero reservas de memoria en el hilo de audio, colas, afinador y grabación |
| presets | Guardar, abrir, escenas, MIDI y archivos dañados |
| caminos | Suma plana del cruce, panorama, colas y cero reservas de memoria con dos caminos |
| nuevos | Sostener estable, velocidad del giratorio, trémolo al tempo y precisión del Igualador |
| pedalera | Ocho escenas, modos de los pulsadores, MIDI por nota y PC, y presets de la 0.1 |
| interfaz | Teclas, arrastres y paneles. Dibuja las pantallas en `build/capturas` |
| vst3 | Carga el plugin como un DAW, automatiza, guarda su estado y abre su ventana |

Para revisar el aspecto sin abrir la aplicación hay dos herramientas que no forman parte de las pruebas:

```powershell
.\build\gsc_tests.exe vistas build\vistas
```

Dibuja la ventana en seis tamaños: portátil al 125 %, monitor, ventana chica, monitor grande, ultraancho y vertical. Con el nombre de un tamaño al final dibuja solo ese, y con `aparatos`, una lámina con todos.

```powershell
.\build\gsc_tests.exe cpu 10
```

Abre la ventana en la pantalla principal y mide cuánto procesador gasta en dibujarse.

### Modos de consola

```powershell
.\build\GuitarraSC.exe --procesar entrada.wav salida.wav "Solo cantado"
```

```powershell
.\build\GuitarraSC.exe --interfaces informe.txt
```

El primero pasa un WAV por un preset. El segundo anota qué interfaces de audio ve el programa y cuál abre.

## Documentos

- [docs/APARATOS.md](docs/APARATOS.md): cada aparato con la marca y el modelo que lo inspiran.
- [PLAN.md](PLAN.md): decisiones, fases y riesgos.
- [THIRD_PARTY.md](THIRD_PARTY.md): componentes y licencias.
