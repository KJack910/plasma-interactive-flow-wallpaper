# OpenGL/Vulkan performance assessment — September 16, 2026

## December 21, 2026 — Skipping empty space in the nebula pass

The renderer intersects each view ray with conservative bounds on the gas
streams before sampling them. The bounds include the motion of the curved
centerline, the maximum stream width and depth, and displacement from the
pointer and critical sweep. The original sampling grid is retained so that
skipping empty space does not shift samples inside the gas.

Measured on a **Radeon RX 7800 XT**, Mesa 26.3.2, using OpenGL
`GL_TIME_ELAPSED`. The baseline was the working renderer immediately before
the shader change, including the lightning frequency setting. Both variants
rendered offscreen with identical inputs.

| Scene | Before (ms/frame) | After (ms/frame) | GPU time saved |
|---|---:|---:|---:|
| Complete 1920×1080 frame, saved profile | 0.4734 | 0.4207 | 11.1% |
| Complete frame, second run | 0.4686 | 0.4159 | 11.2% |
| Nebula pass, 2 separated streams, 0.40× | 0.1426 | 0.0974 | 31.7% |
| Nebula pass, 3 streams, spacing 0.055, 1× | 0.2996 | 0.1323 | 55.8% |
| Nebula pass, 9 streams, spacing 0.19, 1× | 0.2328 | 0.1059 | 54.5% |

The full-frame test exercised the production renderer on a single output
with quality 1, six ribbons, 60,000 volumetric particles, two high-detail
nebula streams and centered 0.40× zoom. A shared simulation supplied both
variants with identical frames. Each figure is the median of 15 batches of
16 frames after warm-up, alternating draw order. All 17 final RGBA8 images
sampled in each run matched byte for byte. Timings cover renderer commands
and exclude the Plasma compositor and CPU particle simulation.

In a separate paced test, both versions sustained 120 FPS. Eight eight-second
blocks ran in A/B/B/A/B/A/A/B order. After two seconds of warm-up per block,
the board power sensor was sampled once per second. Average board power was
33.5 W before and 33.8 W after, with block averages of 31.2–38.0 W and
30.2–40.7 W respectively. The desktop remained active. This test did not
establish a reduction in whole-board power.

The standalone nebula benchmark also compares RGBA16F buffers for 1, 2, 3
and 9 streams across three detail levels, three zoom levels, interaction
and two animation times. Across 144 images, 62 channel values differed,
with a maximum absolute difference of 0.000245. Its timings use the median
of 13 alternating batches of 32 draws after warm-up.

To repeat the shader comparison from the repository root on Linux with Mesa,
EGL and OpenGL development headers:

```bash
git show 74fb02b:src/nebulashader.h > /tmp/nebula-before.h
c++ -O2 -std=c++20 benchmarks/nebula-gpu.cpp -lEGL -lGL -o /tmp/nebula-gpu
/tmp/nebula-gpu /tmp/nebula-before.h src/nebulashader.h
```

The benchmark prints the selected renderer. On a multi-GPU Mesa system,
`DRI_PRIME` can select the card by PCI address.

## December 21, 2026 — Radeon RX 7800 XT retest

After this retest, the per-output 3D particle filter and live-trail
compaction were removed. Their measurements below describe the previous
implementation and remain here as historical comparisons.

The optimization comparisons below were repeated on **AMD Radeon RX 7800 XT**,
Mesa 26.3.2 and the radeonsi OpenGL driver. The existing isolated EGL
benchmarks selected the discrete GPU using `DRI_PRIME=1`. The active Plasma
wallpaper continued running during the tests, so system load and GPU clocks
could vary. The benchmark scenes are those described in the individual
sections below; they do not all reproduce the user's current wallpaper preset.

Except for the separately identified GL timer query results, the numbers
below are elapsed CPU wall time for submitting batches and waiting for
completion, including any CPU processing and synchronization in each harness.
They are **not isolated GPU execution times**, GPU utilization percentages,
power consumption or end-to-end Plasma FPS. Median and range data from the
small test batches indicate that small differences can be noise.

| Optimization and scenario | Before | After | Unit and interpretation |
|---|---:|---:|---|
| Cursor interaction, waves, no pointer influence | 0.264 | 0.272 | ms/frame, elapsed; no confirmed improvement |
| Cursor interaction, waves, pointer outside radius | 0.227 | 0.270 | ms/frame, elapsed; slower in this sample |
| Cursor interaction, waves, pointer moving | 0.250 | 0.249 | ms/frame, elapsed |
| Cursor interaction, pseudo-2D particles, pointer moving | 15.04 | 15.43 | µs/frame, elapsed; no confirmed improvement |
| Trail compaction, no live trails | 12.29 | 6.23 | µs/frame, elapsed |
| Trail compaction, live trails | 18.04 | 23.72 | µs/frame, elapsed; CPU packing costs more in this case |
| Trail compaction, zero intensity | 17.85 | 3.47 | µs/frame, elapsed |
| Reuse mesh indices, constant-width shifts | 368.1 | 221.1 | µs/frame, elapsed mesh update |
| Reuse mesh indices, horizontal pan | 108.84 | 109.34 | µs/frame, elapsed mesh update; no confirmed change |
| Reuse mesh indices, pan and zoom | 122.90 | 120.90 | µs/frame, elapsed mesh update |
| Empty wake, empty texture | 0.230 | 0.212 | ms/frame, elapsed wave pass; ranges overlap |
| Empty wake, active texture control | 0.172 | 0.177 | ms/frame, elapsed wave pass; ranges overlap |
| Nebula, 1 stream | 0.0493 | 0.0489 | ms/frame, elapsed integration pass |
| Nebula, 3 streams, spacing 0.055 | 0.1351 | 0.1377 | ms/frame, elapsed integration pass |
| Nebula, 3 streams, spacing 0.19 | 0.0897 | 0.0869 | ms/frame, elapsed integration pass |
| Nebula, 9 streams, spacing 0.055 | 0.1381 | 0.1451 | ms/frame, elapsed integration pass |
| Nebula, 9 streams, spacing 0.19 | 0.0867 | 0.0851 | ms/frame, elapsed integration pass |
| Vertical clipping, centered 1× | 0.1494 | 0.1331 | ms/frame, elapsed wave pass |
| Vertical clipping, staggered 3.5× | 0.0956 | 0.0585 | ms/frame, elapsed wave pass |
| Vertical clipping, staggered 3.5× with wake and strike | 0.1097 | 0.0759 | ms/frame, elapsed wave pass |
| Spline reuse, GPU path, same phase/context | 0.01024 | 0.00344 | ms/pair, elapsed spline stage |
| Spline reuse, GPU path, different phases | 0.01084 | 0.01084 | ms/pair, elapsed spline stage |
| Spline reuse, CPU path, same phase/context | 3.591 | 1.810 | ms/pair, elapsed CPU generation and upload |

For the 3D particle viewport filter, an additional `GL_TIME_ELAPSED` query
surrounded batches of 40 complete particle passes. The query includes any
gaps while the GPU waits for the CPU to submit work, so it is an elapsed GPU
timeline rather than an exclusive hardware utilization counter.

| Particle scenario | GPU query before → after (µs/frame) | Whole pass before → after (µs/frame) | CPU packing before → after (µs/frame) |
|---|---:|---:|---:|
| 30,000, linked test scene at 1× | 42.27 → 12.96 | 83.52 → 133.13 | 4.33 → 100.83 |
| 60,000, linked test scene at 1× | 78.63 → 19.48 | 172.02 → 721.54 | 19.67 → 606.33 |
| 60,000, single output at 0.40× | 93.71 → 88.96 | 189.32 → 633.15 | 19.99 → 468.36 |

The last row resembles the configured particle count and zoom but remains a
synthetic 1280×720 scene, not a measurement of both actual Plasma outputs.
It shows why less submitted GPU work can coexist with more total frame time.

Correctness comparisons on the Radeon matched in the particle culling
(63 images), trails (61), vertical clipping (36), empty-wake (30), mesh
buffers (522 states) and spline (64 R32F readbacks) harnesses. The nebula
comparison had 30 differing RGBA16F channel values across 54 images, with
maximum absolute difference 0.000244141. The cursor benchmark recorded 12
wave pixels with maximum 8-bit channel difference 1 and two pseudo-2D
particle pixels with maximum channel difference 255. The latter requires
investigation before calling that optimization visually equivalent on this
driver. A second run reproduced the same differing pixel counts and showed
overlapping timing ranges for the cursor scenarios. These checks cover only
their listed scenarios.

The old mesh-deduplication and CPU-spline-hash optimizations described in
the historical September section were not isolated in this retest. Their
original before/after renderer harness and matching real-GPU results have
not been reconstructed. The older tables remain historical software or
CPU measurements and must not be interpreted as RX 7800 XT GPU savings.

## System and measured load

- Plasma on two monitors, 4480×1080 virtual surface; Qt 6.11.2.
- AMD Radeon RX 5700 XT, `amdgpu`/RADV (Mesa 26.2.2); Vulkan 1.4 available.
- Preset measured on both monitors: quality 4, 9 flows (3+3+3), 30,000 3D
  particles, 60 FPS and linked global surface.
- Six-second samples were taken in active → fully paused → active order. Pause
  was temporarily applied to both outputs through the wallpaper's D-Bus bridge;
  the KWin script was then reloaded to restore the actual coverage state. No
  user setting was changed.

| Phase | plasmashell graphics engine | plasmashell CPU | Total GPU | RX 5700 XT power |
|---|---:|---:|---:|---:|
| Active A | 232 ms/s | 0.59 core | 34.1% | 41.7 W |
| Paused | 0.006 ms/s | ~0 core | 5.7% | 33.9 W |
| Active B | 212 ms/s | 0.63 core | 26.6% | 41.3 W |

The `drm-engine-gfx` counter comes from the DRM `fdinfo` file for the
`plasmashell` process. Its descriptors share the same client ID and must not be
summed. CPU is calculated from `utime+stime` deltas divided by `CLK_TCK=100`.
GPU utilization and power are seven one-second averages from `amdgpu` counters.
The active/paused comparison attributes most of the difference to the
wallpaper, but `plasmashell` also includes panels and other UI. GPU utilization
and power are whole-GPU values, not XMB-only values. The sample is short and
does not measure stabilized temperature or energy over many hours.

## Work derived from the code

At quality 4 and the current surface, the grid has 1494×256 samples and
762,448 indices for a full flow. Without viewport clipping, nine flows drawn by
two instances would produce about 13.7 million vertex references per frame, or
823 million/s at 60 FPS. This is a comparison limit, not the typical clipped
load. Each instance also recalculates a 1024×128 texture on the CPU and uploads
it every frame: together, 15.7 million texels/s or 60 MiB/s of float data.
These are work estimates, not measured frame times.

## Decision

Do not replace OpenGL with Vulkan immediately. The renderer uses
`QQuickFramebufferObject`, which Qt supports through OpenGL; the migration
would require a new scene-graph node/QRhi path and converted shaders. The Qt
Quick backend is selected by `plasmashell`, not by an individual wallpaper
instance. The current data does not show a saturated GPU and points first to
procedural CPU work and repeated mesh work.

## Reduced overscan work — geometric estimate

The renderer keeps a source four virtual desktops wide for the 0.40× minimum
zoom and edge navigation, but each monitor sends only columns whose projected
interval can enter its viewport. Additional margin starts at 128 screen pixels
and grows with deformation strength; it is rounded to blocks of 16 columns to
avoid uploads for every small movement. Pointer-follow mode uses the same
selection and includes the known translation in the inverse calculation.

Particles and the spline texture are not clipped yet: the current saving
concerns mesh vertices only and is not a measured reduction in GPU time or
power.

With 1494 columns and two outputs of 1920+2560 over a 4480-pixel virtual width,
centered camera and normal interaction, the approximate columns sent per output
are 529+673 at 0.40×, 225+289 at 1× and 81+97 at 3.50×, compared with
1494+1494 without clipping. These are geometric counts, not GPU timings, and
particles are excluded.

## Next optimization order

1. Measure the actual saving from viewport-column selection.
2. Generate/share the spline texture once per global frame or move its dynamic
   calculation to the GPU; measure CPU, GPU and power.
3. Only if driver or draw-call CPU remains a bottleneck, prototype a QRhi
   OpenGL/Vulkan path with identical shaders, FPS and monitor layout. Compare
   CPU frame time, GPU time, FPS percentiles and power at equal visual output.

Reducing spline or mesh resolution is not the first step because it may change
filaments and motion.

## September 17, 2026 — Extreme+ preset and deduplication

Measured configuration: quality 5 (Extreme+, base grid 440×320, extended
resX 2054), 30,000 3D particles, 9 flows, 60 FPS and two linked outputs of
1920+2560 on a 4480×1080 virtual desktop.

1. **Spline** (`src/splinetexture.h`): the static hash component of the
   1024×128 texture is generated once per process; each frame calculates only
   dynamic terms. Bit-level equivalence was verified over 8,519,680 texels by
   `xmb_splineequivalence`; the CPU calculation improved by approximately
   35–36% (about 3.0 ms to 1.95 ms per frame).
2. **Mesh deduplication** (`src/meshgeometry.h`): each grid vertex is stored
   once and indices rebuild the same strips and joins. The
   `xmb_meshgeometry` test verifies 20.9 million identical indexed coordinates.
   Extreme+ VBO per output decreased from 10,483,616 to 5,258,240 bytes
   (−49.8%). Triangles, clipping, perspective and zoom are unchanged.
3. **Post-installation measurement**: after restarting `plasmashell` and loading
   the new libraries, the `plasmashell` GFX engine from DRM `fdinfo` was 12.3%
   stable across three 6–10 second samples. The earlier 35–40% value was total
   GPU usage, including KWin and other applications, and is not directly
   comparable. At the same metric, the reduction in vertices and CPU work is
   included in this value.

## Pointer deformation benchmark

The wave and pseudo-2D particle vertex shaders now skip cursor deformation
when pointer strength is zero or the vertex is outside the influence radius.

The A/B benchmark drew the original and updated GLSL in the same 1280×720
surfaceless EGL context using Mesa llvmpipe with four worker threads.
It measured the wave and particle passes separately with nine ribbons
(268×256 mesh samples per ribbon) and 30,000 pseudo-2D particles.
Each value is the median of nine batches of 16 frames after warm-up.
The benchmark alternated the order of the variants between batches and
waited for rendering to finish at the end of each batch.

| Pass | Cursor | Before (ms/frame) | After (ms/frame) | Change |
|---|---|---:|---:|---:|
| Waves | Strength zero | 124.93 | 117.22 | −6.2% |
| Waves | Outside influence radius | 122.41 | 113.04 | −7.7% |
| Waves | Moving across the scene | 114.91 | 109.89 | −4.4% |
| Pseudo-2D particles | Strength zero | 3.577 | 3.468 | −3.0% |
| Pseudo-2D particles | Outside influence radius | 3.565 | 3.494 | −2.0% |
| Pseudo-2D particles | Moving across the scene | 3.568 | 3.472 | −2.7% |

RGBA8 readbacks matched pixel for pixel in 36 comparisons per pass,
covering both rendering styles, three cursor scenarios, three zoom levels
(0.40×, 1× and 3.50×), and two animation frames. The timings apply to
software rendering of these passes. Physical GPU time and Plasma FPS
remain unmeasured.

## Active trail compaction benchmark

The renderer packs live 3D trail fragments with their emitter seeds before
uploading them and skips the pass for empty frames or zero trail intensity.
The ribbon blend preserves the opacity of the background so invisible trails
can be skipped without affecting the framebuffer's opacity.

The A/B benchmark used the particle shader in a 1280×720 surfaceless EGL
context with four Mesa llvmpipe workers. Motion snapshots came from a
30,000-particle simulation at default trail density. The active sequence
sampled 30 frames with a moving cursor and 2× trail length. Both paths drew
the same snapshots over an opaque background. Times include clearing that
background, CPU packing where applicable, the upload and the draw. Each
value is the median of 11 batches of 120 frames after warm-up, alternating
the two paths and waiting for rendering at the end of each batch.

| Scenario | Before (µs/frame) | After (µs/frame) | Uploaded bytes/frame before → after |
|---|---:|---:|---:|
| No live trails | 163.3 | 2.8 | 75,600 → 0 |
| Live trails | 430.1 | 385.0 | 75,600 → 67,907 |
| Live trails at zero intensity | 429.7 | 0.7 | 75,600 → 0 |

With live trails, the mean draw fell from 2,700 to 1,886 instances per frame
and the median time decreased by 10.5%. All 61 readbacks matched pixel for
pixel. Each compact instance carries its seed, so if more than about 78%
of slots are live the upload can be larger than with the old layout, even
though it draws fewer instances. These are isolated software rendering
measurements. Physical GPU time and Plasma FPS remain unmeasured.

## Mesh index reuse benchmark

The renderer reuses the element buffer when the compact mesh window moves
without changing its column count. The vertex buffer still receives the
coordinates of the new window. A change in mesh dimensions or a return from
an empty visible range rebuilds the indices.

The A/B benchmark ran both versions of the mesh update code in a surfaceless
EGL context with Mesa llvmpipe. It used quality 5, a 4480×1080 virtual desktop
and a 2560×1080 output with a 1920×1080 reference. Times are medians across 11
batches after warm-up, alternating variant order. Each batch repeated its
camera sequence eight times. The timings cover range selection, mesh
generation and buffer uploads, with a finish at the end of each batch.

| Camera sequence | Before (µs/frame) | After (µs/frame) | Index uploads per sequence |
|---|---:|---:|---:|
| 31 shifts at a constant 385 columns | 294.93 | 180.15 | 31 → 0 |
| 240 frames of horizontal pan at 1× | 92.26 | 91.20 | 72 → 70 |
| 240 frames of pan and zoom from 0.55× to 1.85× | 120.64 | 117.82 | 70 → 66 |

Both versions matched the expected vertices, indices and draw counts in 522
frames, including quality changes and empty ranges. The constant-width case
eliminated about 30.5 MB of index uploads per sequence after the initial
upload. The mixed sequences benefited less because most of their visible
range changes also changed the column count. The benchmark excludes shader
execution and presentation, so it does not measure Plasma FPS or physical
GPU load.

## Per-output 3D particle culling benchmark

The renderer filters 3D sprites and active trail quads before uploading their
data for each output. The filter projects the output limits back into the
particle scene and pads them for the largest footprint at the current zoom
and framebuffer scale. Packed sprites keep their original seed, motion and
emitter flag, and the simulation still processes the entire scene.

The A/B benchmark used 18 snapshots per scenario from the same 3D simulation
with a moving cursor and 2× trail length. Both paths drew sprites and trails
with the same shaders in a 1280×720 surfaceless EGL context using Mesa
llvmpipe with four workers. Each time is the median of nine alternating
batches of 40 frames after warm-up, including clearing, packing, uploads,
drawing and a finish at the end of the batch. CPU packing was also timed
separately over nine batches of 120 frames with reused storage.

| Scene | Pass before → after (ms/frame) | CPU packing before → after (µs/frame) | Uploaded data before → after (kB/frame) |
|---|---:|---:|---:|
| Linked outputs at 1×, 30,000 particles, default trail density | 3.425 → 0.480 (−86.0%) | 4 → 106 | 905 → 59 |
| Linked outputs at 1×, 60,000 particles, 2× trail density | 7.358 → 1.647 (−77.6%) | 19 → 612 | 1,941 → 165 |
| Single output at 0.40×, 60,000 particles, 2× trail density | 9.197 → 6.886 (−25.1%) | 19 → 466 | 1,941 → 1,718 |

The linked scenarios used a 960×720 logical output offset from the reference
output in a 2240×920 scene. The single-output scene used the full 1280×720
viewport. All 63 RGBA8 image comparisons matched, including extra checks at
0.40×, 1× and 3.50×. The smaller gain at 0.40× reflects how many more
elements are visible at that zoom. Each uploaded sprite now carries its seed,
so very high visibility can increase sprite upload bytes. These measurements
do not establish the FPS or power gain on a physical GPU under Plasma.

## Empty ribbon wake benchmark

The wave pass now skips the ribbon wake texture upload and shader lookups
when the entire field is zero. Each such frame avoids one 12,336-byte
upload per output that would have used the field. The reaction attenuation
uniform continues to use the particle snapshot even when the wake is empty.

The A/B benchmark used the wave shaders in a 960×540 surfaceless EGL context
with four Mesa llvmpipe workers and nine ribbons of 268×192 samples each.
The benchmark compared the old unconditional upload and sampling against the
empty-field check, including the CPU scan. Each result is the median of seven
batches of eight frames after warm-up, alternating variant order and
waiting for rendering at the end of each batch.

| Wake field | First run before → after (ms/frame) | Repeat before → after (ms/frame) |
|---|---:|---:|
| Empty | 86.74 → 85.15 (−1.8%) | 90.91 → 83.87 (−7.7%) |
| Active | 87.55 → 87.61 | 91.67 → 88.30 |

All 30 RGBA8 comparisons in each run matched, covering both render styles,
three zooms, empty fields with and without reaction attenuation, and
transitions between empty, mixed-sign and negative-only wakes. The active
path performs the same upload and sampling in both variants. Variation in
that control case limits the precision of the measured speedup. Physical
GPU time, power and Plasma FPS remain unmeasured.

## Nebula stream selection benchmark

The nebula shader still computes a candidate mask per ray. Each integration
step now uses a fixed-index conditional for each of the nine supported
streams. A stream outside the mask is skipped, and accumulation keeps the
original order and sample positions. Two prototypes using dynamic candidate
indices produced the same images but ran slower on llvmpipe.

The A/B benchmark used both versions of the integration shader with the same
3D noise and synthetic stream profiles, Mesa llvmpipe with four workers, and
a 960×540 logical scene. It matched the renderer's offscreen scale and
RGBA16F format. Each timing is the median of seven alternating batches of
six frames after warm-up, at maximum nebula detail and 1× zoom.

| Streams | Spacing | Before (ms/frame) | After (ms/frame) | Change |
|---|---:|---:|---:|---:|
| 1 | — | 6.49 | 5.20 | −19.9% |
| 3 | 0.055 | 19.83 | 16.74 | −15.6% |
| 3 | 0.19 | 18.31 | 15.07 | −17.7% |
| 9 | 0.055 | 30.45 | 26.76 | −12.1% |
| 9 | 0.19 | 20.49 | 16.20 | −20.9% |

All 54 RGBA16F readbacks matched exactly, covering both spacings, all three
detail levels, zoom points at 0.40×, 1× and 3.50×, and interaction with the
cursor and sweep. The timings cover the integration pass on software
rendering. Physical GPU time, power and Plasma FPS remain unmeasured.

## Vertical wave mesh clipping benchmark

The wave pass now bounds each ribbon in vertical blocks of 16 strips.
The bounds account for zoom, viewport origin, perspective, cursor
deformation, wakes and strikes. The draw uses the visible interval in
the existing element buffer, preserving the original vertices and strip
winding. Hash flows use a separate glyph path.

The A/B benchmark drew nine 268×192 ribbon meshes with the production wave
shaders in a 960×540 surfaceless EGL context using Mesa llvmpipe with four
workers. Both variants used the same buffers and uniforms. The baseline
drew all rows. Results are medians of seven alternating batches of eight
frames after warm-up, with rendering completed at the end of each batch.

| Scene | Before (ms/frame) | After (ms/frame) | Indices submitted per frame |
|---|---:|---:|---:|
| Centered output, 1× | 49.22 | 45.02 (−8.5%) | 924,804 → 719,292 |
| Staggered output with vertical pan, 3.50× | 23.97 | 13.72 (−42.7%) | 924,804 → 411,024 |
| Staggered output with vertical pan, wake and strike, 3.50× | 26.92 | 15.85 (−41.1%) | 924,804 → 454,062 |

All 36 RGBA8 comparisons were identical, including partial-ribbon draws,
both render styles, two animation frames and zooms of 0.40×, 1× and 3.50×.
The test suite also checks that a partial draw addresses the same triangles
as a standalone subgrid. These timings apply to the wave pass on software
rendering. Physical GPU time, power and Plasma FPS remain unmeasured.

## Spline reuse benchmark

Linked outputs can reuse a finished spline texture when they request the
same shader phase and backend on the same OpenGL context. This uses the same
command stream without a fence. For the CPU backend, linked outputs can also
share the generated texels across contexts. Each separate context still
uploads its own texture. The cache uses exact phase equality and does not
change the animation clock.

The A/B harness updated two textures per frame with the production CPU
generator or GPU shader on Mesa llvmpipe with four workers. It timed only
the spline stage, including any CPU cache lookup or upload, with rendering
completed at the end of each batch. Each result is the median of nine
alternating batches of 20 frame pairs after warm-up. Different context
identities were modeled with distinct cache keys in one surfaceless EGL
context; the harness did not measure cross-context GL scheduling.

| Backend | Requests | Before (ms/pair) | After (ms/pair) |
|---|---|---:|---:|
| CPU | Same phase and context | 3.533 | 1.767 |
| CPU | Different phases | 3.535 | 3.535 |
| CPU | Same phase, different context keys | 3.535 | 1.778 |
| GPU | Same phase and context | 0.345 | 0.150 |
| GPU | Different phases | 0.327 | 0.326 |
| GPU | Same phase, different context keys | 0.342 | 0.338 |

With matching requests in one context, each batch generated 20 textures
instead of 40. All 64 R32F comparisons matched. The harness also checked
phase and context misses, owner expiration and concurrent CPU consumers.
The savings depend on how often Plasma outputs request the same phase in a
compatible context. That rate, physical GPU time and Plasma FPS remain
unmeasured.

## References

- [QQuickFramebufferObject](https://doc.qt.io/qt-6/qquickframebufferobject.html)
- [QRhi](https://doc.qt.io/qt-6/qrhi.html)
- [Qt Quick scene-graph renderer selection](https://doc.qt.io/qt-6/qtquick-visualcanvas-scenegraph-renderer.html)
