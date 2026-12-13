# CREDITS — Musi

Registro de trazabilidad de assets (autor + licencia + origen por asset).
Tras la derogación del filtro CC0/CC-BY (admin 2026-12-13) este archivo es
registro interno; el detalle de la regla vive en
`Central-/licencias-assets.md`.

## assets/ (SFX)

| Asset | Autor | Licencia | Origen (URL) | Verificado |
|---|---|---|---|---|
| sfx_confirm.ogg / sfx_click.ogg / sfx_back.ogg / sfx_perfect.ogg / sfx_great.ogg / sfx_good.ogg / sfx_miss.ogg | Kenney ("Interface Sounds") | CC0 1.0 | https://opengameart.org/content/interface-sounds | 2026-12-13 |

Notas: sin modificaciones; detalle en `assets/LICENSE.txt`.

## assets/ (fuentes)

| Asset | Autor | Licencia | Origen (URL) | Verificado |
|---|---|---|---|---|
| orbitron.ttf | Matt McInerney (The League of Moveable Type) | OFL 1.1 (assets/OFL.txt) | https://www.theleagueofmoveabletype.com/orbitron | 2026-12-13 |
| fonts/JetBrainsMono-Regular.ttf | JetBrains s.r.o. | Apache-2.0 (fonts/LICENSE-JetBrainsMono.txt) | https://github.com/JetBrains/JetBrainsMono | 2026-12-13 |
| fonts/NotoSans-Regular.ttf | Monotype Imaging / Google Noto authors | OFL 1.1 (fonts/LICENSE-NotoSans.txt) | https://github.com/notofonts/notofonts.github.io (paquete Debian fonts-noto-core) | 2026-12-13 |

Notas: NotoSans extraído del paquete Debian `fonts-noto-core` (trixie),
sin modificaciones; se copia su `copyright` íntegro como licencia.
Inter (OFL/Apache) se descartó porque el paquete Debian solo trae OTF/CFF,
formato que stb_truetype (raylib) no rasteriza.

## assets/themes/

| Asset | Autor | Licencia | Origen | Verificado |
|---|---|---|---|---|
| sobrio.theme / oscura-clasica.theme / alto-contraste.theme | BRAVO (Musi) | mismo del proyecto | propios (2026-12-13) | 2026-12-13 |

## music/

| Asset | Autor | Licencia | Origen (URL) | Verificado |
|---|---|---|---|---|
| demo.wav | desconocido, pista demo sin copyright ya incluida en el repo | sin copyright declarado | interna (referenciada por README §música del menú) | 2026-12-13 |
| prueba_dystopia.m4a | desconocido (canción de prueba del port M4A) | uso interno de prueba, NO pista de distribución | interna (mover desde la raíz, orden admin 2026-12-13) | 2026-12-13 |

Notas: `demo.wav` es la pista genérica del menú (sin autor conocido en el
repo). `prueba_dystopia.m4a` es material de prueba del decodificador M4A;
marcar para revisión si el juego se distribuye.
