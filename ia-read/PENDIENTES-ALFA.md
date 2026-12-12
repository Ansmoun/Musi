# PENDIENTES — Musi — lista ALFA

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `README.md`, historial de la rama `vibe/raylib-rhythm-game-1f8751`,
> `tests/`

**Cómo usar esta lista**: mapa de pendientes del juego dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/Musi/NORMAS.md>
3. `README.md` (arquitectura, diagnóstico rápido con variables de entorno)

## Estado

Trabajo Android activo en la rama `vibe/raylib-rhythm-game-1f8751`
(decodificador M4A nativo con MediaCodec, controles táctiles, teclado
forzado, pantalla completa). `main` se quedó atrás de esta rama.

## Pendientes ALFA

### Integración de ramas (prioridad)

- [ ] Fusionar `vibe/raylib-rhythm-game-1f8751` → `main` cuando el COORD dé
      la señal (la rama contiene el trabajo Android vigente)
- [ ] Ejecutar la suite de `tests/` en verde tras la fusión (Linux y, si
      aplica, build Android)

### Estabilidad Android

- [ ] Verificar el decodificador M4A nativo (MediaCodec) contra la matriz de
      dispositivos/permisos y el error sin overflow ya añadido
- [ ] Revisar pausa táctil y teclado virtual tras la fusión (regresiones)

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
