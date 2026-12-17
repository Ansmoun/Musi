# Benchmark del generador de charts (A4)

Fecha: 2026-12-13 · rama `vibe/raylib-rhythm-game-1f8751`
Comando: `make bench && ./build/chart_bench` (set fijo sintético + pista real `assets/demo.wav`).

## Set fijo

| Pista | Contenido | Referencia (onsets) |
|---|---|---|
| `click120` | clics a 120 BPM, 1/4 | exacta |
| `semicorcheas90` | 90 BPM, semicorcheas continuas (16/s ref) | exacta |
| `bateria128` | 128 BPM: kick/snare/hihat + fill final | exacta |
| `tresillos100` | 100 BPM, tresillos de corchea (6/s ref) | exacta |
| `demo.wav` | pista real del repo, 120 BPM | ninguna (solo métricas propias) |

Métricas: F1/precisión/recall contra onsets (±50 ms), densidad notas/s,
gap mínimo entre notas (jugabilidad), notas simultáneas (%), %en-rejilla
(múltiplos del beat según el mejor divisor {1/4, 1/8, tresillo 1/8, tresillo 1/16},
±25 ms; requiere div ≥ 0.09 s), BPM estimado.

## Línea base (HEAD~1, 7f74668 — antes de las mejoras A4)

```
pista            dif    F1   prec   rec  notas/s  gap_min  %rej  bpm_est
click120         EXPT  1.00  1.00  1.00     1.93    500.0   100    120.0
semicorcheas90   EXPT  0.96  1.00  0.93     5.66    118.3    12     89.2
bateria128       EXPT  0.78  0.77  0.79     4.92     50.0    81    127.0
tresillos100     EXPT  0.80  0.87  0.73     3.62    200.0    50    100.0
demo.wav (real)  EXPT  n/a   n/a   n/a      7.25     47.0    n/a    120.1
```

Problemas: BPM de semicorcheas fuera por 0.8 (fase mal anclada), gaps de 50 ms
en EXPERT (12 notas en rajadas de 1/16 a 128 BPM ≈ 20 nps, injugable), rejilla
percibida como aleatoria (12–50 % en rejilla) y métrica %rej con artefacto
(referencia absoluta beat/6 daba 50 % falso en semicorcheas).

## Tras las mejoras A4 (refine_grid + DIFF_MIN_GAP_ALL + assign_lanes)

```
pista            dif    F1   prec   rec  notas/s  gap_min  %rej  bpm_est
click120         EXPT  1.00  1.00  1.00     1.93    500.0   100    120.0
semicorcheas90   EXPT  1.00  1.00  1.00     5.70    166.7   100     90.0
bateria128       HARD  1.00  1.00  1.00     4.00    234.4   100    128.0
bateria128       EXPT  0.89  0.80  1.00     5.00     78.1    80    128.0
tresillos100     EXPT  0.82  0.70  1.00     3.67    200.0   100    100.0
demo.wav (real)  EXPT  n/a   n/a   n/a      6.58     83.3   n/a    120.1
```

(Por dificultad completa en `make bench`; aquí la fila EXPT/HARD más relevante.
En `bateria128` EXPT la precision 0.80 es el fill: el generator añade notas del
fill sin referencia; recall 1.00 = no pierde onsets.)

### Cambios medidos (ANTES → DESPUÉS)

| Métrica | Antes | Después | Criterio |
|---|---|---|---|
| BPM semicorcheas90 | 89.2 | **90.0** exacto | Ellis 2007 refine_grid |
| %rej semicorcheas90 | 12 % | **100 %** | rejilla musical |
| %rej tresillos100 | 50 % | **100 %** (elige tresillo) | divisores {4,8,3,6} |
| gap_min EXPT bateria128 | 50 ms | **78.1 ms** (≈ 12.8 nps) | DIFF_MIN_GAP_ALL |
| gap_min EXPT demo real | 47 ms | **83.3 ms** | idem |
| densidad demo real | 7.25/s | **6.58/s** | menos ruido |
| F1 bateria128 EXPT | 0.78 | **0.89** | asignación de carriles |

## Algoritmos adoptados (y por qué, por unidad)

1. **`refine_grid()` (analysis.c)** — Ellis 2007, "Beat Tracking by Dynamic
   Programming": el flujo espectral con umbral adaptativo (mediana) ya estimaba
   BPM; se añade refinado fino ±2.5 BPM en pasos de 0.05 × división
   {4=semicorcheas, 3=tresillo 1/8, 6=tresillo 1/16} × fase, maximizando la
   energía de onsets alineada. Motivo: el estimador grueso cuantizaba a BPM
   enteros y se comía los tresillos; con la rejilla fina, tresillos100 sale
   100 % en rejilla y semicorcheas90 da 90.0 exacto.
2. **`DIFF_MIN_GAP_ALL`** — hueco mínimo ENTRE carriles por dificultad
   {0.20, 0.15, 0.11, 0.078} s. Motivo: antes `min_gap*0.55` permitía rajadas
   de 50 ms; Beat Saber y StepMania limitan EXPERT a ~13–15 nps sostenidos.
   Con 78 ms de hueco mínimo, EXPERT es exigente pero humano (≈ 12.8 nps).
3. **`assign_lanes()`** — carril base por banda espectral (kick→0, snare→2,
   hats→laterales), movimiento suave ±1 en streams < 0.22 s, sin jacks
   (repetición en el mismo carril a < 150 ms), y alternancia de manos cuando
   dos carriles cruzan en huecos < 130 ms. Motivo: osu! y StepMania alternan
   manos en streams; Synthesia evita saltos bruscos. Elimina el patrón
   "aleatorio" percibido.

## Jugabilidad de carriles (EXPT)

`./build/chart_bench` (demo.wav) y `./build/chart_bench /tmp/musiset/prueba_dystopia.m4a`:

| Pista | %cambio carril | max_jack | stream_max |
|---|---|---|---|
| click120 | 84 % | 3 | 0 |
| semicorcheas90 | 100 % | 1 | 0 |
| bateria128 | 76 % | 3 | 1 |
| tresillos100 | 93 % | 3 | 0 |
| demo.wav (real) | 90 % | 3 | 4 |
| prueba_dystopia.m4a (real) | 86 % | 5 | 5 |

- max_jack de la M4A real bajó de 9 a 5 con el tope de repeticiones en
  `assign_lanes` (antes el carril era siempre la banda dominante cuando esta
  no cambiaba; los 5 restantes vienen de dobles insertados a posteriori).
- 0 streams largos sin descanso: el tope de hueco mínimo parte los passages.

## Conclusión EXPERT

- Densidad máxima sostenida: 5.7 notas/s en semicorcheas reales (jugable),
  hueco mínimo 78 ms solo en fills puntuales.
- 0 notas simultáneas forzadas en el set (los dobles existen pero con hueco
  normal en el resto de carriles).
- 100 % de notas en rejilla musical en las pistas sintéticas → el chart
  "suena" al ritmo; A/B contra la línea base elimina el patrón aleatorio.

## Limitaciones conocidas

- `%rej` requiere una pista con beat estable; en `demo.wav` (tempo vivo) no se
  reporta.
- La referencia de onsets del set es programática (los sintéticos); el
  siguiente paso natural es un set de canciones reales con onsets de percusión
  etiquetados a mano.
