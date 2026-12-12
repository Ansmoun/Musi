# PENDIENTES — Musi — lista ALFA

> Actualizada: 2026-12-12 (rev. 2, prioridades del admin) · Origen: cuartel
> (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `README.md`, `src/`, historial de la rama
> `vibe/raylib-rhythm-game-1f8751`, orden del administrador de 2026-12-12

**Cómo usar esta lista**: mapa de pendientes del juego dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/Musi/NORMAS.md>
3. Comunicación ALFA↔BRAVO: `Central-/PROTOCOLO.md` §9 (issues `para-ALFA:` /
   `para-BRAVO:`, canal del día, sincronización solo en fronteras de unidad)

## Pendientes ALFA (prioridad del admin)

### 1. Codificación M4A rota en Android (PRIORIDAD MÁXIMA)

- [ ] **Ninguna canción M4A funciona en el port Android** (en PC sí funciona).
      Diagnosticar la cadena completa: MediaCodec/decodificador nativo →
      buffers → motor de audio → playback. A/B con un M4A mínimo de prueba,
      verificar pcm-encoding (commit `42d0d56` tocó esto), sample-rate y
      formato de salida. Criterio: la misma canción suena igual en PC y Android.

### 2. Generación de charts (tabs)

- [ ] Los tabs parecen ALEATORIOS en ocasiones: revisar la asignación de notas
      a carriles (flujo espectral → carril) y la cuantización; determinar por
      qué el resultado no refleja el ritmo percibido
- [ ] Los tabs a menudo SOBREPASAN las capacidades de un humano: revisar
      densidad por dificultad (mínimo intervalo entre golpes) y límite físico
      (notas simultáneas, saltos imposibles entre carriles); criterio: EXPERT
      exigente pero jugable por un humano real

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
