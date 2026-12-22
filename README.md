# ToneDraw (YMY Records)

Efectos vocales que se aplican solo a la zona que dibujas: Throw, Reverse, Stutter, Tape, Demon, Doubler y Phone.

## Obtener el VST3 para Windows

**Con GitHub (sin instalar nada):** sube el contenido de esta carpeta a un repositorio (incluida la carpeta oculta `.github`),
abre la pestaña *Actions*, espera a que termine *Build Windows VST3* y descarga el artefacto.

**En tu PC:** Visual Studio 2022 (C++), CMake 3.22+ y Git.

    cmake -S . -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

Copia `build/ToneDraw_artefacts/Release/VST3/ToneDraw.vst3` a `C:\Program Files\Common Files\VST3`
y en FL Studio usa *Manage plugins > Find installed plugins*. Inserta ToneDraw en el canal de la voz.

## Uso

1. Dale play: la voz se captura en su posición de la línea de tiempo y aparece la onda.
2. Elige un efecto en las tarjetas de abajo y arrastra con el lápiz sobre la palabra.
3. Vuelve a reproducir (o pulsa PLAY del plugin con el host detenido).

- **Reverse** suena *antes* de la palabra y la necesita capturada: se oye desde la segunda pasada.
- Tarjetas: el punto activa o apaga el efecto, el MIX es global y automatizable.
- PRESETS: valores rápidos y perilla. EDIT: todos los parámetros y fades. MORE: duplicar, borrar, limpiar.
- ← L / R → mueven la región seleccionada una corchea. BUILD acelera el stutter de 1/4 a 1/32.
- Teclas: Supr, Ctrl+Z, Ctrl+Y, Ctrl+D (FL puede quedarse con algunas). Rueda: desplazar; Ctrl+rueda: zoom.

## Arquitectura (`Source/`)

| Archivo | Contenido |
|---|---|
| `Engine/AudioEngine` | Señal en vivo, captura, posición y vista previa |
| `Engine/AudioBuffers` | CaptureBuffer, History, WaveformData, PlaybackPosition |
| `Engine/EffectRegion`, `RegionManager` | Regiones, deshacer/rehacer, intercambio sin bloqueos |
| `Engine/EffectManager`, `EffectDSP` | Voces preasignadas y los siete algoritmos |
| `Engine/StateManager` | Guardado en el proyecto del DAW |
| `UI/` | Interfaz (lienzo 1655x950 escalable) |

El audio se procesa en float (los buffers double se convierten). Latencia: 1024 muestras (2048 a 88.2/96 kHz),
informada al host; la usa Demon para separar tono y formantes.

## Límites conocidos

- Las regiones se guardan en segundos: si cambias el tempo del proyecto, no se mueven con los compases.
- El audio capturado no se guarda en el proyecto (las regiones y ajustes sí): tras reabrir, dale play una vez.
- Captura de hasta 3 minutos desde el inicio de la línea de tiempo. Las regiones requieren posición del host.
- Hasta 64 regiones y 4 simultáneas del mismo efecto.
- Demon es un vocoder de fase: en ajustes extremos puede sonar algo difuso.
- Saturación con antialiasing ADAA (sin sobremuestreo).
- **FL Studio 21/25 y la compilación de Windows no se han probado todavía.**
