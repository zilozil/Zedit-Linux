# PARTS.md — delivery index

Ordered delivery of the Zedit codebase. Each part is complete before the next
begins; this file is updated as parts land.

| Part | Scope | Status |
|------|-------|--------|
| 1 | Architecture document, CMake skeleton, directory layout | done |
| 2 | Core data model: keyframes, easing curves, layers, compositions, timeline model, undo/redo, blend modes, mattes, parenting | done |
| 3 | Project JSON serialization (versioned schema, forward-compatible) + sandboxed expression engine | done |
| 4 | Media engine: FFmpeg decode, encoder (MP4/H.264/H.265, WebM/VP9, ProRes, GIF, PNG/JPG seq, stills, alpha), audio mixer + DSP, render queue, caches/proxies | done |
| 5 | Render engine: CPU raster compositor, effect library (transform/blur/glow/shadow/stroke, color correction + LUT, stylize, warp, wipe/transition), motion blur, frame blending, GLSL shader set for GPU preview | done |
| 6 | Text (fontconfig fonts, fill/stroke/shadow/gradient, per-character animation) and vector shapes (rect/ellipse/polygon/star/pen, booleans, gradients) | done |
| 7 | QML UI: dark/light themes, project bin, viewer (zoom/pan/rotate, onion skin, grid/safe/symmetry overlays), timeline, properties/effects panel, keyframe & curve editors, shortcut editor, autosave/crash recovery | done |
| 8 | Tests: timeline model, keyframe interpolation, project serialization, export pipeline (synthetic fixtures, offline), parser fuzzing | done |
| 9 | Packaging: Flatpak manifest, AppImage script, .desktop, icon, CI | done |
| 10 | Docs: effect authoring guide, project format spec, shortcut list, demo project, README | done |

Deferred (with reasons) — see `docs/ROADMAP.md`.
