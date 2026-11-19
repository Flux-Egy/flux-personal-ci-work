---
name: flux-presets-render-rate
description: Owner rule -- launcher graphics presets must never change the render rate / frame limit
metadata:
  type: feedback
---
Graphics presets (Performance/Balanced/Quality) must never write or check the render rate (PREF_RENDER_CHOICE, GXRenderFps, saveRenderChoice). The player sets the FPS cap alone; presets may only recommend (e.g. a grey tip "30 FPS is recommended for Performance mode").

**Why:** owner correction after 12195 (13/11/2026) forced 30/45/60 through presets; the owner wants independent control of the FPS cap.

**How to apply:** when touching presets or auto-configuration ([[flux-v142-status]]), keep render-rate code out; suggest, don't set.
