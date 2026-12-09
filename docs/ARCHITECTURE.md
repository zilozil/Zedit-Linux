# Zedit Architecture

Zedit is a free, offline-first motion graphics and video editor for Linux. No
watermarks, no telemetry, no accounts, no paid tiers — ever.

## 1. High-level layout

```
+--------------------------------------------------------------+
| QML UI (dark/light, dockable panels, touch + mouse + keys)   |
|   viewer | timeline | properties/effects | project bin       |
+--------------------------------------------------------------+
| Application layer (C++)                                      |
|   AppController, ProjectController, ShortcutMap, Autosave,   |
|   PlaybackController, RenderQueueService                     |
+--------------------------+-----------------------------------+
| Core model (libzeditcore)| Media engine (libzeditmedia)      |
|  Project/Composition/    |  FFmpeg demux/decode, encode,     |
|  Layer/KeyframeTrack,    |  audio mixer (sample-accurate),   |
|  effects registry,       |  disk+RAM caches, proxies,        |
|  expressions, undo,      |  background render queue          |
|  JSON serialization      |                                   |
+--------------------------+-----------------------------------+
| Render engine (libzeditrender)                                |
|  CPU raster compositor (always available, reference-accurate) |
|  GPU path: QQuick scene-graph item + GLSL effect shaders      |
+--------------------------------------------------------------+
```

All UI work happens on the GUI thread and never blocks on media I/O or
rendering: decode, compositing and encoding run on worker threads and publish
finished frames via queued signals.

## 2. Core data model

- `Project` — document root: settings, media bin, compositions, markers,
  app version, `schemaVersion`.
- `Composition` — a timeline container (can be nested as a *pre-comp layer*
  inside another composition). Holds `fps`, resolution, duration, background,
  motion-blur settings, camera and the layer stack (top layer first, like
  Alight Motion).
- `Layer` variants: `video`, `image`, `audio`, `text`, `shape`, `solid`,
  `adjustment`, `camera`, `precomp`. Every layer has transform properties
  (position, scale, rotation, anchor, opacity), time remapping, parenting,
  blend mode, track matte, audio properties, and an ordered effect stack.
- `KeyframeTrack<T>` — typed keyframe animation for *every* animatable
  parameter. Keyframes hold linear / ease / custom cubic-bezier easing plus
  hold ("step") interpolation. Overshoot/bounce/loop are expression helpers.
- `TimelineModel` — Qt item-model wrapper over a composition for QML:
  selection, drag/trim/split/ripple-delete, snapping, markers, frame-accurate
  scrubbing.
- Undo: `QUndoStack` with unlimited history; every model mutation goes through
  commands so undo/redo works for edits, effects and keyframes.

### Time model

Time is stored in **rational seconds** derived from `frame / fps` to avoid
drift; the timeline works in integer frames.

## 3. Effects

Effects are data: an `EffectDef` registry entry (id, category, typed
parameters with ranges) plus a rendering strategy:

- GPU: one fragment shader per effect under `resources/shaders/`, authored per
  `docs/EFFECT_AUTHORING.md`. Parameters are uniforms; the renderer chains
  effects through ping-pong FBOs.
- CPU: identical math implemented in `EffectsRaster` for export, headless
  testing and systems without usable GL. The CPU path is the reference.

Every effect parameter is keyframable. Effects can be reordered, copied,
pasted, saved as user presets and imported/exported as JSON.

Color pipeline: layers are composited as **premultiplied alpha**; 8-bit,
16-bit and float buffers are supported by the raster path; scene-linear to
sRGB/Rec.709 conversion points are declared in the project so an
OpenColorIO-compatible profile can be plugged in (see ROADMAP for full OCIO
integration status).

## 4. Expressions

A small, sandboxed, JS-like expression language (`src/core/Expressions.*`)
evaluates parameter bindings per frame: numbers, strings, arithmetic,
comparison, ternary, member access and a whitelisted builtin set
(`sin cos tan abs min max clamp lerp loop bounce time frame random noise ...`).
There is no dynamic code execution, no file/network access, and evaluation is
time-bounded; the parser is fuzzed (`tests/fuzz`).

## 5. Media engine

- **Decode**: `Decoder` wraps libavformat/libavcodec, decodes video (to RGB or
  RGBA via swscale) and audio (to float32 via swresample) with frame-accurate
  seeking. Each layer clip owns a decoder session on a worker thread.
- **Audio mixer**: 48 kHz float32 mixing bus, sample-accurate clip placement,
  per-clip volume/pan keyframes, fades, mute/solo, detach audio, plus a DSP
  chain (3-band biquad EQ, stereo reverb, feed-forward compressor, gain).
  Resampling via libswresample keeps A/V sync sample-accurate.
- **Encode**: `Encoder` supports MP4 (H.264/H.265), WebM (VP9 + alpha),
  ProRes (422/4444 with alpha), GIF, PNG/JPG sequences and still frames, CFR
  or VBR, hardware encoders (VAAPI/NVENC) when available with automatic CPU
  fallback. No watermark is ever drawn.
- **RenderQueue**: background jobs with progress/pause/cancel, one worker per
  job, prioritized preview pre-renders.
- **Caching**: LRU RAM cache of decoded frames and rendered composited
  frames; optional disk cache; proxy/preview resolution scaling; background
  pre-render of heavy segments around the playhead.

## 6. Rendering

1. Evaluate property graph at time `t` (keyframes → easing → expressions →
   parenting/camera transforms).
2. Produce layer source rasters (decoded frame, text raster, shape raster,
   solid, nested composition rendered recursively with its own camera).
3. Apply effect stack (GPU or CPU), then transform + motion blur (shutter
   angle → sub-frame accumulation) and frame blending.
4. Composite bottom-up with blend modes and track mattes (luma/alpha).
5. Onion skinning and overlays (grid, safe areas, symmetry) are viewer-only
   decorations applied after compositing.

## 7. Project format

Open, documented JSON (`docs/PROJECT_FORMAT.md`), `schemaVersion` field,
relative media paths, forward-compatible loading (unknown keys are preserved
and round-tripped). The parser is fuzzed; loading is strictly bounded.

## 8. Build & packaging

CMake + Ninja. Targets: `zeditcore`, `zeditmedia`, `zeditrender` (static
libs), `zedit` executable, `zedittests`. Packaging: Flatpak manifest and
AppImage script in `packaging/`, CI in `.github/workflows/ci.yml` builds and
runs tests on Ubuntu.
