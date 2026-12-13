# Hot-update de código en Android (sin recompilar el APK) — opciones y recomendación

Fecha: 2026-12-13 (BRAVO). Tarea misc del admin (2026-12-12): investigar y
proponer camino realista; NO implementar sin orden expresa.

## Problema

El ciclo actual en Android es: editar C → `tools/build_apk.sh` (gradle+NDK)
→ instalar APK completo (~30 s por vuelta). Para iterar UI/estética (mi
territorio) el coste dominante es el reempaquetado, no la compilación.

## Opciones evaluadas

### Opción A — Assets y datos data-driven ya cargados en caliente (RECOMENDADA)
- Qué: llevar a data TODO lo que no necesita código: temas/skins (ya hecho:
  `assets/themes/*.theme`), fuentes (hecho: `theme.font_*`), y sumar
  layout/estilo de menús (posiciones, tamaños, textos) a un `.theme`
  extendido, leído al cambiar de pantalla o en un tick lento (1 Hz).
- Coste: medio (re refactor de layout hacia tokens), riesgo bajo, cero NDK.
- Qué resuelve: iterar estética COMPLETA sin recompilar; el código C casi no
  cambia entre iteraciones de estilo.
- Verificación: cambiar `.theme` en el dispositivo (adb push a
  Android/data/files) y ver el cambio sin reiniciar.

### Opción B — Lógica en scripting embebido (Lua/WASM/JS)
- Qué: mover lógica de UI/flow a Lua (ej. lua 5.4 amalgamado, ~200 KB) con
  bindings a primitivas de raylib; el APK trae el intérprete y los scripts
  viven en almacenamiento accesible (editable con adb push).
- Coste: alto (bindings + duplicación de flujo), riesgo medio-alto
  (rendimiento en Celeron/Android barato, GC en el hilo de render).
- Qué resuelve: iterar LÓGICA sin recompilar (no solo estética).
- Contrapeso: el proyecto es C por decisión de producto; un runtime de
  scripting es una dependencia estructural nueva.

### Opción C — Dev-build con dlopen (libmusi.so hot-swap)
- Qué: separar el juego en libmusi.so + launcher mínimo; en dev, adb push de
  la .so recompilada y recarga (el launcher re-crea la app).
- Coste: alto en Android (selinux impide dlopen de app data sin
  extractNativeLibs + ajustes; recarga en caliente de estado vivo es frágil).
- Qué resuelve: iterar código real sin reinstalar; solo en dev-build firmado
  en debug, nunca en release.

## Recomendación

1. Corto plazo (esta línea de trabajo): **Opción A** — extender el sistema de
   temas ya entregado a layout/estilo data-driven. Resuelve el 80 % del
   dolor (iteración estética) sin dependencias nuevas ni riesgo de
   rendimiento. La iteración de LÓGICA sigue necesitando recompilar, pero la
   lógica cambia poco entre iteraciones de UI.
2. Si después se necesita iterar lógica en dispositivo: **Opción C en modo
   dev** (dlopen con `android:extractNativeLibs="true"` solo en el build
   debug), NO scripting: mantiene el producto en C puro.
3. Descartada Opción B para Musi: rompe la identidad C del proyecto y mete
   GC en el hilo de audio/render en hardware modesto.

## Pendiente si se aprueba implementar

- A: diseñar esquema de layout en `.theme` (tokens de posición/tamaño por
  pantalla), lector tolerante a faltantes, y recarga con tick lento.
- C: spike de dlopen en el build debug con extractNativeLibs, medir tiempo de
  recarga real en el dispositivo de prueba.
