# OBS Studio to vMix Roadmap

This document maps vMix 28/29 live production capabilities against this OBS Studio checkout and defines a sequential series of small PRs.

Standard OBS scene collections and Studio Mode remain the default. vMix features build on existing `libobs` and `frontend` components instead of replacing them.

## Channel and audio bus map

### Output channels (`MAX_CHANNELS = 64` in `libobs/obs-defs.h`)

`obs_view_render()` in `libobs/obs-view.c` renders channels `0` through `MAX_CHANNELS - 1` in ascending order.

| Channels | Owner | Notes |
| --- | --- | --- |
| `0` | Main program transition | Existing behavior in `frontend/widgets/OBSBasic_Transitions.cpp` |
| `1..2` | Desktop audio devices 1 to 2 | Saved in `OBSBasic_SceneCollections.cpp` |
| `3..6` | Mic/Aux audio devices 1 to 4 | `kGlobalSourceTotal = 6` in `frontend/widgets/AudioMixer.cpp` |
| `7..14` | vMix global overlays 1 to 8 | Unused elsewhere in repo; composites above program in ascending order |
| `15..63` | Reserved | Available for future stinger/preview layers |

`OBSBasic_SceneCollections.cpp` clears channels `0..MAX_CHANNELS - 1` when unloading a scene collection, so overlay slots reset cleanly across collection switches.

### Audio mixes (`MAX_AUDIO_MIXES = 6` in `libobs/media-io/audio-io.h`)

vMix provides 8 buses (M plus A through G). Expanding `MAX_AUDIO_MIXES` from `6` to `8` requires auditing consumers in `libobs/`, `frontend/components/OBSAdvAudioCtrl.cpp` (which has `static_assert(MAX_AUDIO_MIXES == 6)`), `frontend/utility/SimpleOutput.cpp`, `frontend/utility/AdvancedOutput.cpp`, and `frontend/settings/OBSBasicSettings_Stream.cpp`.

## Gap analysis against vMix 28/29

| Area | Current state in this checkout | Target |
| --- | --- | --- |
| Overlays and stingers | Single stinger transition in `plugins/obs-transitions/transition-stinger.c`; channels `7..14` unused | 8 global overlay slots with independent transitions and an 8-slot stinger bank |
| Audio buses | 6 unnamed mixes (`MAX_AUDIO_MIXES = 6`) | 8 named buses (M, A to G) with per-input toggles and mix-minus routing |
| Input switching UI | Scene/source tree and Studio Mode | Optional vMix-style input deck dock with tally, Cut, overlay 1 to 8, and GO buttons |
| Multiview | Fixed `MultiviewLayout` enums up to 25 scenes (`frontend/components/Multiview.hpp`) | Dynamic input grid with live tally and active overlay badges |
| Triggers | None built in | Per-input `OnTransitionIn`, `OnTransitionOut`, `OnOverlayIn`, `OnOverlayOut`, and `OnCompletion` hooks with delay and action dispatch |
| Control API | `plugins/obs-websocket` submodule not initialized | Built-in local HTTP control endpoint with vMix-style functions and state snapshots |
| MultiCorder (ISO) | Single `outputHandler` in `OBSBasic_OutputHandler.cpp` | Per-input ISO recorders with selectable audio bus and shared start/stop |
| Mix inputs | `obs_canvas_t` exists (`libobs/obs-canvas.c`, `OBSBasic_Canvases.cpp`) | UI and controller for secondary Preview/Program mixes |
| Titles and data sources | `text-freetype2` / `obs-text`; `plugins/obs-browser` submodule not initialized | Live CSV, JSON, XML, and RSS polling bound to title fields |
| Instant replay | Single replay buffer (`OBSBasic_ReplayBuffer.cpp`) | Multi-input ring recording, clip marking, angle switching, and speed control |
| PTZ control | None in `plugins/` | Native VISCA-over-IP controller with per-input presets |
| Remote call-in | `plugins/obs-webrtc/whip-output.cpp` is publish-only | WHEP/WebRTC inbound receiver with return video and mix-minus audio |

## PR sequence

Each PR changes one behavior and stays cross-platform unless stated otherwise.

1. **Roadmap and channel map (`docs/vmix-roadmap.md`).** This document.
2. **Global overlay engine.** Pure C++ core managing 8 numbered overlay slots mapped to output channels `7..14`, with transition config validation, toggle semantics, and overlay event callbacks, plus unit tests.
3. **Overlay canvas adapter and UI bar.** Wire `OverlayEngine` to `obs_canvas_set_channel`, add an 8-slot stinger transition bank, and expose overlay 1 to 8 buttons.
4. **Audio bus expansion (M plus A to G).** Raise `MAX_AUDIO_MIXES` from `6` to `8`, update all `MAX_AUDIO_MIXES` consumers, and add bus labels and mix-minus toggles.
5. **Input deck dock.** Optional grid of input cards backed by existing sources and scenes with tally borders, Preview/Program click handling, overlay buttons, mute/bus toggles, and a configurable GO action.
6. **Input-aware multiview.** Dynamic input layout with tally and overlay badges.
7. **Trigger engine.** Per-input delayed event-to-action runner subscribed to overlay and transition signals.
8. **Local HTTP automation API.** Lightweight control server for Cut, Fade, Overlay, Volume, Bus, and state snapshots.
9. **MultiCorder (ISO recording).** Per-input recording outputs with selectable audio bus.
10. **Mix inputs.** Secondary Preview/Program switchers built on `obs_canvas_t`.
11. **Data sources and live titles.** File/URL watcher binding CSV, JSON, XML, and RSS fields to text sources.
12. **Instant replay subsystem.** Multi-input ring recording, clip tagging, angle switching, and slow-motion playback.
13. **PTZ controller.** Native VISCA-over-IP backend and preset dock.
14. **WebRTC call-in.** Inbound WHEP receiver with return video and mix-minus routing.

## Local environment constraints

- `plugins/obs-browser` and `plugins/obs-websocket` are uninitialized submodules.
- `frontend/CMakeLists.txt` requires FFmpeg 8.0 development headers; the local host currently has `libavcodec-dev` 7.1.3 installed and no `x264.pc`.
- Pure core modules under `frontend/vmix/` have no Qt or FFmpeg dependencies so they compile and run unit tests directly on Linux, Windows, and macOS.
