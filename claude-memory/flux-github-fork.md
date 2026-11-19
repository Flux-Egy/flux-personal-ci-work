---
name: flux-github-fork
description: "Public Flux Build fork Flux-Egy/GeneralsZH-Android-Port (08/11/2026): clean snapshot branches only, never push local history there"
metadata:
  node_type: memory
  type: reference
  originSessionId: 74bebfd6-28da-479b-b52d-c661de73f8a6
  modified: 2026-11-08T12:46:42.835Z
---

The fork https://github.com/Flux-Egy/GeneralsZH-Android-Port was created 08/11/2026 (parent MYSOREZ; `gh` is logged in as Flux-Egy). It is the local remote `flux-origin`.

It holds v1.4.0-community, v1.4.1-community, v1.4.2-community and v1.4.4-community (117801f3, pushed 11/11/2026 from 7a6e83c1 / 12187), each one snapshot commit (no history):
- built in the scratchpad: read-tree of the release commit (9a5c93c1 / 887f989b / 519b589d), `apk/` removed, the new README added;
- author: Flux-Egy noreply.
- No personal or dev branches are on the fork.
- From v1.4.4 on, GeneralsOnlineRelease/ is also excluded (PC GeneralsOnline install data: MSIs, EasyAntiCheat, 339 MB; owner: must not be hosted). Pre-push checks the owner wants: file count, no *.apk, largest file < 10 MB, no parent.
- PENDING (owner, 11/11/2026): remove GeneralsOnlineRelease/ from the older fork branches (v1.4.2-community has it) -- a separate step the owner will approve later; do not touch them before.

CI (16/11/2026, owner moved builds off the phone after it overheated): .github/workflows/build-android.yml now runs build-dual-hz.sh on push to `v*-community` / `v*-personal`, uploads `GeneralsXZH-android-v<ver>-<code>-<Community|Personal>.apk` + .sha256. Snapshots must carry `.github/flux-engine-build` (local `git rev-list --count` of the source commit) -- the workflow refuses < 100.
- v1.4.5-community (ae803bf5, from f52ec11a) pushed to the public fork.
- Personal goes to a PRIVATE repo Flux-Egy/flux-personal-ci (local remote `flux-personal`, owner chose it so the PC spoof stays off public GitHub; free plan = 2000 private Actions min/month). v1.4.5-personal d04c66e3 from 1b90d38d.
- Latest (17/11/2026, 12210/12211 CPU hints + adaptive cap + shroud fix): community snapshot ac73876d (from a530b907, engine build 180, parent ff8abeda), personal 7134636e (from 2efa73b1, engine build 183, parent 542fb13f). Push only after the previous run on that branch finishes (concurrency cancel-in-progress). Recipe: temp GIT_INDEX_FILE read-tree of the source commit, git rm --cached apk GeneralsOnlineRelease, add .github/flux-engine-build (rev-list --count), community also swaps README.md for the scratchpad fork README (personal keeps its own), commit-tree -p <previous snapshot> as Flux-Egy noreply, push <sha>:refs/heads/v1.4.5-community|personal. Empty references/hud must exist in CI (mkdir in workflow); artifact downloads take ~5-10 min each.

**Why:** the local history holds 28 committed APKs (2.6 GB, some over GitHub's 100 MB limit) and b088c07a, the PC-compat handshake commit. GeneralsOnline devs asked for that to stay off.
**How to apply:** never `git push flux-origin` from the local repo. Publish new releases the same way, as a snapshot commit without apk/. Personal branches stay local unless the owner says otherwise. The fork's default branch is still MYSOREZ's main; I offered to switch it. See [[flux-v142-status]].
