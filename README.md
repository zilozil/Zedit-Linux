# Zedit — free motion graphics & video editor for Linux

Zedit is an open-source, offline-first motion graphics and video editing
application for Linux, inspired by mobile editors (Alight Motion) and
adapted for the desktop with full mouse, keyboard, and touch support.

> **Zedit has no watermarks, no telemetry, no accounts, and no paid
> features. Everything below is free forever.**

## Features

- **Unlimited layers** — video, image, audio, text, shape, solid,
  adjustment, camera (2.5D parallax), and pre-compositions (nested comps).
- **Keyframe everything** — position, scale, rotation, anchor, opacity,
  color, effect parameters, audio volume/pan; easing from linear to
  custom bézier with a curve editor, overshoot/bounce presets, and a
  sandboxed JS-like expression language.
- **Effects** — blur (gaussian/motion/radial), glow, drop shadow, stroke,
  color correction/levels/curves/LUT (.cube), chromatic aberration,
  glitch, VHS, pixelate, halftone, noise/grain, wave, twist, bulge, lens
  distortion, wipe, crossfade. Reorderable per-layer stack, every
  parameter keyframable, presets import/export as JSON.
- **Text & shapes** — fontconfig system fonts, fill/stroke/shadow/
  gradient, per-character animation with stagger; vector shapes with
  boolean operations and gradients.
- **Timeline** — drag, trim, split, ripple delete, duplicate, snapping,
  markers, frame-accurate scrubbing, layer parenting, all standard blend
  modes, alpha/luma track mattes, motion blur with shutter angle.
- **Audio** — sample-accurate mixer, volume/pan keyframes, fades,
  reverb/compressor DSP, WAV/MP3/AAC/OGG/FLAC import.
- **Import** — MP4/MOV/MKV/WebM (H.264/H.265/VP9/AV1), PNG/JPG/WebP/GIF
  sequences, SVG, all audio formats above.
- **Export (never watermarked)** — MP4 (H.264/H.265), WebM (VP9),
  ProRes, GIF, PNG/JPG image sequences, still frames, WAV; up to 4K+,
  custom fps, CFR/VBR bitrate, alpha export (ProRes 4444 / VP9 alpha),
  hardware encoders (VAAPI/NVENC) with CPU fallback, background render
  queue with progress/pause/cancel.
- **UI** — dark/light/high-contrast themes, resizable docked panels
  (project bin, viewer, properties/effects, timeline), grid/safe-area/
  symmetry/onion-skin overlays, autosave, crash recovery, fully editable
  keyboard shortcuts, screen-reader labels.

## Screenshots

> Placeholders — will be replaced with real captures.

| Main workspace | Curve editor | Render queue |
|---|---|---|
| ![Main workspace](docs/screenshots/main-window.png) | ![Curve editor](docs/screenshots/curve-editor.png) | ![Render queue](docs/screenshots/render-dialog.png) |

## Building

Requirements: CMake ≥ 3.21, Ninja (or Make), Qt 6.6+ (Base, Declarative,
QuickControls2), FFmpeg development libraries
(libavcodec, libavformat, libswscale, libswresample, libavutil), fontconfig.

### Ubuntu 24.04+

Ubuntu 24.04's archive ships Qt 6.4, below Zedit's Qt ≥ 6.5 requirement.
On 24.04, either install a current Qt with [aqtinstall](https://aqtinstall.readthedocs.io/)
(`pip install aqtinstall && aqt install-qt linux desktop 6.8.3 gcc_64`, then
add its bin dir to `PATH` and set `CMAKE_PREFIX_PATH` to its `gcc_64` prefix),
or use the prebuilt Flatpak/AppImage. On Ubuntu 24.10+ the archive Qt is
new enough:

```bash
sudo apt install build-essential cmake ninja-build \
    qt6-base-dev qt6-declarative-dev \
    qml6-module-qtquick-controls qml6-module-qtquick-layouts \
    libavcodec-dev libavformat-dev libswscale-dev libswresample-dev libavutil-dev \
    libfreetype-dev fontconfig
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DZEDIT_BUILD_APP=ON -DZEDIT_BUILD_TESTS=ON
cmake --build build
./build/src/app/zedit
```

### Fedora 40+

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtdeclarative-devel \
    qt6-qtquickcontrols2-devel ffmpeg-devel fontconfig-devel
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DZEDIT_BUILD_APP=ON -DZEDIT_BUILD_TESTS=ON
cmake --build build
./build/src/app/zedit
```

(FFmpeg on Fedora comes from RPM Fusion; the editor works with any
FFmpeg 5+ build.)

### Arch

```bash
sudo pacman -S base-devel cmake ninja qt6-base qt6-declarative qt6-quickcontrols2 ffmpeg fontconfig
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DZEDIT_BUILD_APP=ON -DZEDIT_BUILD_TESTS=ON
cmake --build build
./build/src/app/zedit
```

### Tests

```bash
ctest --test-dir build --output-on-failure
```

The suite covers the timeline model, keyframe interpolation, project
serialization (including the demo project file), and the export pipeline
(WAV/MP4/still/sequence round-trips with synthetic fixtures). All tests
run offline.

## Installing

### Quick install (recommended, ~100–200 MiB on disk)

A small installer with a GUI progress experience (zenity on GNOME, polished
terminal elsewhere). It downloads the single self-contained AppImage from
GitHub Releases, verifies its SHA-256, and registers the menu entry and
icon — one file on disk, clean uninstall:

```bash
curl -fLO https://raw.githubusercontent.com/zilozil/Zedit-Linux/main/packaging/installer/zedit-install
chmod +x zedit-install
./zedit-install            # add --uninstall to remove everything again
```

Tagged releases (`v*`) publish the AppImage and `sha256sums.txt`
automatically via the Release workflow, so the installer always fetches
the latest verified build.

### Flatpak (sandboxed)

```bash
flatpak-builder --install --force-clean build-flatpak packaging/flatpak/com.zedit.Zedit.json
flatpak run com.zedit.Zedit
```

### AppImage (manual)

```bash
./packaging/appimage/build-appimage.sh
```

### From source

See [Building](#building) below, then run `./build/src/app/zedit`.

- **CI**: GitHub Actions builds and runs the test suite on every push;
  AppImage artifacts are produced on `main` and releases on tags.

## Documentation

- [Architecture overview](docs/ARCHITECTURE.md)
- [Project format (JSON schema)](docs/PROJECT_FORMAT.md)
- [Effect authoring guide](docs/EFFECT_AUTHORING.md)
- [Keyboard shortcuts](docs/SHORTCUTS.md)
- [Roadmap (including deferred features and why)](docs/ROADMAP.md)
- [Delivery index](PARTS.md)

## Demo project

`resources/demo/demo.zedit` is a complete project exercising keyframes
(with bézier easing), effects, gradient text, shapes, a camera layer,
volume-keyframed audio, and a nested pre-composition. Open it with
**File → Open** or `zedit resources/demo/demo.zedit`. The bundled
`assets/tone.wav` is a generated 4-second sine sweep; the parser test
loads this file on every CI run.

## License

GPL-3.0-or-later — see [LICENSE](LICENSE). All dependencies (Qt, FFmpeg,
fontconfig) are open-source and packaged on major distributions.
