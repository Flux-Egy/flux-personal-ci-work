---
name: flux-v141-status
description: "v1.4.1-community state after round 4 (08/11/2026): black bars shelved to v1.5.0, zoom/resolution/UI fixes awaiting owner test"
metadata:
  node_type: memory
  type: project
  originSessionId: 74bebfd6-28da-479b-b52d-c661de73f8a6
  modified: 2026-11-07T08:58:03.398Z
---

v1.4.1-community (worktree ../GeneralsZH-WB, commit 891984ca, versionCode 12156) was delivered 08/11/2026 after an autonomous night run.
- The owner confirmed that the new-map black screen fix (round 3) works.
- The owner decided to shelve the black-bars / Windowed display mode for v1.5.0. The code stays dormant behind GX_DISPLAY_MODE=keep and HotkeyOverlayView BARS_ENABLED.
- Awaiting the owner's test: the zoom-out terrain patches (draw area now follows the footprint, plus the GXExtremeZoom switch), the HUD with a custom resolution (no root cause found in code; ask for a screenshot plus a log with logging on), and the in-game Options resolution sync.

**Why:** the next session needs to know which fixes are unverified on the device.
**How to apply:** start from the owner's feedback on these three points; the device logs must come from a run with logging enabled (the community app had logging off). See [[flux-owner-rules]].

Round 5 (commit 887f989b, versionCode 12157): the real cause of every resolution complaint was SDL3GameEngine::applyWindowResolution resetting the game to the window size on Android's start-up size event (since v1.2.7). The "HUD overlap" was the touch key row over the game menus, now hidden there. The black bars stay shelved, but on v1.5.0 they must be retested, since earlier tests ran at native resolution.
