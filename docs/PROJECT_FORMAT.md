# Zedit Project Format (`.zedit`)

Zedit project files are UTF-8 JSON documents (conventionally with the
`.zedit` extension). They are plain text, diff-friendly, and documented
here. Media (video, audio, images) is referenced by path — a project file
itself never embeds binary media.

## Compatibility rules

- `schemaVersion` is an integer. The current value is **1**.
- Loaders **must ignore unknown keys** and unknown enum names. This makes
  files written by newer versions forward-compatible: unknown effect
  parameters, unknown transform properties, and unknown layer fields are
  dropped silently rather than rejected.
- Removing a key from the schema is a breaking change and requires
  bumping `schemaVersion` and a migration path.
- Colors are stored as `#aarrggbb` hex strings (alpha first, matching
  `QColor` parsing) and may also be read as `#rrggbb` or
  `[r, g, b, (a)]` float arrays.

## Top-level object

```json
{
  "schemaVersion": 1,
  "application": "zedit",
  "name": "My Project",
  "mainComposition": "comp1",
  "media": [],
  "compositions": []
}
```

| Key               | Type   | Meaning                                      |
|-------------------|--------|----------------------------------------------|
| `schemaVersion`   | int    | Format version, currently `1`                 |
| `application`     | string | Always `"zedit"`                              |
| `name`            | string | Project name                                  |
| `mainComposition` | string | `id` of the composition opened in the viewer  |
| `media`           | array  | Project media bin entries (`ClipMedia`)       |
| `compositions`    | array  | All compositions; pre-comps live here too     |

## Media bin entry (`ClipMedia`)

```json
{
  "path": "assets/clip.mp4",
  "name": "clip.mp4",
  "type": "video",
  "duration": 10.0,
  "width": 1920,
  "height": 1080,
  "fps": 30.0,
  "hasAudio": true,
  "hasVideo": true
}
```

`path` should be **relative to the project file** so projects remain
portable; absolute paths are accepted for media outside the project
folder. `type` is one of `"video"`, `"audio"`, `"image"`.

## Composition

```json
{
  "id": "comp1",
  "name": "Main",
  "width": 1920,
  "height": 1080,
  "fps": 30.0,
  "duration": 10.0,
  "background": "#ff101418",
  "motionBlur": { "enabled": true, "shutterAngle": 180.0, "samples": 8 },
  "layers": [],
  "markers": []
}
```

- Layers are stored **top-first** (index 0 renders last, on top).
- `background` is a color as described above.
- `shutterAngle` is in degrees (0–360); `samples` is the number of
  sub-frame renders used for motion blur.

### Marker

```json
{ "frame": 30.0, "label": "beat", "color": "#ffff8800" }
```

## Layer

```json
{
  "id": 1,
  "type": "shape",
  "name": "Circle",
  "start": 0.0,
  "duration": 5.0,
  "inPoint": 0.0,
  "speed": 1.0,
  "parentId": 0,
  "blend": "normal",
  "matte": "none",
  "solo": false,
  "locked": false,
  "visible": true,
  "audioDetached": false,
  "source": "",
  "solidColor": "#ff204060",
  "preCompId": "",
  "transform": {},
  "audio": {},
  "text": {},
  "shape": {},
  "effects": []
}
```

| Key         | Type   | Meaning                                                        |
|-------------|--------|----------------------------------------------------------------|
| `id`        | int    | Unique within the composition; `parentId` refers to it          |
| `type`      | string | `video`, `image`, `audio`, `text`, `shape`, `solid`, `adjustment`, `camera`, `precomp` |
| `start`     | double | Timeline start, in composition seconds                          |
| `duration`  | double | Visible duration in seconds (trimmed)                           |
| `inPoint`   | double | Offset into the source media (seconds)                          |
| `speed`     | double | Playback rate (1.0 = normal; time remapping)                    |
| `parentId`  | int    | Parent layer id for hierarchical transforms, 0 = none           |
| `blend`     | string | Blend mode, see table below                                     |
| `matte`     | string | `none`, `alpha`, `alpha-inverted`, `luma`, `luma-inverted`      |
| `preCompId` | string | For `precomp` layers: the nested composition's `id`             |
| `source`    | string | Path to media for `video`/`image`/`audio` layers                |

Blend modes: `normal`, `multiply`, `screen`, `overlay`, `darken`,
`lighten`, `color-dodge`, `color-burn`, `hard-light`, `soft-light`,
`difference`, `exclusion`, `hue`, `saturation`, `color`, `luminosity`,
`add`.

`text`, `shape`, and `audio` are present for the corresponding layer
types (see below); `transform` and `effects` are present on all layers.

### Transform properties (`transform`)

Each entry maps a property name to a [KeyframeTrack](#keyframetrack).
Known property names:

- All layers: `position` (point), `scale` (%), `rotation` (degrees),
  `anchor` (point), `opacity` (%), `skew`.
- `camera` and `precomp` layers also use `zoom` (%).
- `video` and `audio` layers also use `volume` (%) and `pan` (-1..1).

Effect parameters are stored inside each `EffectInstance`, not here.

### AudioProperties

```json
{ "volume": 100.0, "pan": 0.0, "fadeIn": 0.0, "fadeOut": 0.0, "mute": false }
```

`fadeIn`/`fadeOut` are seconds. `volume` is 0–100+ (values above 100
boost). Sample-accurate mixing honors these plus any `volume`/`pan`
keyframes in `transform`.

### TextStyleData (text layers)

```json
{
  "text": "Hello",
  "font": "DejaVu Sans",
  "size": 96.0,
  "bold": false,
  "italic": false,
  "tracking": 0.0,
  "lineHeight": 1.2,
  "fill": "#ffffffff",
  "strokeColor": "#ff000000",
  "strokeWidth": 0.0,
  "shadow": false,
  "shadowColor": "#80000000",
  "shadowOffset": [4.0, 4.0],
  "shadowBlur": 8.0,
  "gradientFill": false,
  "gradientStart": "#ff4fc3f7",
  "gradientEnd": "#ffab47bc",
  "gradientStartPoint": [0.0, 0.0],
  "gradientEndPoint": [100.0, 100.0],
  "perCharPosition": 0.0,
  "perCharOpacity": 0.0,
  "perCharRotation": 0.0,
  "stagger": 2.0
}
```

`perChar*` values are per-character offsets animated with `stagger`
(frames between character starts). Fonts are resolved through
fontconfig; use any family visible to `fc-list`.

### ShapeData (shape layers)

```json
{
  "kind": "ellipse",
  "size": [200.0, 200.0],
  "cornerRadius": 0.0,
  "sides": 5,
  "innerRadius": 50.0,
  "penPath": "",
  "boolOp": "none",
  "fillKind": "solid",
  "fillColor": "#ff4fc3f7",
  "gradientStart": "#ffffffff",
  "gradientEnd": "#ff000000",
  "gradientStartPoint": [0.0, 0.0],
  "gradientEndPoint": [100.0, 0.0],
  "stroke": 0.0,
  "strokeColor": "#ff000000"
}
```

- `kind`: `rectangle`, `ellipse`, `polygon`, `star`, `pen`
  (`penPath` holds an SVG-like path description for pen shapes).
- `fillKind`: `solid`, `linear-gradient`, `radial-gradient`.
- `boolOp`: `none`, `union`, `subtract`, `intersect`, `difference`
  (applied against the layer's boolean target path).

### EffectInstance

```json
{
  "id": "blur-gaussian",
  "enabled": true,
  "params": {
    "radius": { "static": 12.0, "keys": [] }
  }
}
```

`id` refers to a registered effect definition (see
[EFFECT_AUTHORING.md](EFFECT_AUTHORING.md) for the full list and shader
binding). Unknown effect ids and unknown parameter names are ignored on
load (forward compatibility). Effects are applied in array order;
reordering in the JSON reorders the stack.

## KeyframeTrack

```json
{
  "static": 100.0,
  "interp": "double",
  "keys": [
    {
      "frame": 0.0,
      "value": 100.0,
      "easing": "ease-in-out",
      "hOut": [0.33, 0.33],
      "hIn": [0.66, 0.66]
    }
  ],
  "expression": "value * 2"
}
```

| Key          | Meaning                                                                 |
|--------------|-------------------------------------------------------------------------|
| `static`     | Value used when there are no keys (any JSON scalar, point array, or color) |
| `interp`     | `double` (default), `color`, `point`, `bool`, `string`                   |
| `keys`       | Sorted by `frame`; omit for a non-animated property                     |
| `easing`     | `linear`, `ease-in`, `ease-out`, `ease-in-out`, `hold`, `bezier`         |
| `hOut`/`hIn` | Bézier control points (0–1 xy range) when easing is `bezier`            |
| `expression` | Optional sandboxed expression; result overrides the sampled value       |

The easing of a key describes the interpolation **from** that key to the
next. When a track becomes non-animated (its last key is removed), the
last key's value is kept as `static`, matching editor behavior.

Expressions are sandboxed: an allow-listed, JS-like language with
arithmetic, comparisons, math functions (`sin`, `cos`, `abs`, `min`,
`max`, `pow`, `sqrt`, `floor`, `ceil`, `round`), the variables `value`,
`frame`, `time`, and no I/O, loops, or property access. Invalid
expressions fail at parse time and the track falls back to its sampled
value.

## Example

See [`resources/demo/demo.zedit`](../resources/demo/demo.zedit) for a
complete project exercising keyframes, easing, effects, text, shapes,
audio, and a nested pre-composition.
