#!/bin/sh
# fix_raylib_no_pulse.sh - fuerza a miniaudio (dentro de raylib) a usar ALSA
# en lugar de PulseAudio. Util cuando el servidor PulseAudio/PipeWire del
# sistema esta roto: miniaudio le envia el audio y se pierde en silencio,
# mientras que ALSA directo si funciona (prueba 1 de tools/diag_audio.sh).
#
# Parchea src/raudio.c con MA_NO_PULSEAUDIO y recompila raylib (cmake o make).
# Es idempotente: si ya esta parcheado, solo recompila.
#
# Uso: sh tools/fix_raylib_no_pulse.sh [ruta_raylib]
#      (por defecto: /home/ansmoun/Descargas/raylib)

RAYLIB="${1:-/home/ansmoun/Descargas/raylib}"
RAUDIO="$RAYLIB/src/raudio.c"

[ -f "$RAUDIO" ] || { echo "ERROR: no existe $RAUDIO"; exit 1; }

if grep -q MA_NO_PULSEAUDIO "$RAUDIO"; then
  echo "raudio.c ya estaba parcheado (MA_NO_PULSEAUDIO presente)"
else
  sed -i 's|#include "external/miniaudio.h"|#define MA_NO_PULSEAUDIO\n#include "external/miniaudio.h"|' "$RAUDIO" || { echo "ERROR: no se pudo parchear"; exit 1; }
  if grep -q MA_NO_PULSEAUDIO "$RAUDIO"; then
    echo "raudio.c parcheado: miniaudio usara ALSA y saltara PulseAudio"
  else
    echo "ERROR: no se encontro la linea de include en raudio.c"
    exit 1
  fi
fi

if [ -f "$RAYLIB/build/CMakeCache.txt" ]; then
  echo "recompilando raylib con cmake (puede tardar un poco)..."
  cmake --build "$RAYLIB/build" -j2 || { echo "ERROR: fallo la recompilacion con cmake"; exit 1; }
elif [ -f "$RAYLIB/Makefile" ]; then
  echo "recompilando raylib con make (puede tardar un poco)..."
  make -C "$RAYLIB" PLATFORM=PLATFORM_DESKTOP -j2 || { echo "ERROR: fallo la recompilacion con make"; exit 1; }
else
  echo "no encuentro el sistema de compilacion de raylib; recompilalo a mano"
  echo "tal como lo hiciste la primera vez y vuelve a lanzar este script con"
  echo "el parche ya aplicado"
  exit 1
fi

echo
echo "Listo. Ahora recompila y prueba el juego:"
echo "  cd ~/proyectos/musi"
echo "  make clean && make RAYLIB_LIB_PATH=$RAYLIB/build/raylib/libraylib.so"
echo "  ./build/musi"
