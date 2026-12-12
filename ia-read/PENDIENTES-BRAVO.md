# PENDIENTES — Musi — lista BRAVO

> Actualizada: 2026-12-12 (rev. 2, prioridades del admin) · Origen: cuartel
> (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `README.md`, `assets/`, orden del administrador de 2026-12-12

**Cómo usar esta lista**: mapa de pendientes del juego dividido por rol.
Asignación TENTATIVA — la fija el COORD en cada `ORDEN-BRAVO-<fecha>.md`.
Antes de empezar:
1. Órdenes universales: <https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md>
2. Normas de este repo: <https://github.com/Ansmoun/Central-/blob/main/ordenes/Musi/NORMAS.md>
3. Comunicación ALFA↔BRAVO: `Central-/PROTOCOLO.md` §9 (issues `para-ALFA:` /
   `para-BRAVO:`, canal del día, sincronización solo en fronteras de unidad)

## Pendientes BRAVO

### Interfaz y estética (del admin)

- [ ] Los tabs coloridos y redondeados NO gustan al admin: rediseño visual de
      las notas/carriles con referencias de buenos juegos de ritmo (estética
      sobria, legibilidad primero); acordar dirección con el COORD antes de
      iterar en firme
- [ ] Problemas generales de interfaz: repasar navegación y pantallas contra
      el estándar de los juegos de ritmo de referencia

### Misceláneos (del admin)

- [ ] **Actualizar el código sin recompilar el APK cada vez**: investigar y
      proponer un camino realista (p. ej. lógica en scripting/JS embebido,
      assets data-driven ya cargados en caliente, o dev-build con dlopen);
      entregar documento de opciones + recomendación en `ia-read/` antes de
      implementar

### Assets y licencias

- [ ] Revisar `assets/` y `music/` contra la regla de licencias del cuartel
      (`Central-/licencias-assets.md`: solo CC0/CC-BY redistribuible) y
      completar `CREDITS.md` (autor + licencia + origen por asset)
- [ ] `prueba_dystopia.m4a` en la raíz: mover a `music/` o eliminar
- [ ] `musi-android-debug.apk` en la raíz: fuera de git o en releases
      (regla REPO_PESO del cuartel)

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
