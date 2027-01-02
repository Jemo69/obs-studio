# `MAX_AUDIO_MIXES` 6 to 8 Migration Checklist

vMix routes audio across 8 buses (`M` plus `A` through `G`). `obs::vmix::AudioBusMatrix` (`frontend/vmix/AudioBusMatrix.hpp`) already encodes all 8 buses as an 8-bit mask matching `obs_source_set_audio_mixers`.

Raising `MAX_AUDIO_MIXES` from `6` to `8` requires FFmpeg 8.0 development headers to compile and verify `frontend/CMakeLists.txt` end to end. This document lists every site identified in this checkout that assumes `6`.

## `libobs/` and `plugins/` (already parameterized)

These files already loop over `MAX_AUDIO_MIXES` or size arrays with it and need no logic changes beyond ABI verification:

- `libobs/media-io/audio-io.h:28` — change `#define MAX_AUDIO_MIXES 6` to `8` (`TOTAL_AUDIO_SIZE` derives from it).
- `libobs/media-io/audio-io.c` — `mixes[MAX_AUDIO_MIXES]`, `data[MAX_AUDIO_MIXES]`, and loop guards.
- `libobs/obs-source.h:216`, `libobs/obs-source.c`, `libobs/obs-audio.c`, `libobs/obs-output.c`, `libobs/obs-scene.c`, `libobs/obs-source-transition.c`, `libobs/obs-internal.h`.
- `plugins/obs-ffmpeg/obs-ffmpeg-output.{h,c}`, `obs-ffmpeg-mux.{h,c}`, `obs-ffmpeg-mpegts.c`.
- `plugins/obs-transitions/transition-stinger.c:507`.
- `plugins/image-source/obs-slideshow.c:786`, `obs-slideshow-mk2.c:899`.
- `plugins/asio-output-ui/ASIOSettingsDialog.cpp:35,110`.

## `frontend/` (hardcoded 6-track sites)

### 1. `frontend/components/OBSAdvAudioCtrl.hpp` and `OBSAdvAudioCtrl.cpp`

- Add `mixer7` and `mixer8` `QPointer<QCheckBox>` members next to `mixer6` (`OBSAdvAudioCtrl.hpp:49`).
- Update `static_assert(MAX_AUDIO_MIXES == 6, ...)` (`OBSAdvAudioCtrl.cpp:90`) to `8` and extend `mixerBoxes` (`OBSAdvAudioCtrl.cpp:91`).
- Add `setCheckboxState(mixer7, mixers & (1 << 6))` and `mixer8` (`mixers & (1 << 7)`) next to `OBSAdvAudioCtrl.cpp:392`.

### 2. `frontend/widgets/OBSBasic.cpp`

- Add default config values for `AdvOut` keys `Track7Bitrate` and `Track8Bitrate` (default `160`) next to `OBSBasic.cpp:680`.

### 3. `frontend/settings/OBSBasicSettings.cpp` and its `.ui` form

Add track 7 and track 8 controls matching every track 6 site:

- `simpleOutRecTrack6` (`line 442`, `1775`)
- `advOutTrack6` (`line 456`, `860`, `1912`, `3544`)
- `advOutMultiTrack6` (`line 462`, `1920`)
- `advOutRecTrack6` (`line 481`, `789`, `867`, `888`, `2022`)
- `flvTrack6` (`line 487`, `2053`)
- `advOutFFTrack6` (`line 507`, `874`, `2165`, `2292`, `3591`)
- `advOutTrack6Bitrate` (`line 520`, `702`, `800`, `2175`, `2187`, `2195`, `2203`, `2212`, `3597`, `4369`, `4380`)
- `advOutTrack6Name` (`line 521`, `2181`, `2219`, `3603`)

## Verification steps after editing

1. Configure and build full `obs-studio` with FFmpeg 8.0 dev headers and Qt 6.
2. Confirm `OBSAdvAudioCtrl` shows 8 track checkboxes and persists bits `0..7` in `obs_source_set_audio_mixers`.
3. Confirm `AudioBusMatrix::GetEffectiveMixerMask()` maps directly onto tracks 1..8 (`M` = bit 0, `A..G` = bits 1..7).
4. Record a multi-track MKV and confirm all 8 audio tracks appear in `ffprobe`.
