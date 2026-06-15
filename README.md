# PivotTool

A free, open-source Unreal Engine editor plugin to control actor pivot points
directly in the viewport.

## Features

- **27 pivot presets** — snap the pivot to any combination of min / center / max
  on each axis (3³ = 27 positions).
- **Manual offset** — nudge the pivot in local or world space.
- **Set from gizmo** — use the current gizmo location as the new pivot.
- **Copy / paste pivot** between actors (local or world space).
- **Bake into Static Mesh** — move mesh vertices so the origin matches the
  current pivot offset, with options to keep actors in place and freeze
  rotation / scale.
- **Align multiple actors** along X / Y / Z by min or max bounds.
- **Reset pivot** back to bounds center.

## Installation

1. Copy the `PivotTool` folder into your project's `Plugins/` directory.
2. Regenerate project files and rebuild (the plugin contains an Editor module).
3. Enable **PivotTool** in *Edit → Plugins → Editor* and restart the editor.

## Compatibility

- Unreal Engine 5.7 (Editor-only module).

## License

[MIT](LICENSE) © 2026 Maksym Vitman — free for personal and commercial use.
