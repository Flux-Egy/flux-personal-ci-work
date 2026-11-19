---
name: flux-owner-rules
description: "Standing rules from the Flux Build owner for work in GeneralsZH-Crossplay (phone data safety, installs, pushing, touch code)"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 74bebfd6-28da-479b-b52d-c661de73f8a6
  modified: 2026-11-05T15:16:42.235Z
---

- Never write to the owner's game data on phone storage (/data/media/0, /storage/emulated/0, /sdcard, /storage/self/primary). Read game files read-only; outputs go to the repo's build/ or the scratchpad.
  **Why:** an earlier python one-liner overwrote the owner's INIZH.big (restored from a twin copy).
  **How to apply:** a PreToolUse hook (~/.claude/hooks/pretool_guard.py) asks/denies on such writes; keep it.
- Ask before every `scripts/qa/adb-test.sh install` on the owner's phone; never open screens on the phone while they use another app.
- Never push (origin is MYSOREZ's repo); commit locally on the working branch. Local builds only, no CI.
- TouchInput.cpp stays untouched (hook asks); gesture timing lives in SDL3GameEngine.cpp. Cross-play with PC stays off.
- Every launcher string in all 13 locales, texts updated with the feature (AGENTS.md); run the engine-reviewer / launcher-reviewer agents before a build -- they caught real bugs every round.

Related: [[flux-v139-status]]
