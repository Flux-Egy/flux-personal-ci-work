---
name: flux-phase4-decisions
description: Owner's design choices (06/11/2026) for the Phase 4 backlog: touch tooltips via an Info toggle, thermal tier limits large lobbies only
metadata:
  type: project
---

Owner's Phase 4 backlog (06/11/2026), in order: touch tooltips, floating HUD (FPS / CPU temp / battery, hideable), thermal stability tier, one-time "What's New" screen with images, Pioneers & Credits (MYSOREZ, fbraz3, fighter19, ...). Then Phase 5: research only (native SFX .exe mod extraction, GenPatcher-like INI patching) -- no code.

Decisions:
- Touch tooltips: an "i" Info toggle on the HUD; while on, a tap on a unit/supply pile shows its card (name, army, health / supply amount) instead of selecting. Hold/Force Select (160 ms) and drags unchanged. TouchInput.cpp stays untouched -- route through the existing gesture code.
- Thermal tier: restricts large (6/8-player) lobbies only, like the Performance Guard's 4-player limit. Never touches PC cross-play (that is OFF by policy).
- Sysfs/thermal reads must stay off the game thread (a sysfs read on the engine thread once caused periodic hitches).

Related: [[flux-v139-status]], [[flux-owner-rules]]
