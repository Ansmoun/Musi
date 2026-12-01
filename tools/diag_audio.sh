#!/bin/sh
# diag_audio.sh - diagnostico de audio de Musi
#
# Recoge el estado de ALSA/Pulse/PipeWire y toca un tono de prueba por cada
# camino disponible, en orden de aislamiento:
#   1. aplay  -> ALSA directo, sin servidor de sonido
#   2. paplay -> a traves de PulseAudio/PipeWire
#   3. MUSI_TONE=1 ./build/musi -> miniaudio (el motor del juego)
#
# Guarda un informe completo en audio-diag-<fecha>.txt; pega ese archivo en
# el chat para continuar el diagnostico.
#
# Uso:   sh tools/diag_audio.sh
#        sh tools/diag_audio.sh --fix   (ademas sube a 100% y des-silencia Master/PCM)

cd "$(dirname "$0")/.." || exit 1
OUT="audio-diag-$(date +%Y%m%d-%H%M%S).txt"
TONE="tools/tone.wav"

echo "Informe: $OUT"

{
  echo "== diagnostico de audio de Musi - $(date) =="
  echo
  echo "-- servidor de sonido en ejecucion --"
  ps aux 2>/dev/null | grep -Ei 'pulse|pipewire|jackd' | grep -v grep || echo "(ninguno)"
  echo
  echo "-- herramientas --"
  for t in aplay paplay pactl amixer alsamixer fuser; do
    command -v "$t" >/dev/null 2>&1 && echo "$t: presente" || echo "$t: NO presente"
  done
  echo
  echo "-- tarjetas ALSA --"
  cat /proc/asound/cards 2>/dev/null || true
  echo
  aplay -l 2>&1 || true
  echo
  echo "-- niveles del mezclador ALSA (Master) --"
  amixer get Master 2>&1 || true
  echo
  echo "-- niveles del mezclador ALSA (PCM) --"
  amixer get PCM 2>&1 || true
  echo
  echo "-- PulseAudio / PipeWire --"
  if command -v pactl >/dev/null 2>&1; then
    pactl info 2>&1 || true
    echo
    pactl list short sinks 2>&1 || true
    echo
    pactl list sinks 2>/dev/null | grep -E 'Name:|Description:|Mute:|Volume:|Default' || true
  else
    echo "pactl no esta instalado"
  fi
  echo
  echo "-- procesos usando /dev/snd --"
  if command -v fuser >/dev/null 2>&1; then
    fuser -v /dev/snd/* 2>&1 || true
  else
    echo "fuser no esta instalado"
  fi
} > "$OUT" 2>&1

if [ "$1" = "--fix" ]; then
  {
    echo
    echo "-- aplicando --fix: volumen 100% y sin silenciar --"
    amixer set Master 100% unmute 2>&1 || true
    amixer set PCM 100% unmute 2>&1 || true
  } >> "$OUT" 2>&1
  echo "(mezclador ALSA puesto al 100% y des-silenciado)"
fi

say() { printf '\n>>> %s\n' "$1"; }

if command -v aplay >/dev/null 2>&1; then
  say "PRUEBA 1/3: tono por ALSA directo (aplay). Deberia sonar AHORA durante 2 s."
  aplay -q "$TONE" 2>&1 | tee -a "$OUT" || true
  say "PRUEBA 1: has oido el tono? (enter para continuar)"
  read -r _ || true
else
  say "PRUEBA 1 omitida: aplay no esta instalado (sudo xbps-install alsa-utils)"
fi

if command -v paplay >/dev/null 2>&1; then
  say "PRUEBA 2/3: tono a traves de PulseAudio/PipeWire (paplay)."
  paplay "$TONE" 2>&1 | tee -a "$OUT" || true
  say "PRUEBA 2: has oido el tono? (enter para continuar)"
  read -r _ || true
else
  say "PRUEBA 2 omitida: paplay no esta instalado"
fi

say "PRUEBA 3/3: tono por el motor del juego (miniaudio, MUSI_TONE=1)."
if [ -x build/musi ]; then
  { MUSI_TONE=1 ./build/musi; echo "MUSI_TONE exit=$?"; } 2>&1 | tee -a "$OUT"
  say "PRUEBA 3: has oido el tono? (enter para finalizar)"
  read -r _ || true
else
  say "PRUEBA 3 omitida: no existe ./build/musi (compila antes con make)"
fi

cat >> "$OUT" <<'EOF'

== COMO LEER EL RESULTADO ==
- Prueba 1 suena y 2/3 no: el servidor PulseAudio/PipeWire esta roto o
  apuntando a un sink ficticio. Si en `pactl info` el sink por defecto se
  llama "auto_null", ese es el fallo. Prueba `pulseaudio -k` y relanza el
  juego para que miniaudio use ALSA directamente.
- Prueba 1 tampoco suena: el mezclador ALSA esta bajo o silenciado. Ejecuta
  `sh tools/diag_audio.sh --fix`, y sube Master/PCM con alsamixer.
- Las tres suenan pero el juego no: pega el informe en el chat.
EOF

echo
echo "Listo. Informe completo en: $OUT (pega su contenido en el chat)"
