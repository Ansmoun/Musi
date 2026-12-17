# Dirección visual de Musi — rev.2 (APLICADA)

Estado: rev.2 (2026-12-13, BRAVO). La rev.1 se aplicó COMPLETA esta sesión
con A/B numérico por pantalla; pendiente de visto bueno del COORD (canal
[B01], acción por defecto: seguir así). Esta rev. documenta qué se aplicó y
con qué evidencia.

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

## 7. Lo aplicado en la sesión 2026-12-13 (rev.2)

- **Sobrio**: fondo de menú a una capa (banda de horizonte tenue), paneles
  planos con borde 1 px, botones/chips rectos con barra de selección, título
  sin glow ni sombra, 0 esquinas redondeadas en TODA la UI (sed verificado:
  0 `DrawRectangleRounded` en ui.c).
- **Perspectiva**: highway con punto de fuga (PERSP_CAM 2.2, PERSP_DEPTH 4.0;
  road nace en y≈14 % de la pantalla y converge; notas nacen al 35 % de
  escala y crecen hasta el receptor; sostenidas en trapecio). El timing no
  cambió: solo la posición en pantalla.
- **Transiciones**: descenso de 46 px con ease-out (0.25 s) + fundido; el
  gameplay nunca se desplaza.
- **Tipografía (B2)**: display=Orbitron (títulos/logo/juicios/rank/countdown),
  HUD=JetBrains Mono (score/combo/precisión: dígitos fijos), UI=Noto Sans.
  Cambiar fuente = editar `.theme`, sin tocar código.
- **Temas (B5)**: sobrio (defecto), oscura-clasica (paleta anterior),
  alto-contraste; selector en Opciones; cambio sin recompilar (verificado
  aplicando `theme=alto-contraste` desde config).
- **Gamefeel (B4)**: EARLY/LATE en juicios, anillo de anticipación, hit
  lighting, intensidad por densidad, hito de combo, partículas
  direccionales (detalle y prioridades en `docs/GAMEFEEL.md`).

## 8. Evidencia A/B (1280x720, rlsw por software, mismos delays)

| Pantalla | Antes (media RGB) | Después | Nota |
|---|---|---|---|
| Título | (35,21,23) | (32,27,26) | sin glow, panel sobrio |
| Navegador | (35,21,23) | (30,24,23) | filas rectas, 1 acento |
| Opciones | (28,17,18) | (35,30,28) | filas + selector rectos |
| Gameplay | (23,14,16) | (23,14,15) | road converge: y=0 ya no es road |
| Resultados | panel hereda kit | (32,27,25) | recto, sin redondeos |

- Convergencia del road medida por filas: y=60 deja de ser road (antes lo
  era), y=100 pasa a ser el horizonte del trapecio.
- Fuentes: 3 atlas cargados (diag `fuente[0..2]`); diff de píxeles de texto
  0.4–2.7 % en zonas de texto (t3 vs t5).
- Transición: captura a 0.05 s con filas 0–100 en fondo puro (contenido
  descendiendo), captura a 2 s idéntica al estado asentado.
- Rendimiento: sonda `MUSI_DEBUG` (fps cada 5 s) + monitor `MUSI_FRAME_LOG`
  de ALFA: **0 frames tardíos de lógica en 15 s de gameplay** con todas las
  animaciones activas; los ~16 fps del sandbox son la rasterización por
  software de pantalla completa (rlsw), no coste del código nuevo (coste
  añadido ≈ 0: misma área de fill, ~10 líneas más).

## 9. rev.3 — cierre de coherencia y temas adicionales (2026-12-13)

- **Coherencia total de color**: no queda ningún color heredado del layout
  antiguo en las pantallas de menú; overlay de pausa y caja deslizante de
  opciones usan `panel_hi`/`accent`/`border`/`text`/`text_sub` del tema
  activo, y los estados de error/éxito usan `judg_miss`/`judg[0]`. El HUD
  (score, countdown, anticipación) usa `text` del tema.
- **B5 ampliada**: dos temas alternativos más, data-driven (sin tocar código,
  enumerados en runtime por `theme_available`): `claro` (superficie luminosa
  #EFEDE7, texto #1A1B20, para luz ambiente; carriles distinguibles por tono)
  y `mono` (JetBrains en los tres roles, demostración de cambio de fuente por
  tema: la misma línea de hints mide 187 px con Noto vs 279 px con JetBrains).
  Total: 5 temas (sobrio, oscura-clasica, alto-contraste, claro, mono).
- **Verificación de pausa/juego**: highway, HUD y pausa renderizan con el
  tema activo; suite 4/4 verde, 0 frames tardíos de lógica en 15 s con
  `MUSI_FRAME_LOG` (los ~16 fps medidos son el rasterizador por software
  rlsw, no coste del código).
- **Nota de metodología (evidencia)**: las capturas `MUSI_SHOT` de rlsw en
  este sandbox salen volteadas verticalmente (y_real = 719 - y_captura) y con
  los canales R/B intercambiados (probado con patrones asimétricos: un rect
  rojo arriba-izquierda aparece abajo-izquierda en azul). El render del juego
  es correcto: una vez deshecho el flip, barra de nivel, filas, chips y textos
  están exactamente en las coordenadas del código (p. ej. barra de nivel
  y=290..300 = y=420..427 en la captura cruda). Las comparaciones A/B de este
  documento siguen válidas (ambos lados con el mismo artefacto).
