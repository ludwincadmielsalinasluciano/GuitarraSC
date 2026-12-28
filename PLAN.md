# Plan de GuitarraSC

Procesador de guitarra y bajo para Windows. Carga capturas NAM y respuestas de cabina, trae amplificadores y efectos propios y está pensado para tocar en vivo. Se entrega como aplicación independiente y como plugin VST3, para poder abrirlo en PianoSC, REAPER u otro DAW.

## Qué se toma de cada referencia

| Referencia | Qué se revisó | Qué se lleva a GuitarraSC |
|---|---|---|
| Tonocracy | Guía de inicio rápido oficial | Ventana con biblioteca, cadena de señal, panel del amplificador y parámetros. Entrada y salida globales que no se guardan en el preset. Ajuste del nivel de la interfaz en dBu. Compresión de altavoz también para capturas NAM. Grabación de la salida. |
| Neural Amp Modeler | Código de NeuralAmpModelerCore 0.6.2 | Motor oficial para archivos `.nam` A1 y A2, con normalización de volumen y calibración de entrada. |
| TONE3000 | Guía del plugin | Cadena de mosaicos, puerta de ruido con expansor antes del primer bloque y arrastrar archivos o carpetas. |
| ToneGrid | Página oficial y reseñas | Pedalera en una sola vista, capturas NAM como pedal, ambiente con cola al cambiar de preset y MIDI Learn. |
| [Infinite](https://infiniteengine.pro/) | Página oficial, lista de efectos y vídeo de presentación | Ocho escenas con nombre, pedalera con tres modos, caminos en paralelo, igualación de tono con una grabación, acorde sostenido, altavoz giratorio y trémolo al tempo. Desde la 0.3, también la distribución de la ventana: cadena arriba, pedalera abajo, niveles a los lados y controles en tarjetas. Hoy es para Mac, iPhone y iPad y anuncia Windows para más adelante; GuitarraSC ya funciona en Windows. |

No se copian marcas, gráficos, presets ni capturas de esas aplicaciones. Los pedales, amplis y cabinas son dibujos propios.

## Decisiones

1. **C++20, JUCE 8.0.12 y NeuralAmpModelerCore 0.6.2.** Es la misma base de PianoSC y compila con las herramientas ya instaladas. El audio de guitarra necesita ASIO y latencia baja, algo que una página web no ofrece.
2. **Un motor, dos formatos.** `Engine` no conoce la interfaz ni el formato. La aplicación y el VST3 lo usan igual.
3. **El hilo de audio no reserva memoria, no espera candados y no lee archivos.** Las cadenas nuevas se construyen fuera, se publican con un puntero atómico y las viejas se destruyen en el hilo de mensajes.
4. **Cambio de preset sin corte.** La cadena anterior deja de recibir señal y conserva las colas de delay y reverb mientras entra la nueva.
5. **Suena sin descargas.** Los amplificadores y cabinas incluidos son modelos propios calculados en la aplicación. Las capturas NAM las agrega el usuario.
6. **Presets en JSON**, uno por archivo, con ocho escenas cada uno. Los de la 0.1, con cuatro, se abren igual.
7. **Dos caminos, no un grafo libre.** Separar y Unir van siempre por parejas y no se anidan, aunque puede haber varias parejas seguidas. Cubre dos amplis, cruce de bajo y mezcla en paralelo sin convertir la pedalera en un diagrama de cables.
8. **El Igualador solo ecualiza.** Mide el balance por tercios de octava, de 63 Hz a 12,7 kHz, y lo corrige con filtros sin latencia. Lo medido se guarda en el preset.

## Cadena

```
Entrada (canal, nivel, calibración dBu) → Puerta → [hasta 20 bloques, con tramos en dos caminos] → Salida (nivel, limitador)
                     └→ Afinador
```

| Grupo | Bloques |
|---|---|
| Dinámica | Compresor, Volumen |
| Ganancia | Boost, Overdrive, Distorsión, Fuzz, Captura NAM |
| Amplificador | Amplificador propio con cuatro voces, Captura NAM |
| Cabina | Cuatro cabinas propias, IR en WAV |
| Tono | Ecualizador paramétrico, Wah, Igualador |
| Modulación | Chorus, Flanger, Phaser, Trémolo, Altavoz giratorio |
| Tiempo | Delay, Reverb con brillo de octava, Sostener |
| Caminos | Separar, Unir |
| Afinación | Transpositor |

## Fases

### Fase 1. Base utilizable (hecha en la versión 0.1.0)

- Motor, bloques, puerta, afinador, presets, escenas y biblioteca.
- Interfaz con cadena, panel de bloque, biblioteca, afinador y vista Escenario.
- MIDI: Program Change para presets y MIDI Learn para controles.
- Grabación de la salida a WAV.
- Aplicación independiente y VST3.
- Pruebas automáticas de audio, del VST3 cargado en un anfitrión y capturas de pantalla de la interfaz.

Falta comprobar con una guitarra real: el tono de los presets de fábrica se niveló con mediciones y señal sintética, no de oído.

### Fase 2. Directo (hecha en la versión 0.2.0)

- Ocho escenas con nombre, copiar y vaciar escenas, y bloques que no cambian con ellas.
- Pedalera de ocho pulsadores en modo Pedales, Escenas o Presets. MIDI por CC, nota y cambio de programa.
- Dos caminos en paralelo con cruce de bandas, panorama, retardo y fase.
- Igualador, Sostener, Altavoz giratorio, Trémolo al tempo y respuesta del pedal de volumen.
- El parámetro Escena del VST3 pasó de 4 a 8 valores: en un proyecto de DAW hecho con la 0.1 hay que revisar su automatización.

### Interfaz nueva (versión 0.3.0)

- La cadena y la pedalera se ven a la vez. El panel del aparato elegido ocupa el sitio de la pedalera.
- La biblioteca pasa a ser un cajón, y la entrada y la salida tienen su nivel siempre a la vista. La salida se puede silenciar.
- Las escenas van del 1 al 8 en vez de la A a la H, igual que los pulsadores. Los presets llevan código de banco y pulsador. Los archivos no cambian.
- El afinador ocupa toda la ventana y la vista Escenario se llama En vivo.
- Pedales, amplis y cabinas conservan su dibujo.

### Luces y transparencias (después de la 0.3.0)

- Cada luz indica algo: la sala toma el color de la escena, el cable brilla con el nivel real de cada tramo y el foco blanco marca lo que se edita. No hay luces de adorno que se muevan solas.
- Los paneles son de vidrio sobre un fondo común. Los colores vivos quedan reservados a escenas, bloques y modos.
- El movimiento se controla con un ajuste propio, **Luces en movimiento**, y no con el de animaciones de Windows.
- El dibujo de cada aparato y el del fondo se guardan hechos. Con señal continua, la ventana pasó del 19 % al 28 % de un núcleo en el equipo de desarrollo.

### Paleta de escenario de la casa (después de la 0.3.0)

- GuitarraSC usa la misma paleta y el mismo cristal que SecuenciasSC (allí, decisiones D-050 y D-051). Están en `src/ui/StageStyle.h`, que no depende del resto de la app y se copia igual en PianoSC.
- Sustituye a la sala que tomaba el color de la escena: ahora cada color significa una sola cosa y el fondo es casi negro, con tres luces apenas visibles. Los pedales, amplificadores y cabinas conservan su dibujo y sus colores.
- Aquí nada flota sobre contenido en movimiento, así que no hay desenfoque: los paneles son translúcidos con brillo en el borde, y los menús y diálogos, opacos.
- `src/ui/ScreenFit.h` ajusta la escala a la ventana, en la aplicación y en el plugin. La ventana mínima bajó de 1040 x 660 a 728 x 462.
- Consumo en el equipo de desarrollo, en porcentaje de un núcleo. Las cifras varían unos 5 puntos entre mediciones:

| Situación (1920 x 1001) | Antes | Ahora |
|---|---|---|
| Principal, tocando | 42 | 42 |
| En vivo, tocando | 20 | 17 |
| Aplicación completa en reposo, con su audio | 35 | 37 |

- Para no pasarse se quitó el halo ancho detrás de cada aparato, los medidores guardan sus luces ya dibujadas y cada cuadro repinta solo la zona que cambia.

### Sonido menos artificial, más aparatos y noche (versión 0.4.0)

- **Por qué sonaba artificial.** Las distorsiones generaban espejos (notas falsas) a solo 26-34 dB de la nota, las cabinas eran curvas demasiado lisas y las reverbs tardaban en llenarse. Medido con el mismo método antes y ahora:

| Medida | 0.3.0 | 0.4.0 |
|---|---|---|
| Espejos de overdrive, distorsión y fuzz al máximo, frente a la nota | −34, −26 y −29 dB | −68, −62 y −63 dB |
| Relieve fino de la cabina, 200 Hz a 6 kHz | 0.5 a 0.7 dB | 1.2 a 1.4 dB |
| Densidad de ecos de la placa a los 25 ms (1 es ruido natural) | 0.14 | 0.86 |

- **Catálogo.** Cada bloque tiene una lista de modelos (`ModelInfo` en `src/engine/Block.h`) con nombre propio, marca, modelo, descripción y colores. La interfaz, las pruebas y `docs/APARATOS.md` salen de esa lista. Los nombres propios van en el aparato; la marca, solo como inspiración.
- **Niveles.** `tests/igualar.py` mide cada modelo y escribe `src/dsp/Trims.h`, para que cambiar de uno a otro no cambie el volumen. Se vuelve a pasar cuando se agrega o se toca un modelo.
- **Compatibilidad.** No cambian los identificadores ni el orden de los parámetros. Los presets anteriores abren igual, aunque su sonido sí cambia porque los circuitos son nuevos.
- **Noche.** `src/ui/StageStyle.h` ya no es la misma copia que la de PianoSC: fondo casi negro y lo encendido como vidrio teñido. Al traer cambios de una a otra hay que conservar esa diferencia.
- Dibujar la ventana cuesta lo mismo que antes: 26 % de un núcleo tocando y 19 % en vivo.

### Fase 3. Con guitarra e interfaz reales

- Medir latencia de ida y vuelta por interfaz y ajustar los presets de fábrica de oído.
- Repertorio por canción con preset, tono, tempo y notas; metrónomo; y enlace con PianoSC y SecuenciasSC.
- Deshacer y rehacer.
- Protección ante sobrecarga: apagar el bloque más pesado antes de que el audio se corte.

### Fase 4. Biblioteca en línea y práctica

- Buscar y descargar desde TONE3000 dentro de la aplicación. Necesita registrar la app y aceptar sus condiciones de API.
- Looper y pistas de acompañamiento.
- Instalador firmado y versión para Android o iPad, según interés.

## Riesgos

| Riesgo | Cómo se trata |
|---|---|
| JUCE no admite oficialmente MinGW | Parche pequeño ya usado en PianoSC. El CMake deja abierta la opción de MSVC. |
| Capturas pesadas en equipos modestos | Medidor de CPU visible y prueba de rendimiento con modelos A1 y A2. |
| Realimentación por el micrófono del portátil | La entrada arranca apagada y se vuelve a apagar si cambia el aparato de entrada. |
| Licencias | JUCE es AGPLv3 o comercial. NAM Core es MIT y Eigen es MPL2. Ver `THIRD_PARTY.md`. |
