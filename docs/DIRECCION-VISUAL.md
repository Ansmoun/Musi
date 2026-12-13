# Dirección visual de Musi — rev.1

Estado: propuesta BRAVO (2026-12-13). Pendiente de aprobación del COORD;
acción por defecto mientras tanto: aplicar esta dirección (decisión más
conservadora, documentada) pantalla por pantalla con A/B contra la versión
anterior.

## 1. Principio rector: legibilidad primero

La pantalla de juego debe leerse a velocidad alta: la nota es lo más
importante, todo lo demás es secundario y se aparta. En los menús, el nombre
de la canción y la acción siguiente dominan; la decoración nunca compite con
el texto.

## 2. Estética sobria (lo que NO quiere el admin)

Se elimina de toda la UI:

- Tabs/botones redondeados y coloridos (borde-radius alto, rellenos de
  colores vivos por elemento).
- Arcoíris de acentos: un solo acento de marca + colores de carril SOLO en
  notas/receptores (su función es identificar carril, no decorar).
- Glows grandes, paneles inclinados con sombra desplazada, notas flotantes
  de fondo, rejillas decorativas.

Se sustituye por:

- Superficies planas, esquinas rectas, bordes de 1 px (`#2A2E38`).
- Fondo casi negro neutro `#0B0C10`; paneles `#14161C` al 92–96 %.
- Texto principal `#E8EAED`, secundario `#9AA0A6` (contraste AA sobre panel).
- UN acento: `#C8CDD8` (gris claro frío) para selección/acción; el color de
  juicio (verde/azul/ámbar/rojo) solo aparece como feedback, no como deco.

## 3. Perspectivas (B1)

- **Highway 3D-lite**: carriles/notas con profundidad por transformación
  manual (punto de fuga arriba, estilo Beat Saber/Guitar Hero): el ancho de
  carril converge hacia el horizonte, las notas nacen pequeñas y lejanas y
  llegan al receptor a escala completa. Receptores en la parte baja, línea
  de golpe nítida. Referencia de lectura: osu!mania/DJMAX (layout) +
  Beat Saber (profundidad).
- Los menús ganan profundidad SUTIL (una capa: paneles sobre fondo, sin
  multi-capa decorativa) para coherencia con el highway.
- **Transiciones con movimiento coherente**: las pantallas entran/salen con
  deslizamiento vertical + fade corto (200–260 ms, easing out), como una
  cámara que sigue bajando por el highway. Nada de cortes secos ni zooms
  llamativos.

## 4. Jerarquía tipográfica (B2)

- Display (logo, títulos de pantalla): **Orbitron** (ya embebida, OFL) —
  reservada a 2–3 usos por pantalla.
- HUD/números (score, combo, precisión): fuente monoespaciada con dígitos
  tabulares (JetBrains Mono, OFL) para que el score no baile.
- Texto de UI (listas, opciones, ayuda): sans neutra legible (Inter, OFL).

Cada familia vive en `assets/fonts/` con su licencia citada en el commit y
en `CREDITS.md`; el mapeo rol→familia vive en el tema (data-driven, B5).

## 5. Contraste de referencias (por qué esta dirección)

- Beat Saber / Guitar Hero: profundidad del carril como identidad visual.
- osu!mania / DJMAX V: HUD sobrio, lectura de juicio instantánea, barra de
  timing fina.
- Muse Dash / Project Diva: feedback alegre — se toma el JUICIO (texto y
  color al golpear), no la saturación de fondo.

## 6. Criterio de aceptación por pantalla

Cada pantalla rediseñada se compara A/B (capturas `MUSI_SHOT` antes/después,
mismas condiciones: 1280x800, mismo delay) y debe cumplir:

1. Legible: texto principal ≥ 4.5:1 de contraste sobre su fondo.
2. Sobria: 0 esquinas redondeadas grandes, 0 rellenos coloridos de deco,
   ≤ 1 acento de marca.
3. 60 fps con animaciones activas (medido con contador interno).
4. El jugador distingue nota/juicio/combo sin buscarlos.
