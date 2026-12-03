# Reglas de Musi

Reglas del proyecto y datos de la maquina del usuario. Leer antes de compilar
o tocar rutas.

## Maquina del usuario (Ansmoun)

- Copia local del repo: `~/proyectos/musi`
- raylib 6 compilada en: `/home/ansmoun/Descargas/raylib`
- Linux. `ffmpeg` en el PATH (necesario para M4A/MP3/FLAC/OGG).

## Compilar y correr en esa maquina

raylib NO esta instalada en el sistema: siempre pasar la ruta de la libreria.

```bash
cd ~/proyectos/musi
make RAYLIB_LIB_PATH=/home/ansmoun/Descargas/raylib/build/raylib/libraylib.so
./build/musi
```

Las cabeceras se deducen solas (`../../src` respecto a la libreria). Si
estuvieran en otra parte, anadir ademas
`RAYLIB_INCLUDE=/home/ansmoun/Descargas/raylib/src`.

## Instalador de un paso

`sh install.sh` trae la ultima version del codigo, compila (usa la raylib del
sistema si hay; si no, compila una en `./raylib`), pregunta si instalar el APK
en un dispositivo Android por adb y arranca el juego. Es la via preferida
cuando solo se quiere jugar; para desarrollar, usar el `make` de arriba que
apunta a la raylib 6 del usuario.

## Android

- APK precompilado en la raiz: `musi-android-debug.apk`.
- Instalar en dispositivo conectado: `adb install -r musi-android-debug.apk`.
- Regenerar el APK: `sh tools/build_apk.sh` (requiere `ANDROID_NDK`,
  `ANDROID_SDK` y `RAYLIB_SRC`).
