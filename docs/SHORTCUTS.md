# Zedit Keyboard Shortcuts

All shortcuts are user-editable (**Help → Keyboard Shortcuts**, or the
shortcut editor dialog). Custom bindings are stored in QSettings under
`shortcuts` and override the defaults below.

## Playback

| Action            | Default   |
|-------------------|-----------|
| Play / pause      | `Space`   |
| Next frame        | `Right`   |
| Previous frame    | `Left`    |
| Zoom in (viewer)  | `+`       |
| Zoom out (viewer) | `-`       |
| Fit frame to view | `Shift+Z` |

## Project

| Action       | Default  |
|--------------|----------|
| New project  | `Ctrl+N` |
| Open project | `Ctrl+O` |
| Save         | `Ctrl+S` |

## Timeline editing

| Action                 | Default        |
|------------------------|----------------|
| Split clip at playhead | `Ctrl+Shift+S` |
| Duplicate selection    | `Ctrl+D`       |
| Delete selection       | `Del`          |
| Add marker             | `M`            |

## History

| Action | Default        |
|--------|----------------|
| Undo   | `Ctrl+Z`       |
| Redo   | `Ctrl+Shift+Z` |

## Overlays

| Action              | Default        |
|---------------------|----------------|
| Toggle grid         | `Ctrl+G`       |
| Toggle safe area    | `Ctrl+Shift+G` |
| Toggle onion skin   | `Ctrl+Shift+O` |

## Mouse & touch

| Gesture / interaction  | Effect                     |
|------------------------|----------------------------|
| Timeline drag          | Move selected clip in time |
| Timeline edge drag     | Trim clip in/out point     |
| Viewer drag            | Pan canvas                 |
| Viewer wheel / pinch   | Zoom canvas                |
| Playhead drag on ruler | Frame-accurate scrubbing   |

## Accessibility

- Every toolbar button and control carries an `Accessible.name` for
  screen readers.
- All panels are reachable by keyboard focus navigation; the layout uses
  resizable splitters instead of fixed pixel geometry.
- A high-contrast theme variant is available alongside dark and light.
