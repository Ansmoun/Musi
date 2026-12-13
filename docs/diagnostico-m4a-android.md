# Diagnóstico del decodificador M4A en Android (A1)

Fecha: 2026-12-13 · rama `vibe/raylib-rhythm-game-1f8751`
Síntoma original: ninguna canción M4A suena en Android (en PC sí).

## Cadena de decodificación

```
archivo .m4a
  └─ audio_decode (src/audio.c)
       ├─ WAV nativo            → parse directo
       ├─ MP3/FLAC/OGG          → dr_mp3 / dr_flac / vorbis
       └─ M4A/AAC en Android    → MediaCodec (src/audio.c, ruta nativa)
                                   │  AMediaFormat: pcm-encoding=2 (s16) EXPLICITO
                                   │  se saltan los buffers CODEC_CONFIG
                                   │  se rechazan buffers de salida NULL
                                   │  fallback a decodificadores software por nombre
                                   ▼
                             PCM s16 nativo (tasa del archivo)
                                   ▼
       convert_s16 → s16 estéreo intercalado a 44100 Hz (toda entrada)
                                   ▼
       pcm_buffer (src/pcm_buffer.c) → motor de audio (callback de raylib)
```

## Causas encontradas y arreglos (commit 3a57b68)

1. **Codificación PCM no negociada**: MediaCodec puede devolver float si no se
   pide explícito. Ahora se fija `AMediaFormat_setInt32(fmt, "pcm-encoding", 2)`
   (s16) antes de configurar.
2. **Buffers CODEC_CONFIG tratados como audio**: el primer buffer de salida es
   el csd; se salta por flag, no por contenido.
3. **Buffer de salida NULL con índice válido**: se comprueba y se libera el
   índice sin copiar.
4. **Sin fallback**: si el decoder hw falla, se prueban los software por nombre
   (`OMX.google.aac.decoder`, `c2.android.aac.decoder`).
5. **Errores mudos**: el fallo ahora imprime diagnóstico completo (buffers in/out,
   formato negociado, motivo).

## Verificación en PC (este sandbox, sin dispositivo)

- `make test` → `./build/test_audio`: A/B del mismo M4A contra la referencia
  directa de ffmpeg a 44100 Hz (rms 0.6) y a 48000 Hz nativo (rms 0.4),
  comparados tras la normalización de audio_decode a 44100 Hz estéreo.
  La tasa 48k es la habitual de mezcla en Android: la cadena la re-muestrea
  a 44100 por diseño.
- Robustez de portadas embebidas (mismo archivo M4A): gcc `-fanalyzer` encontró
  un over-read de heap en `cover.c mp4_find()` con un átomo `meta` que termina
  justo al final del buffer (underflow de `size_t` en la longitud de la
  recursión). Corregido con test de regresión; evidencia ASAN: sin el fix el
  binario de test aborta (`heap-buffer-overflow`), con el fix 0 errores.
- `make android-check`: audio.c/pcm_buffer.c/platform_input.c compilan con
  `-DPLATFORM_ANDROID` contra stubs del NDK (0 warnings).

## Checklist de verificación en dispositivo (pendiente, requiere hardware)

1. Instalar el build con estos cambios y abrir una canción M4A.
2. `adb logcat | grep musi`: buscar la línea de diagnóstico de MediaCodec
   (`mediacodec: N frames nativos -> M frames 44100`).
3. Si falla, el log incluye `n_in/n_out/n_fmt/why`: adjuntarlo al issue.
4. Criterio de la unidad: la misma canción suena igual en PC y Android
   (A/B de captura: grabar la salida del dispositivo y comparar espectro
   con la reproducción en PC).
