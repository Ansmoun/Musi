# Gamefeel de Musi — análisis de juegos comerciales y plan (rev.1)

Fecha: 2026-12-13 (BRAVO). Fuente de la tarea: orden del admin 2026-12-13
(B4). Alcance: agregados GENERALES de gamefeel; nada de esto copia UI ajena.
Lo que toque hit detection/timing va por ALFA (protocolo), no en paralelo.

## Qué hace cada juego referente (y qué nos aplica)

### osu!mania
- **Juicio inmediato y legible**: texto/color en el punto de golpe, se va
  rápido; no interrumpe la lectura. → Musi ya lo tiene (JUDG_NAME/Color);
  falta la DIMENSIÓN DE PRECISIÓN (early/late).
- **Barra de error con histórico** de los últimos golpes (nuestra
  `draw_error_bar` ya es esto: mantener, es correcto).
- **Hit lighting**: la columna entera se ilumina de abajo hacia arriba al
  golpear, no solo el receptor. → Aplicable como gradiente vertical del
  carril durante `lane_flash`.

### Beat Saber
- **Profundidad como identidad**: el carril con punto de fuga hace que la
  nota "venga hacia ti". → Hecho en B1 (perspectiva manual).
- **El mundo reacciona al ritmo** (luces de ambiente por beat). → Musi ya
  pulsa fondo/portada con `pulse`; ampliable a intensidad por densidad.
- **Feedback de acierto direccional**: partículas hacia donde cortas. →
  Nuestras partículas ya salen del receptor; probar velocidad sesgada al
  carril (baja prioridad).

### Guitar Hero
- **Progresión de intensidad**: el fondo/subida de escena crece con la
  densidad de la sección; los picos del chart se SIENTEN antes de llegar. →
  Aplicable: intensidad del glow de fondo proporcional a la densidad de
  notas en los ~2 s siguientes (render-only, sin tocar el chart).
- **Multiplicador visible y grande** (x2/x3/x4): el jugador siente el
  progreso del combo. → Aplicable: hito de combo (100/200/...) con flash de
  borde y número mayor durante 0.5 s.

### Project Diva
- **Anticipación de nota**: el target marca el momento con un anillo que se
  contrae; el jugador prepara el dedo. → Aplicable: anillo que se contrae
  hacia el receptor en el carril de la nota más próxima (render-only).
- **Pantallas de resultado celebratorias** con rank animado. → Ya tenemos
  rank con count-up y badges FC/AP.

### Muse Dash
- **Feedback alegre y constante**: cada golpe da algo (texto, muñeca,
  fondo). Musi ya da partículas + anillo + flash + juicio.
- **Lectura de patrones**: paleta de carriles de alto contraste. → Nuestros
  5 colores de carril ya se distinguen; el tema alto-contraste cubre
  accesibilidad.

## Lista priorizada para Musi (agregados generales)

| # | Agregado | Origen | Coste | Nota |
|---|---|---|---|---|
| P1 | **Early/LATE en el juicio** (|Δ|>umbral en GREAT/GOOD) | osu!mania | mínimo | dato ya disponible en `err_hist` — CERO cambios de lógica |
| P2 | **Anillo de anticipación** por nota próxima | Project Diva | bajo | render-only |
| P3 | **Hit lighting** (columna iluminada al golpear) | osu!mania | bajo | usa `lane_flash` existente |
| P4 | **Intensidad por densidad** (glow de fondo según notas en 2 s) | Guitar Hero | medio | render-only |
| P5 | **Hito de combo** (100/200/…) con flash de borde | Guitar Hero | bajo | ya hay pop en %50 |
| P6 | Partículas direccionales por carril | Beat Saber | medio | pulido posterior |

## Criterios de aceptación (medibles)

- P1: el juicio muestra EARLY/LATE correcto en ±% de casos verificado con el
  propio `err_hist` (el texto y la barra coinciden).
- P2/P3/P4/P5: 60 fps medidos con la sonda MUSI_DEBUG en hardware real; en
  el sandbox se mide coste relativo (renderer software).
- Ningún agregado tapa el área de la nota en su trayecto horizonte→receptor.
- Cero cambios en `try_hit`/ventanas/`song_time` (territorio ALFA).

## Implementación en esta sesión

P1–P6 implementadas (fe42192, b652d40, c5448f8): EARLY/LATE en juicios,
anillo de anticipación, hit lighting, intensidad por densidad, hito de
combo con flash de borde y partículas direccionales. Añadido el mismo día:
score del HUD con count-up suave y colores de juicio desde el tema.

## Candidatas siguientes (P7+, propuestas — no implementar sin orden)

| Id | Agregado | Referente | Coste | Nota |
|---|---|---|---|---|
| P7 | Feedback sonoro por juicio (tick agudo en PERFECT, grave en MISS) | Muse Dash | medio | audio: coordinar con ALFA (SFX del juego, no de menú) |
| P8 | Ventanas de timing visibles en Opciones (mostrar ±ms del juicio) | osu!mania | bajo | UI: fila nueva en Opciones + datos ya en err_hist |
| P9 | Progresión de intensidad por sección (intro/estribillo desde el análisis) | Project Diva | alto | necesita datos de sección en el chart (ALFA) |
| P10 | Muerte de combo (screen shake sutil + apagado del glow) | Guitar Hero | bajo | render-only, usa combo/miss existentes |

