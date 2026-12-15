# Testing strategy

## Automated checks

The CTest suite covers:

- zoom limits;
- mesh visibility;
- mesh geometry and deduplication;
- deterministic particle and fragment buffers and trail-density bounds;
- volumetric particle inertia and fixed-step timing; gentle return to the
  current guide, and stronger gestures that allow another guide to capture a
  particle without a position jump, using velocity relative to the moving guide;
- projected particle motion during mouse press and release, replayed at
  two-monitor size and minimum zoom: depth saturation, response to passing
  wave pulses, and transition from free flight back to the guide, including
  the largest per-tick change in projected velocity as hover settles;
- independent fragment emission, drift, fade and lifetime multiplier, with
  birth lane preserved through emitter capture and no teleport on respawn;
  an airborne head finishes and fades before respawning at the opposite edge;
- 3D ribbon guidance with frozen particle transport and impact fronts that
  travel in both directions, get stronger with relative crossing speed and
  attenuate with distance along the guide;
  check projected impact origin, visibility at minimum zoom, weaker transmitted
  fronts at ribbon crossings, and no transfer between ribbons separated in depth;
- CPU/GPU spline equivalence when an OpenGL 3.3 context is available;
- the GPU spline path (marked skipped by CTest when the headless environment
  cannot create an OpenGL 3.3 context);
- output visibility and pause behavior;
- the QML-to-native configuration contract;
- custom color parsing and neutral fallback for invalid hex strings;
- the KWin power-save bridge and render-pause contract;
- dynamic KScreen topology parsing, including negative coordinates.

Run:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
ctest --test-dir build --output-on-failure
qmllint package/contents/ui/main.qml package/contents/ui/config.qml
package/translate/build.sh
bash -n install.sh uninstall.sh scripts/*.sh package/translate/*.sh
./scripts/check-version.sh
python3 tests/test-kscreen-topology.py
```

## Manual post-installation checks

1. Install the package in a Plasma session.
2. Open the wallpaper configuration page.
3. Confirm that the settings page is visible.
4. Check the complete page under an English Plasma locale; all labels and options must be English.
5. Check the complete page under an Italian Plasma locale; the shipped Italian catalog must be used.
6. Check pointer hover, press and release behavior.
7. Check wheel zoom, minimum/maximum limits and sensitivity.
8. Check mesh and particle presets.
9. Confirm the default trail intensity/density/length are 1.00× and the `Original` palette keeps the existing appearance; verify trail controls in volumetric 3D and color palettes in both simulations.
10. Apply each color preset and verify it changes only flow/particle color settings; flow speed, geometry/count, quality and FPS must remain unchanged. A curated aesthetic must lock the separate particle and wave palette selectors. Selecting top-level `Custom` unlocks them without changing colors; manually changing color settings keeps the aesthetic on `Custom`.
11. In the top-level aesthetic selector, choose `Custom`, then choose `Custom` in the particle color selector; confirm first use copies a representative of the current palette. Set separate core and trail colors with both the compact swatch color dialog and `#RRGGBB` fields. Check the core in both simulations and the trail in volumetric 3D. Switch to a curated aesthetic and back to top-level `Custom`; confirm the saved custom values return.
12. With top-level `Custom` selected, choose `Custom` in the wave color selector; confirm upper, center and lower group colors are independently editable and persistent. Editing one group must preserve the other two. With palette linking enabled, verify the Custom center color drives the particle core and the Custom lower color drives the trail; disabling linking restores the saved particle palette.
13. With a non-Original flow palette, toggle upper/center/lower accents and verify the three regions use related colors. Toggle palette linking and confirm Aurora/Ice map to Cool, Sunset to Warm and Neon to Rainbow; turning linking off restores the separately saved particle palette.
14. Vary flow highlight, saturation and brightness at minimum/default/maximum; verify they affect waves only. Enable hue animation and confirm a slow 60-second cycle; Original stays white and animation is off by default.
15. Vary trail density and verify only the number of trails changes; the configured particle population must remain unchanged. Check intensity and length at their minimum, default and maximum values.
16. For optional GPU attribution, start `plasmashell` with `XMB_PARTICLE_GPU_TIMERS=1` in its environment and inspect the log for separate asynchronous sprite/trail averages. The values are per output and diagnostic, not a substitute for repeatable A/B timing.
17. On multiple monitors, enable the `Multiscreen` option and inspect the runtime topology with `scripts/multiscreen-diagnose.sh`.
18. Run `scripts/multiscreen-diagnose.sh` and verify that it reports the actual output names, rectangles and virtual bounds.
19. Confirm grid continuity at monitor seams, including unequal and vertically offset outputs.
20. Toggle `Energy saving` off; verify that a fully covered output keeps rendering, then enable it and verify the covered-output pause resumes.
21. At zoom 0.40–3.50, confirm waves and particles cover the physical outputs rather than collapsing into a centered band; framebuffer edges clip the fixed expanded source domain. Test Shift+wheel and cursor-pivot zoom, including camera direction, cursor focus and zoom-in/out behavior. Verify that fragments drift independently and cross linked monitor seams without jumping.
22. Run `scripts/diagnose.sh` and inspect the `plasmashell` log.
23. In volumetric 3D, sweep the cursor gently, then repeat with more force near
    adjacent guides. Gentle deflections should settle back; strong ones may
    launch the particle briefly. It should return if no other guide is close
    in 3D and aligned with its travel. Look for sparse fragments that move and
    fade independently. Pan to the source edge and check for a gradual fade
    rather than an airborne head jumping at a wrap. Change flow counts while
    the wallpaper is running and check particles use the new guides. Repeat
    at 15 and 120 FPS and check that Pseudo-2D retains its direct cursor
    response and has no fragments.
24. In volumetric 3D, push a luminous particle across its ribbon with the
    cursor. A stronger crossing should produce a more visible bend that moves
    along the ribbon in both directions, stronger with the flow. A highlight
    should travel with the bend; the fragments must not create extra impulses.
    Check that the pulse widens and weakens as it travels across
    linked outputs. Where two ribbons approach, look for a weaker moving bend
    on the receiving ribbon. The waves should settle without residual motion
    from the impact, and the effect should be absent in Pseudo-2D.

## Acceptance criteria

A release is ready only when:

- CMake configuration succeeds;
- all CTest cases pass or are explicitly skipped when the host lacks the
  required OpenGL context;
- `qmllint` reports no errors;
- all Bash scripts pass `bash -n`;
- Plasma recognizes and installs the package;
- the wallpaper remains available after restarting `plasmashell`;
- no build artifact or local backup is tracked by Git;
- rollback through `uninstall.sh` is available.

Automated checks do not replace visual verification of the renderer or manual
multi-monitor testing.
