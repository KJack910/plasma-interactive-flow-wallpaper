# Changelog

All notable changes are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow
Semantic Versioning.

## [Unreleased]

- Reserved for changes after 1.1.0.
- Localized settings with English source strings and an Italian catalog.
- Install the Italian message catalog in the standard XDG locale tree for the settings dialog and remove it on uninstall.
- Complete configuration-property forwarding from Plasma QML to the native renderer.
- Headless-safe render-pause behavior and registered KWin/Node/Python integration tests.
- Runtime-derived multiscreen diagnostics without DP-1/DP-2 topology assumptions.
- Removed the layout-sensitive Diagnostics checkbox from the normal wallpaper settings page.
- Made Energy saving the master switch for automatic hidden/covered-output pausing.
- Unified hidden and covered-output pausing into one Energy saving setting.
- Make the established expanded source domain and camera bounds the single default; remove the redundant Horizontal overscan setting while preserving the 0.40–3.50 zoom range and existing zoom behavior.
- Bring the particle pulse closer to its trail attachment point by sharing one head/tail anchor in the sprite shader.
- Upload only the wave-mesh columns required by the current output while preserving their original global lattice coordinates and phase.
- Use the fixed expanded global source domain for both waves and particles at zoom-out; leave particle simulation unchanged and let each output framebuffer clip the shared scene.
- Keep Shift+wheel as camera navigation without changing magnification; do not introduce automatic particle LOD or reduce quality behind the user's back.
- Separate sprite and trail vertex buffers so the sprite pass submits only the configured particle population; retain the existing trail geometry by default.
- Add opt-in asynchronous GPU timing for sprite and trail passes via `XMB_PARTICLE_GPU_TIMERS=1`.
- Expose trail intensity, density and length plus particle color palettes, with neutral defaults matching the existing appearance.
- Add independent flow palettes and optional upper/center/lower color accents with opt-in mapping from flow palettes to particle palettes.
- Add flow-only highlight, saturation and brightness controls plus an optional 60-second hue cycle; all defaults preserve the existing appearance.
- Add Custom, Original, Aurora, Ice, Sunset and Neon color presets that change only color-related settings and remain editable.
- Keep unproven shader simplifications out; profile before changing particle equations.
- Lock particle/flow palette selectors under curated aesthetics and make the Qt color picker on each hex swatch discoverable.
- Explicitly parent the embedded Qt Quick color dialog to the wallpaper settings window and avoid native-dialog backend failures.
- Remove global-flow pointer following and expose separate hover, click-response and wheel-navigation controls.
- Add persistent Custom colors for particle cores/trails and upper/center/lower flows; retain curated palettes and preset values.
- Rebuilt the Italian catalog during installation and removed absolute local paths from the translation template.

## [1.1.0] - 2026-09-20

### Added

- Native KDE Plasma 6 wallpaper package with Qt/C++ OpenGL rendering.
- Cursor interaction, cursor-pivot wheel zoom and configurable flow groups.
- Linked virtual-desktop rendering for multi-monitor layouts.
- Automatic per-output pause through the companion KWin script.
- CPU/GPU readings in the configuration UI.
- CTest coverage for zoom, mesh, spline and output-visibility behavior.
- User-local build, installation, diagnostics and removal scripts.

### Changed

- Rendering uses a shared logical desktop surface before per-output clipping.
- Mesh and spline paths include the optimized implementations documented in
  `PERFORMANCE.md`.

### Fixed

- Qt 6 QML type registration compatibility.
- Multi-monitor phase continuity and viewport mapping.
- Mesh index handling for high-quality presets.

[Unreleased]: https://github.com/KJack910/plasma-interactive-flow-wallpaper/compare/v1.1.0...HEAD
[1.1.0]: https://github.com/KJack910/plasma-interactive-flow-wallpaper/releases/tag/v1.1.0
