#!/bin/sh
# install.sh - baja la ultima version de Musi, la compila y ejecuta el juego.
#
# Uso:
#   sh install.sh            # desde cualquier sitio (o desde el propio repo)
#   sh install.sh ~/Musica   # argumentos extra se pasan al juego
#
# Pasos:
#   1. Actualiza (o clona) el codigo a la ultima version de la rama principal.
#   2. Comprueba dependencias; si raylib no esta instalada, la compila (6.2).
#   3. Pregunta si quieres instalar el APK en un dispositivo Android conectado
#      por adb (antes de arrancar el juego en el PC).
#   4. Compila y ejecuta el juego.
set -e

REPO_URL="https://github.com/Ansmoun/Musi"
RAYLIB_TAG="6.2"
APK="musi-android-debug.apk"

say() { printf '==> %s\n' "$*"; }
die() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

# --- 1. localizar (o crear) el repositorio -------------------------------
script_dir=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
if [ -n "$script_dir" ] && [ -f "$script_dir/Makefile" ] && [ -d "$script_dir/.git" ]; then
    APP_DIR="$script_dir"
elif [ -d "musi/.git" ]; then
    APP_DIR="$(cd musi && pwd)"
else
    say "Clonando Musi en ./musi"
    git clone "$REPO_URL" musi
    APP_DIR="$(cd musi && pwd)"
fi

say "Buscando la ultima version del codigo"
git -C "$APP_DIR" fetch origin
cur_branch=$(git -C "$APP_DIR" branch --show-current)
default_branch=$(git -C "$APP_DIR" ls-remote --symref origin HEAD \
    | awk '/^ref:/ { sub("refs/heads/", "", $2); print $2; exit }')
[ -n "$default_branch" ] || die "no se pudo determinar la rama principal del remoto"
git -C "$APP_DIR" pull --ff-only \
    || die "tu copia local tiene cambios que impiden actualizar; resuelvelos y vuelve a ejecutar"
if [ -n "$cur_branch" ] && [ "$cur_branch" != "$default_branch" ]; then
    printf 'AVISO: estas en la rama %s; el codigo mas reciente esta en %s\n' \
        "$cur_branch" "$default_branch"
fi
say "Codigo actualizado: $(git -C "$APP_DIR" log --oneline -1)"
cd "$APP_DIR"

# --- 2. dependencias ------------------------------------------------------
command -v cc >/dev/null 2>&1 || command -v gcc >/dev/null 2>&1 \
    || die "falta un compilador de C (gcc o clang). Instalalo con: sudo apt install build-essential"
command -v make >/dev/null 2>&1 \
    || die "falta make. Instalalo con: sudo apt install build-essential"

if ! command -v ffmpeg >/dev/null 2>&1; then
    printf 'AVISO: falta ffmpeg; solo se reproducira WAV. Instalalo con: sudo apt install ffmpeg\n'
fi

RAYLIB_FLAGS=""
RAYLIB_USER="$HOME/Descargas/raylib"
RAYLIB_USER_LIB=""
for f in libraylib.so libraylib.a; do
    [ -f "$RAYLIB_USER/build/raylib/$f" ] && RAYLIB_USER_LIB="$RAYLIB_USER/build/raylib/$f" && break
done
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists raylib; then
    say "raylib del sistema: $(pkg-config --modversion raylib)"
elif [ -n "$RAYLIB_USER_LIB" ]; then
    say "Usando la raylib 6 del usuario en $RAYLIB_USER"
    RAYLIB_FLAGS="RAYLIB_LIB_PATH=$RAYLIB_USER_LIB"
    [ -d "$RAYLIB_USER/src" ] && RAYLIB_FLAGS="RAYLIB_INCLUDE=$RAYLIB_USER/src $RAYLIB_FLAGS"
else
    say "raylib no encontrada ni en el sistema ni en ~/Descargas/raylib; compilando raylib $RAYLIB_TAG en ./raylib"
    if [ ! -d raylib/.git ]; then
        git clone --depth 1 --branch "$RAYLIB_TAG" https://github.com/raysan5/raylib.git raylib
    fi
    make -C raylib/src raylib -j4 \
        || die "no se pudo compilar raylib (¿faltan cabeceras de desarrollo? prueba: sudo apt install libx11-dev libxrandr-dev libgl1-mesa-dev)"
    RAYLIB_FLAGS="RAYLIB_LIB_PATH=$APP_DIR/raylib/src/libraylib.a"
fi

# --- 3. APK por adb (opcional, antes de correr) ---------------------------
printf '¿Instalar el APK (%s) en un dispositivo Android conectado por adb? [s/N] ' "$APK"
read -r respuesta || respuesta=""
case "$respuesta" in
    s|S|si|SI|Si|y|Y|yes|YES)
        command -v adb >/dev/null 2>&1 \
            || die "adb no esta instalado (paquete android-tools-adb o platform-tools del SDK)"
        [ -f "$APK" ] || die "no se encontro $APK; generalo antes con: sh tools/build_apk.sh"
        if adb get-state >/dev/null 2>&1; then
            say "Instalando APK en el dispositivo"
            adb install -r "$APK"
            say "APK instalado; buscadeslo como 'Musi' en el launcher"
        else
            die "no hay ningun dispositivo conectado (¿depuracion USB activada y autorizada?)"
        fi
        ;;
    *)
        say "Saltando instalacion del APK"
        ;;
esac

# --- 4. compilar y correr -------------------------------------------------
say "Compilando Musi"
make $RAYLIB_FLAGS
say "Arrancando Musi (las canciones se buscan en ./music; puedes pasar otra carpeta)"
exec ./build/musi "$@"
