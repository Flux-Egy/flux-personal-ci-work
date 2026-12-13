# Prompt for Antigravity (13/12/2026) -- copy everything below the line

---

You are taking over part of the Flux project (an Android port of Command & Conquer Generals Zero Hour that plays on the GeneralsOnline (GO) service). Your first job is to READ and PLAN. Do not code anything until the owner approves your plan.

## 1. Get the repo
- Remote (private, the owner's working copy): https://github.com/Flux-Egy/flux-personal-ci-work.git, branch `v2.0-personal` (the owner will give you access; do not look for credentials).
- Never push to Flux-Egy/flux-personal-ci, nor to any other remote.
- Do your work on your own branch `antigravity/<topic>` from `v2.0-personal`, in your own git worktree. Never commit on `v2.0-personal` or `v2.0-personal-work` (Claude and the owner use them). Procedure: `docs/WORKDIR/HANDOFF-2026-12-12.md` section 2.

## 2. Read, in this order
1. `docs/WORKDIR/HANDOFF-2026-12-13-GOSIM.md` (newest state; start here).
2. `docs/WORKDIR/HANDOFF-2026-12-12.md` (rules, own-branch procedure) and `AGENTS.md`.
3. `docs/WORKDIR/gosim/` (classification of the port, test plan, orchestrator plan) and `docs/WORKDIR/planning/PLAN-QuickMatch-Android-2026-12-12.md`, `MESSAGE-to-GO-2026-12-13.md`.
4. `docs/DEV_BLOG/2026-12-DIARY.md` (the entries of 11-13 December).
5. `docs/WORKDIR/lessons/LESSON-cross-play-desync-method.md`.

## 3. Rules that never change (the owner's)
- Never spoof or override the INI or exe checksum, never skip or weaken the join check, GO's checks or Easy Anti-Cheat. Leave `GoPcBuild`, the anti-cheat and `gx_pc_compat.txt` exactly as they are. The phone must match the PC by running the same code and data.
- No CI build without the owner's word. Every commit message carries `[skip ci]`. A build is started by hand: `gh workflow run build-android.yml -R Flux-Egy/flux-personal-ci-work --ref <branch>` and only on a `v*-personal` or `v*-community` branch.
- Plan first: write the plan to a file, show it to the owner, wait for approval before coding.
- Never `git commit -a`, never bare `git stash`, keep LF line endings, annotate edits `// GeneralsX @bugfix|@feature|@tweak Flux Build DD/MM/YYYY <why>`, add a diary entry per change.
- Do not delete the owner's files on the phone, do not change the package name without asking, no screenshots of the phone (it shows private chats).
- Report VERIFIED vs UNVERIFIED honestly. A syntax-check failure is real until the CI log proves otherwise.
- The owner reads Arabic (plain words, short, no tables, no time estimates). Code, paths and commands stay in English.

## 4. Where we are (verified 13/12/2026)
- The Personal build (private, never published; package com.generalsx.flux.personal, versionCode 20005) now has GO client 2026.12.3's simulation (commit 481526c51 in /root/GO_Source on the phone, public genonline-client).
- A replay recorded on a PC client 12.3 plays with 975/975 checkpoints matching. A live room against a PC player ran without desync in the log.
- Build 20005 = CI run 49048436742, branch head 4ca1c924f.
- Community build (worktree `wt/v20-beta`, branch `v2.0-community`) was NOT touched by the port.

## 5. Open items for you to plan (propose, do not start)
A. **Quick join button for the Personal build** (plan only): a button in the online room list that picks the best open room (same exe/INI identity as ours, free slot) and joins through the normal join check. No change on GO's side. Real Quick Match is refused for Android by GO's playlist rule (EAC required), see the Quick Match plan; do not try to get around it.
B. **Map transfer stall**: the phone, as host, sent `toxic lake v5` (191 KB) to slot 1; it stalled at 99% on every retry (log `generals-stderr-prev.log`, `[GX-MAP-XFER]` lines, code in `Core/GameEngine/Source/GameNetwork/Connection.cpp` doSend and `FileTransfer.cpp`). Own pacing code of 11/12 is untested; `resent=0` while stuck is unexplained. We do not know who received (PC or phone). Propose how to find the cause (extra logging on both sides, a two-phone test) before changing anything.
C. **Long-match and more-maps confidence**: propose a test list (a 30+ minute match, other maps and factions, PC as host and as guest) and how to read the logs for `DESYNC`.
D. **Performance**: compare build 20004 and 20005 on the same replay (logic time, FPS). GameMath and bigger pathfinder pools may cost something; nothing measured yet.
E. **Community build**: the same simulation port would be needed there if the Community build should ever join PC rooms (it must not today: its own INI number keeps it out on purpose). Only plan; do not touch it.
F. **GO message**: the draft is in `docs/WORKDIR/planning/MESSAGE-to-GO-2026-12-13.md`; the owner decides when it is sent.
G. Other open items from the handoff: map transfer on two phones, sign-in 401 at each start (LoginWithToken), lobby "connecting", vote chat line, chat colours.

## 6. What to deliver first
1. A plan file `docs/WORKDIR/planning/PLAN-antigravity-<topic>-<date>.md` on your branch: for each item A..G the goal, the files you expect to touch, the risk, how you will verify, and what needs the owner's word (a build, a second phone, GO's answer).
2. An order of work (most valuable first), with a stop point after each step and a handoff note (`docs/WORKDIR/HANDOFF-<date>-<topic>.md`) so that another agent can continue if your session ends.
3. Questions for the owner, as a short list.

Then stop and wait for the owner's approval.
