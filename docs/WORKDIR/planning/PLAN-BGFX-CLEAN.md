# PLAN: bgfx renderer, clean stepwise completion

Branch: `muse/bgfx-clean` (from `antigravity/v2.0-bgfx-exp` at `c5ef926`, 2026-12-26)
Owner decision 2026-12-26: separate branch, step by step, complete and clean over fast.

## Where things stand (verified 2026-12-26)

- The bgfx backend was imported 2026-12-25 (`91f8c1e`) from a GeneralsOnline
  go-client snapshot (`9fe29ffd8`): backend, shaders, `cmake/bgfx.cmake`,
  patches, `GgcRuntimeFlags`. The public default branch of
  `GeneralsOnlineDevelopmentTeam/GameClient` has no bgfx; the same backend and
  the same pin exist in `DoMiNaToRuk2/ZeroHourRemastered-Engine` (a fork of the
  Generals Online client 2026.12.5).
- Library: `bkaradzic/bgfx` + `bx` + `bimg` via `bkaradzic/bgfx.cmake` pinned
  at `c480227693fccc749c36994d175bace20ba2fce2`, with two upstream patches
  (stencil write mask, Metal uniform buffer) and one local Android patch
  (Vulkan surface guard for `VK_SUBOPTIMAL_KHR`).
- Generals Reforged (`olcayseygan/CnCGeneralsZH-Reforged`) does **not** use
  bgfx: Direct3D 11 on Windows, Metal through SDL3 on macOS, Vulkan through
  SDL3 on Linux. Nothing to port from it at the library level; its measured
  approach (draw-batch reduction, logic thread, prebuilt shaders, before/after
  numbers for every change) is the model to copy.
- Since the import, work was a fix race with **no recorded performance
  numbers**. The tip commit bundles four performance changes at once
  (renderThread, 0.8x 3D scale, shadowMap default off, 60 Hz sim), so none of
  them can be credited or blamed individually.
- The imported instrumentation (`BGFX_PERF` log, frame-timing CSV, per-view
  submit counters) is diagnostic-tier: it resolves as unset unless the build
  defines `GGC_DIAGNOSTIC_TOOLS`, and the Android bgfx workflow did not. The
  shipped experimental APKs therefore could not report their own performance.
  Step 1 fixes that for this branch's CI builds.

## Rules for this branch

1. One measurable change per step. No bundled performance variables.
2. Every performance claim needs a before/after number on the same scene,
   same device, same settings. No number, no merge.
3. Correctness gate before performance work: visual parity checklist against
   the DXVK build, surface lifecycle, replay checksum unchanged.
4. Diary entry per step (`docs/DEV_BLOG/2026-12-DIARY.md`).
5. Pushes only for builds ready to measure; each push spends CI budget.
6. Player-facing defaults (presets, scale, shadow defaults) are owner
   decisions, proposed with numbers first.

## Phase 0 — baseline (in progress)

- [x] Freeze point: `c5ef926` / experimental build 29023 stays untouched on
      `antigravity/v2.0-bgfx-exp`.
- [x] CI for this branch compiles diagnostic tools in
      (`GGC_DIAGNOSTIC_TOOLS=ON`) so `BGFX_PERF` can run on device.
- [x] `scripts/qa/bgfx_perf_summary.py` summarises `BGFX_PERF` log lines
      into a table (fps, cpu ms, draws, uploads, transient buffers).
- [x] Diagnostic flags reachable on Android without environment variables:
      `bgfx_perf.txt` in the game data folder, one `GGC_*` KEY=VALUE per
      line; an empty file enables the default bundle (BGFX_PERF windows +
      frame-timing CSV). Same opt-in marker UX as `dxvk_hud.txt`.
- [x] `BGFX_PERF` windows now also report gpu ms, wait-submit/wait-render,
      frame p95/worst, hitch counts over 25/50 ms, skipped draws and
      submits, so lag spikes are visible instead of averaged away.
- Owner decision 2026-12-27: no translation layers; stay on bgfx/Vulkan
  and make that path as fast as possible. The DXVK/native-GLES comparison
  is therefore reference only, not a candidate direction.
- [ ] Fixed measurement scene (replay/save + camera + settings) measured on
      the owner's REDMI Turbo 4 Pro (Snapdragon 8s Gen 4, Adreno 825):
      DXVK vs native GLES vs bgfx, same conditions, 10-minute thermal run.
- Exit: one documented baseline table.

## Phase 1 — upstream audit

- [ ] Diff imported files against the go-client source at `9fe29ffd8`;
      classify every local divergence as upstream-fix-to-cherry-pick,
      Android-specific, or accidental.
- [ ] Record the divergence list here with a decision per item.
- Exit: divergence list with decisions; no mystery local edits.

## Phase 2 — correctness gate

- [ ] Visual parity vs DXVK: terrain, water, shadows (stencil + shadow map),
      shroud, particles, UI/fonts, sorted alpha, grayscale, resize/rotate,
      background/foreground surface lifecycle.
- [ ] Replay checksum identical with bgfx rendering.
- Exit: checklist green or every difference documented as intended.

## Phase 3 — measured performance fixes, one at a time

Order decided by the Phase 0 numbers, not by guesswork. Candidates already
identified in code:

- Full-screen pass chain on a tile-based mobile GPU: scene framebuffer +
  composite always; readable depth, smudge copy, bloom, SSAO when enabled.
  Direct-to-backbuffer fast path when no post effect needs the scene target.
- CPU submission: small draws, per-node sorted state capture, uniform and
  texture-bind traffic (counters exist: draws, textureBinds,
  uniformCommands, transient allocations, waitSubmit/waitRender).
- Per-frame texture uploads/copies and CPU format conversion
  (uploads counter; shroud CPU buffer).
- Vulkan vs GLES (`essl`) A/B on the owner's Adreno device; the workflow
  already supports both renderers.
- 60 Hz simulation vs render rate: measure separately; do not let a doubled
  logic rate mask or cause render cost.
- Frame pacing: vsync, render thread, queue depth; judge by p95/p99 frame
  time, not average fps.
- Presets (Performance / Balanced / Quality) replacing scattered defaults,
  proposed to the owner with numbers.

## Phase 4 — packaging decision

- [ ] Owner decision: keep bgfx as the side-by-side experimental package
      (`com.generalsx.flux.bgfx`) or offer it as a renderer option in the
      main build next to DXVK.

## Native alternative to bgfx — assessment (owner asked 2026-12-26)

Options if bgfx itself turns out to be the ceiling:

1. **SDL3 GPU API** — the strongest alternative. SDL3 is already the platform
   layer; its GPU API is a modern explicit API over Vulkan (Android/Linux),
   Metal (macOS/iOS) and Direct3D 12 (Windows), with shaders cross-compiled
   offline via SDL_shadercross (SPIR-V/MSL/DXIL). Generals Reforged proves
   this engine family runs well on SDL3 GPU (Vulkan/Metal). Cost: a new
   backend behind the existing `Renderer` abstraction, explicit pipelines and
   upload management, a younger API than bgfx. No GLES fallback for old
   devices.
2. **Native Vulkan** — maximum control, maximum cost: memory, barriers,
   pipeline cache, swapchain and driver quirks all become ours, Android-only
   unless repeated per platform. Not justified while bgfx/SDL GPU exist.
3. **The existing native GLES backend** — this fork already has one
   (D3D8-to-GLES, with its own perf counters and hard-won lessons in
   `docs/WORKDIR/lessons/LESSON-gles-*.md`). It is the real native
   alternative already in the tree: no new library, Android-proven, but a
   translation layer over the legacy D3D8 call stream rather than a modern
   explicit renderer, and GLES-only. Phase 0 must therefore measure three
   backends on the same scene: DXVK, native GLES, bgfx. If native GLES wins
   on the owner's device, the honest recommendation is to invest there and
   keep bgfx experimental.
4. **Filament / ANGLE** — wrong shape: Filament is a scene engine, WW3D2 is
   immediate-mode; ANGLE is another translation layer, not native.
5. **Stay on DXVK** — the current stable baseline; bgfx only earns its place
   by beating it in Phase 0/3 numbers.

Recommendation: **stay on bgfx now**. The backend is already imported,
upstream-maintained, and instrumented; switching libraries before measuring
would repeat the last two days at larger scale. Keep the `Renderer`
abstraction clean so the backend stays replaceable, and spike SDL3 GPU only
if Phase 0/3 profiling proves bgfx submission overhead or its Vulkan path is
the dominant cost on the owner's device.
