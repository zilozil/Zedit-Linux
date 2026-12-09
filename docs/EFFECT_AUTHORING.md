# Effect authoring guide

Zedit effects exist in two render paths:

1. **CPU raster path** (`src/render/EffectsRaster.cpp`) — the reference implementation. Every
   effect runs here for exports, headless rendering, and as fallback on GPUs without the required
   features. It is always complete.
2. **GPU shader path** (`resources/shaders/*.frag`) — GLSL 3.30 translations used by the scene-graph
   preview renderer. A shader is optional; effects without a GPU translation keep rendering on the
   CPU path.

## Effect definition

Effects are data-driven. `src/core/EffectBuiltins.cpp` registers every built-in as an `EffectDef`:

```cpp
EffectDef d;
d.id = QStringLiteral("blur-gaussian");      // stable id, referenced by projects and shaders
d.label = QStringLiteral("Gaussian Blur");   // shown in the effects panel
d.category = QStringLiteral("blur");         // blur | glow | color | stylize | warp | distort | transition
d.shader = QStringLiteral("blur_gaussian");  // resources/shaders/<shader>.frag, empty = CPU only
d.params = {
    num("radius", "Radius (px)", 8, 0, 500),
    num("iterations", "Quality", 2, 1, 4),
};
registerEffect(std::move(d));
```

Parameter helpers in `EffectBuiltins.cpp`: `num()`, `pointParam()`, `colorParam()`, `boolParam()`,
`enumParam()`, `stringParam()`. Every parameter is keyframable unless `keyframable = false`.

## CPU implementation

Add a static method to `EffectsRaster` and dispatch on the effect id in
`EffectsRaster::apply()`. Convention: operate on `QImage::Format_ARGB32_Premultiplied`
input, return the same format, never modify the input image in place. Time-dependent effects
receive `timeSeconds` so they stay deterministic for a given frame — required for reproducible
exports.

## GPU implementation

Add `resources/shaders/<shader>.frag`. Required uniforms and their meaning:

| Uniform        | Meaning                                              |
|----------------|------------------------------------------------------|
| `uSource`      | Source layer texture, premultiplied alpha            |
| `uTexelSize`   | `1.0 / textureSize(uSource, 0)`                      |
| `uTime`        | Effect time in seconds (frame / composition fps)     |
| everything else| One uniform per `ParamDef`, named `u` + PascalCase   |

The shader contract:

- Input and output colors are **premultiplied alpha**. Never emit a color whose channels exceed
  its alpha.
- Sampling outside `[0,1]` is transparent black; replicate `wrapIndex` semantics from the CPU
  implementations when an effect needs wrapped edges.
- Animate only from `uTime`, never from wall-clock, so previews match exports.

The vertex shader is shared (`default.vert`); it applies the layer matrix and passes through the
texture coordinate.

## Adding a new effect, checklist

1. Register the `EffectDef` in `src/core/EffectBuiltins.cpp` (id, label, category, params).
2. Implement the CPU path in `src/render/EffectsRaster.cpp` and dispatch it in `apply()`.
3. Optionally add `resources/shaders/<name>.frag` and set `d.shader`.
4. Add the effect to `resources/demo/demo-project.zedit` only if it demonstrates something new.
5. Unit-test any pure math (curve maps, LUT math) in `tests/`.

## Presets

Effect stacks serialize as JSON (`EffectPreset` in `src/core/Effect.h`). Preset files are plain
JSON:

```json
{
    "name": "Neon title",
    "effects": [
        { "id": "glow", "enabled": true, "params": { "radius": { "static": 18 } } }
    ]
}
```

Parameter values follow the project format (`docs/PROJECT_FORMAT.md`): either
`{ "static": value }` or `{ "keys": [ { "frame": 0, "value": 0, "easing": "ease-in-out" } ] }`.
Users can save presets from the effects panel and import/export them as `.zeditfx` files.
