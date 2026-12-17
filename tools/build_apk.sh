#!/bin/sh
# build_apk.sh - compila musi para Android (arm64) y genera el APK instalable.
#
# Requiere:
#   ANDROID_NDK   ruta al NDK (ej: ~/Android/Sdk/ndk/<version>)
#   ANDROID_SDK   ruta al SDK (build-tools y platforms dentro)
#   RAYLIB_SRC    codigo fuente de raylib (se compila libraylib.a para Android)
#
# Uso:  sh tools/build_apk.sh
# Sale: build/musi-android.apk

set -e

ANDROID_NDK="${ANDROID_NDK:-$HOME/Android/Sdk/ndk/27.2.12479018}"
ANDROID_SDK="${ANDROID_SDK:-$HOME/Android/Sdk}"
RAYLIB_SRC="${RAYLIB_SRC:-$(cd "$(dirname "$0")/.." && pwd)/raylib/src}"

API=24
ARCH=arm64
BT="${ANDROID_BT:-$(ls -d "$ANDROID_SDK"/build-tools/* 2>/dev/null | sort | tail -1)}"
PLATFORM_JAR="${ANDROID_JAR:-$(ls "$ANDROID_SDK"/platforms/android-*/android.jar 2>/dev/null | sort -V | tail -1)}"
if [ ! -d "$RAYLIB_SRC" ]; then
    echo "== clonando raylib 6.2 en $(dirname "$RAYLIB_SRC") (para Android) =="
    git clone --depth 1 --branch 6.2 https://github.com/raysan5/raylib.git "$(dirname "$RAYLIB_SRC")"
fi
RAYLIB_SRC="$(cd "$RAYLIB_SRC" && pwd)"
case "$RAYLIB_SRC" in
    "$HOME"/Descargas/raylib*)
        echo "AVISO: se hara make clean en $RAYLIB_SRC (rompe tu build de escritorio)."
        echo "       Mejor deja que este script use ./raylib del repo."
        ;;
esac
echo "build-tools: $BT"
echo "android.jar: $PLATFORM_JAR"

echo "== 1/6 raylib para Android ($ARCH, API $API) =="
make -C "$RAYLIB_SRC" PLATFORM=PLATFORM_ANDROID ANDROID_NDK="$ANDROID_NDK" \
     ANDROID_ARCH="$ARCH" ANDROID_API_VERSION="$API" clean >/dev/null
make -C "$RAYLIB_SRC" PLATFORM=PLATFORM_ANDROID ANDROID_NDK="$ANDROID_NDK" \
     ANDROID_ARCH="$ARCH" ANDROID_API_VERSION="$API" -j4 >/dev/null

CC="$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android$API-clang"
GLUE="$ANDROID_NDK/sources/android/native_app_glue"

cd "$(dirname "$0")/.."
mkdir -p build/android

echo "== 2/7 classes.dex (activity de permisos) =="
JAVA_SRC=android/java/com/ansmoun/musi/MainActivity.java
rm -rf build/apk_classes
mkdir -p build/apk_classes
if command -v javac >/dev/null 2>&1; then
    javac --release 8 -classpath "$PLATFORM_JAR" \
          -d build/apk_classes "$JAVA_SRC"
else
    ECJ_JAR="${ECJ_JAR:-/tmp/ecj.jar}"
    ECJ_MAIN="$(unzip -p "$ECJ_JAR" META-INF/MANIFEST.MF | tr -d '\r' | awk -F': ' '/^Main-Class:/{print $2}')"
    if [ -n "$ECJ_MAIN" ]; then
        java -jar "$ECJ_JAR" -source 1.8 -target 1.8 -classpath "$PLATFORM_JAR" \
             -d build/apk_classes "$JAVA_SRC" -nowarn
    else
        java -cp "$ECJ_JAR" org.eclipse.jdt.internal.compiler.batch.Main \
             -source 1.8 -target 1.8 -classpath "$PLATFORM_JAR" \
             -d build/apk_classes "$JAVA_SRC" -nowarn
    fi
fi
CLASSFILES=$(find build/apk_classes -name '*.class')
"$BT/d8" --min-api $API --output build/apk_classes $CLASSFILES

echo "== 3/7 objetos de musi =="
OBJS=""
for f in src/*.c; do
    o="build/android/$(basename "${f%.c}").o"
    $CC -O2 -std=c11 -D_DEFAULT_SOURCE -DPLATFORM_ANDROID \
        -I"$RAYLIB_SRC" -I"$GLUE" -c "$f" -o "$o"
    OBJS="$OBJS $o"
done

echo "== 4/7 libmusi.so =="
$CC -shared -Wl,--wrap=fopen -Wl,-u,ANativeActivity_onCreate -o build/android/libmusi.so $OBJS \
    "$RAYLIB_SRC/libraylib.a" -landroid -lEGL -lGLESv2 -lOpenSLES -lmediandk -llog -lm -latomic

echo "== 5/7 recursos y APK base =="
rm -rf build/apk_assets build/apk_stage
mkdir -p build/apk_assets/music build/apk_stage/lib/arm64-v8a
cp -r assets/. build/apk_assets/
cp -r music/. build/apk_assets/music/
cp build/android/libmusi.so build/apk_stage/lib/arm64-v8a/

"$BT/aapt2" link -o build/musi-unsigned.apk \
    -I "$PLATFORM_JAR" \
    --manifest android/AndroidManifest.xml \
    --min-sdk-version $API --target-sdk-version 34 \
    --version-code 1 --version-name 1.0 \
    -A build/apk_assets

echo "== 6/7 libreria nativa y dex dentro del APK =="
cp -r build/apk_stage/lib build/musi-unsigned.apk.zipdir 2>/dev/null || true
mkdir -p build/apk_zip
cp build/musi-unsigned.apk build/apk_zip/musi.zip
mkdir -p build/apk_zip/lib/arm64-v8a
cp build/android/libmusi.so build/apk_zip/lib/arm64-v8a/
cp build/apk_classes/classes.dex build/apk_zip/
(cd build/apk_zip && zip -qr ../musi-unsigned.apk lib classes.dex)

echo "== 7/7 alineado y firma =="
KEYSTORE="${MUSI_KEYSTORE:-build/musi-debug.keystore}"
if [ ! -f "$KEYSTORE" ]; then
    keytool -genkeypair -keystore "$KEYSTORE" -alias musi -keyalg RSA -keysize 2048 \
        -validity 10000 -storepass musi1234 -keypass musi1234 \
        -dname "CN=Musi Debug, O=Musi, C=ES" >/dev/null
fi
"$BT/zipalign" -f 4 build/musi-unsigned.apk build/musi-aligned.apk
"$BT/apksigner" sign --ks "$KEYSTORE" --ks-pass pass:musi1234 \
    --key-pass pass:musi1234 --out build/musi-android.apk build/musi-aligned.apk
"$BT/apksigner" verify build/musi-android.apk && echo "APK verificado: build/musi-android.apk"
