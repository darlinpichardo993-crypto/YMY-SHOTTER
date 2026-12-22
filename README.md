# YMY Vocal FX (ToneDraw engine)

**YMY Vocal FX** is a region-based vocal effects processor. Capture a vocal pass from the DAW, draw an effect region over the word or phrase, and the engine processes that region while leaving unrelated timeline audio dry. Time-based effects may continue with their documented tails.

## Effects

The engine contains eleven region effects:

| Effect | Function |
|---|---|
| THROW | Tempo-synced/free delay, feedback, ping-pong and feedback filtering |
| REVERSE | Captured-audio reverse swell before the target region |
| STUTTER | Tempo-synced 1/4, 1/8, 1/16, 1/32 and accelerating BUILD, with gate/pattern controls |
| TAPE | Tape stop, tape start and halftime |
| DEMON | STFT pitch/formant transformation, saturation and sub enhancement |
| DOUBLER | Stereo micro-delay, detune, width and modulation |
| PHONE | Band-limited telephone tone with resonance and saturation |
| REVERB | Stereo multi-comb room reverb with damping, width, pre-delay and decay |
| REV RISER | Region-controlled rising reverb send with a continuing reverb tail |
| RISER | Synthesized noise, tonal or hybrid frequency-sweep transition |
| GLITCH | Tempo-synced probability gating, rhythmic patterns, bit-depth and sample-rate reduction |

All effects are independent region voices, with up to four overlapping instances per effect type. Region data and parameters are serialized in the DAW project.

## Build status and supported formats

- Windows x64: VST3 and Standalone targets.
- Build system: CMake 3.22+, Visual Studio 2022, C++17.
- JUCE 8.0.4 is fetched by CMake.
- AU/macOS is **not currently built or tested**.
- FL Studio 21/25 has not yet been manually validated on a production machine. A green GitHub Actions run confirms the Windows build and automated test job, not host certification or commercial release readiness.

## Build on Windows

Install Visual Studio 2022 with the Desktop development with C++ workload, CMake 3.22+, and Git.

```powershell
cmake -S . -B build -A x64 -DTONEDRAW_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The VST3 bundle is generated at:

`build/ToneDraw_artefacts/Release/VST3/ToneDraw.vst3`

The Windows installer script is `Installer/ToneDraw.iss`. The GitHub Actions workflow compiles the VST3, runs tests, creates the installer and uploads the artifacts.

## Use

1. Insert the plugin on a vocal channel with a valid DAW transport.
2. Play/record the vocal pass so the plugin captures the host-timeline audio and builds the waveform.
3. Choose one of the seven main effect cards, or click the effect name in the right-hand panel and choose **FX +** to select REVERB, REV RISER, RISER or GLITCH.
4. Select the pencil and draw over the word/phrase. Move or resize the region as needed.
5. Use PRESETS for quick starting points, EDIT for parameter/fade controls and MORE for region actions.
6. Stop the host and use the plugin preview to audition the captured pass.

**Reverse** requires captured source audio and is rendered as a pre-word swell. It is therefore auditioned after the source pass has been captured.

## Audio-engine notes

- Processing uses a fixed reported latency (1024 samples at 44.1/48 kHz, 2048 at 88.2/96 kHz) for time alignment and the Demon spectral processor.
- Region boundaries are evaluated at sample positions on the host timeline.
- Throw and reverb effects retain their tails after the drawn region ends.
- Capture capacity is 180 seconds; source history is 40 seconds.
- Region storage is limited to 64 regions and four simultaneous voices per effect type.
- The captured audio buffer is currently not serialized into the DAW project; region definitions and effect settings are serialized.
- Regions are stored in seconds, so they do not automatically follow tempo changes.
- The audio engine is stereo internally. Mono input is duplicated into the DSP scratch channels and folded back to mono safely.
- Capture clearing is requested atomically and executed by the audio callback.

## Automated verification

GitHub Actions runs the Windows x64 configure/build, engine regression tests, VST3 bundle verification, Inno Setup packaging and artifact upload. Passing CI is necessary but does not replace listening tests, plugin-host validation, CPU profiling, or signed-installer/release QA.

## Repository structure

- `Source/Engine`: capture, history, timeline mapping, region exchange, region management and DSP voices.
- `Source/UI`: waveform/timeline editor, effect panel and YMY colour system.
- `Tools`: automated engine tests and snapshot helper.
- `Installer`: Inno Setup installer definition.
- `.github/workflows`: Windows build and packaging pipeline.
