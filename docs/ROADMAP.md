# Zedit Roadmap

This list exists to be explicit about what is implemented today and what
is deliberately deferred, with the reason. Anything not listed here as
deferred is implemented (see [ARCHITECTURE.md](ARCHITECTURE.md) and
[PARTS.md](../PARTS.md)).

## Implemented

- Unlimited layers: video, image, audio, text, shape, solid, adjustment,
  camera, pre-composition (nested comps).
- Timeline: drag, trim, split, ripple delete, duplicate, snapping,
  markers, frame-accurate scrubbing, solo/mute, track mattes (alpha/luma,
  inverted), layer parenting, all standard blend modes.
- Keyframing of every property (transform, color, effect parameters,
  audio volume/pan) with linear / ease-in / ease-out / ease-in-out /
  hold / custom bézier easing and a curve editor; sandboxed expressions
  (`value`, `frame`, `time`, math functions, `loop()`).
- Effects: transform, gaussian/motion/radial blur, glow, drop shadow,
  stroke, color correction, levels, curves, LUT (.cube), chromatic
  aberration, glitch, VHS, pixelate, halftone, noise/grain, wave, twist,
  bulge, lens distortion, wipe, crossfade — CPU-raster implementation
  with a GLSL shader set for GPU preview.
- Text: fontconfig fonts, size/tracking/line-height, fill/stroke/shadow/
  gradient, per-character animation with stagger.
- Shapes: rectangle, ellipse, polygon, star, pen paths, boolean
  operations, solid/linear/radial gradient fills.
- Camera layer: 2.5D parallax camera with position/zoom/rotation
  keyframing.
- Audio: sample-accurate mixer, volume/pan keyframes, fades, reverb and
  compressor DSP, WAV/MP3/AAC/OGG/FLAC import, WAV/PCM export.
- Export: MP4 (H.264/H.265), WebM (VP9), ProRes, GIF, PNG/JPG sequences,
  stills, WAV; custom resolution/fps/bitrate; alpha (ProRes 4444 /
  RGBA); background render queue with progress/pause/cancel; hardware
  encoders (VAAPI/NVENC) with CPU fallback.
- UI: dark/light/high-contrast themes, dockable resizable panels, viewer
  with zoom/pan and grid/safe-area/symmetry/onion-skin overlays, project
  bin, properties/effects panels, render dialog, editable shortcuts,
  autosave, crash recovery.
- JSON project format (schemaVersion 1, forward-compatible, documented),
  fuzz-tested parser, offline test suite.

## Deferred (with reasons)

| Feature | Reason | Target |
|---------|--------|--------|
| SVG vector import (true vector rasterization) | The file filter accepts `.svg`, but rasterization goes through QImage. Proper vector rendering needs the QtSvg module (`qt6-svg-dev`) wired into the image loader, plus per-layer SVG→QPainterPath conversion so shapes stay editable. | 0.2 |
| GPU execution of the full effect stack | GLSL shaders exist and are used for preview, but the authoritative compositor is CPU-raster to guarantee identical export output. A QSGRenderNode-based scene-graph renderer that executes the same stack on GPU requires a reference rasterizer diff harness first. | 0.2–0.3 |
| Disk-backed frame cache | RAM frame cache (LRU, 512 MB default) is implemented; a disk layer needs cache invalidation keyed on project hashes and a cache-size UI. | 0.2 |
| Proxy/preview-resolution media | Compositor already supports arbitrary render scale (used by preview quality), but automatic proxy generation (lower-res FFmpeg transcodes with relink) is not wired into the UI. | 0.2 |
| Audio EQ and pitch tools | Reverb and compressor exist in the DSP chain; a parametric EQ needs biquad filter design and per-band UI. | 0.3 |
| Beat markers (audio waveform analysis) | Marker system exists; beat detection needs onset detection (spectral flux) in the media engine. | 0.3 |
| Auto-orient to path | Overshoot/bounce easing presets and `loop()` expressions are implemented; auto-orient (rotation following the position path tangent) needs per-frame derivative sampling in the compositor. | 0.3 |
| Frame blending on speed-changed layers | Time remapping (`speed`) is implemented with nearest-frame sampling; blended interpolation needs a two-sample compositor path. | 0.3 |
| Vulkan Video encode/decode | VAAPI/NVENC are wired; Vulkan Video adds a dependency on newer FFmpeg builds and driver maturity on distros. | 0.4 |
| OpenColorIO color management | Color pipeline is premultiplied-alpha RGBA 8/16/float with sRGB handling; full OCIO config support adds a heavy runtime dependency that not all distros package consistently. A minimal ICC/exposure-tag workflow lands first. | 0.4 |
| Localization catalogs | UI strings are centralized in the QML theme/controller layer ready for extraction; `.ts` catalogs and Linguist wiring land when the UI stabilizes post-0.2. | 0.3 |

## Non-goals (permanent)

- Watermarks, export limits, accounts, telemetry, or paid tiers. Zedit is
  and stays fully free software.
