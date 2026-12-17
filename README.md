# Musi

Juego de ritmo para Linux donde **tú pones la música**: arrastra tus canciones
(M4A/AAC, MP3, FLAC, OGG, WAV, OPUS...) y Musi genera los pasos automáticamente
para que juegues tu propia biblioteca.

Hecho en C con [raylib 6](https://www.raylib.com). Un solo binario, sin
instaladores.

![gameplay](https://img.shields.io/badge/hecho%20con-raylib%206-red)

## Características

- **Generación automática de charts**: detección de onsets por flujo espectral
  (FFT), estimación de BPM por autocorrelación y cuantización a la rejilla de
  semicorcheas. Las notas se asignan a 4 carriles según el contenido
  espectral del golpe (graves a la izquierda, agudos a la derecha).
- **Formatos**: WAV se decodifica de forma nativa; cualquier otro formato
  pasa por `ffmpeg` (incluye M4A/AAC, el motivo de este proyecto).
- **4 dificultades** (EASY a EXPERT) generadas del mismo análisis: cambian la
  densidad de notas y el mínimo intervalo entre golpes.
- **Modos de 3, 4 y 5 teclas** (3K: D F J, 4K: D F J K, 5K: D F ESPACIO J K,
  con flechas como alternativa): el chart se genera y se cachea por modo,
  y los récords se guardan por canción + dificultad + modo.
- **Juicios** PERFECT / GREAT / GOOD / MISS, combo, puntuación sobre 1.000.000,
  precisión y rango SS–D. Insignias de **FULL COMBO** y **ALL PERFECT** en los
  resultados.
- **Navegador con búsqueda incremental**: escribe para saltar a la canción
  cuyo nombre empiece por lo tecleado (BACKSPACE corrige, se limpia sola al
  cabo de un segundo).
- **Pulido**: highway a pantalla completa (las notas caen hasta los
  receptores, junto al borde inferior), partículas y anillos al acertar,
  fondo que pulsa con los graves de la canción, efectos de sonido CC0
  (Kenney) en juicios y menús, pausa, pantalla de resultados y récords
  persistidos. ESC siempre va atrás o abre la pausa; nunca cierra el juego.
  Los menús se pueden usar con teclado o ratón.
- **Caché de análisis**: cada canción/dificultad se analiza una sola vez
  (en `~/.cache/musi`), el siguiente intento arranca al instante.
- **Offset de audio** calibrable en vivo y velocidad de scroll ajustable
  durante la partida.

## Diagnostico rapido

Variables de entorno para depurar sin tocar codigo:
`MUSI_SCREEN=titulo|browser|opciones` (pantalla inicial), `MUSI_SHOT=/ruta.png`
(captura a los 2 s), `MUSI_TONE=1` (tono de prueba del motor de audio),
`MUSI_NO_VSYNC=1` y `MUSI_FRAME_LOG=1` (registra todo frame que tarde mas de
50 ms; con MUSI_DEBUG=1 van al log con marca de tiempo). `MUSI_INPUT_LOG=1`
registra cada tecla recibida (en Android va siempre al log de arranque).
`MUSI_SHOT` acepta rutas relativas al directorio del juego.

Documentación técnica: [benchmark del generador de charts](docs/benchmark-generador.md),
[diagnóstico del decodificador M4A en Android](docs/diagnostico-m4a-android.md).

## Requisitos

- Linux
- `gcc` o `clang` y `make`
- [raylib](https://github.com/raysan5/raylib) 5.5+ (probado con 6.x)
- `ffmpeg` en el PATH — necesario para M4A/MP3/FLAC/OGG
  (`sudo apt install ffmpeg`)

## Compilar

También hay un instalador de un solo paso: descarga la última versión del
código, compila (raylib incluida si falta), pregunta si quieres instalar el
APK en un dispositivo Android conectado por adb y arranca el juego:

```bash
sh install.sh
```

```bash
make            # binario en build/musi
make test       # tests de análisis, decodificación y persistencia
make bench      # benchmark del generador de charts (docs/benchmark-generador.md)
```

Si raylib no está instalada en el sistema y la compilaste en su propio directorio
(por ejemplo `~/Descargas/raylib`), pasa la ruta a la librería con `RAYLIB_LIB_PATH`:

```bash
make RAYLIB_LIB_PATH=~/Descargas/raylib/build/raylib/libraylib.so
```

El Makefile deduce de ahí las cabeceras (`../../src` respecto a la librería) y
añade un `rpath` para que el binario encuentre la librería al ejecutar. Si las
cabeceras están en otra parte, añade también `RAYLIB_INCLUDE=/ruta/raylib/src`.

El código es compatible con raylib 5.5 y 6.x (ver `src/compat.h`).

## Diagnóstico

El juego registra cada etapa del arranque (con uso de memoria) en stderr y en
`~/.cache/musi/startup-<pid>.log`; si crashea, escribe la señal y el último
paso alcanzado. No se usa MSAA (rompe la ventana en GPU antiguas). Para aislar
problemas de driver hay un interruptor en runtime:

```bash
MUSI_NO_VSYNC=1 ./build/musi   # desactiva el hint de vsync
```

Sobre el sonido:

- El menu reproduce `music/demo.wav` (pista demo sin copyright) usando el
  pipeline de audio propio de raylib. Si se oye en el menu pero no durante el
  juego, el problema esta en la reproduccion del juego; si tampoco se oye en
  el menu, es del backend de audio del sistema.
- `MUSI_TONE=1 ./build/musi` reproduce un tono de 440 Hz durante 3 s y sale
  (codigo 0 si el motor escribio audio, 3 si no).
- Si no se oye nada, revisa `volume=` en `~/.config/musi/config.ini`; el log
  de arranque imprime el volumen configurado y avisa si es 0.
- Para un diagnostico completo del sistema de sonido hay un script que prueba
  el audio por tres caminos independientes (ALSA directo, PulseAudio/PipeWire
  y el motor del juego) y guarda un informe listo para compartir:

```bash
sh tools/diag_audio.sh          # informe + 3 pruebas de tono
sh tools/diag_audio.sh --fix    # ademas sube y des-silencia Master/PCM
```
- Si ALSA directo suena pero PulseAudio/PipeWire no (prueba 1 si, prueba 2
  no), el servidor de sonido esta roto y miniaudio le envia el audio sin que
  se oiga. Como arreglo rapido, `pulseaudio -k` obliga a miniaudio a caer a
  ALSA hasta que se reinicie el servidor.
- Para aislar que camino exacto de la API de raylib falla hay una sonda sin
  ventana que reproduce tonos paso a paso y pregunta si se oyeron (no toca
  raylib). Acepta la ruta de un MP3 opcional para probar el camino de
  streaming con mp3:

```bash
make probe
./build/audio_probe /ruta/a/una/cancion.mp3
```

## Jugar

```bash
./build/musi                # busca canciones en ./music
./build/musi ~/Música       # o la carpeta que quieras
```

También puedes **arrastrar canciones** (o una carpeta) sobre la ventana.

### Controles

| Tecla | Acción |
|---|---|
| `D` `F` `J` `K` (o flechas) | Golpear nota del carril |
| `↑` `↓` | Navegar menús / pausa |
| `←` `→` | Cambiar dificultad (navegador y opciones) |
| `ENTER` | Seleccionar / reintentar |
| `ESC` | Atrás / pausa |
| `O` | Opciones (offset, velocidad, volumen) |
| `R` | Refrescar carpeta / reiniciar en pausa |
| `1` `2` | Ajustar offset de audio en vivo (−/+ 5 ms) |
| `-` `=` | Velocidad de scroll en vivo |

Si las notas te suenan "atrasadas" respecto a lo que ves, sube el offset;
si las notas llegan antes de que suenen, bájalo.

## Cómo funciona el generador

1. La pista se pasa a mono y se calcula un **flujo espectral** (FFT de 1024
   puntos, hop de 256): suma de incrementos positivos de magnitud logarítmica.
2. Los picos del flujo sobre un umbral adaptativo (mediana local) son los
   **onsets**, con precisión de ~12 ms.
3. El **BPM** sale de la autocorrelación del envolvente de energía, con
   soporte armónico (tempo doble/mitad) y plegado al rango 85–170.
4. Cada onset se **cuantiza** a la rejilla de semicorcheas si está a menos de
   45 ms de ella; la fase de la rejilla se estima maximizando la alineación
   ponderada de los onsets.
5. El **carril** se elige con la energía por bandas del golpe (graves/medios/
   agudos) evitando repeticiones incómodas.
6. La dificultad filtra por percentil de fuerza e intervalo mínimo entre
   notas.

## Estructura

```
src/
├── main.c        arranque y bucle principal
├── ui.c          título, navegador, opciones, análisis y resultados
├── game.c        gameplay: juicios, combo, partículas, highway
├── audio.c       decodificador WAV nativo + ffmpeg + streaming
├── analysis.c    FFT, onsets, BPM, fases, carriles, caché de charts
├── util.c        configuración, récords, listado de canciones
├── text.c        fuente embebida (Orbitron, SIL OFL)
└── fontdata.h    bytes de la fuente
assets/orbitron.ttf + OFL.txt
tests/            tests sin ventana (análisis y decodificación)
```

## Licencias

- Código: MIT (ver `LICENSE`).
- Fuente [Orbitron](https://fonts.google.com/specimen/Orbitron): SIL Open Font
  License 1.1 (ver `assets/OFL.txt`).
