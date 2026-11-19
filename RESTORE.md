# Restoring the Flux Build workspace from GitHub

Backed up 19/11/2026 from the chroot before the phone update. Everything needed to keep working is on GitHub;
nothing here is an APK (APKs are built by CI).

## Where everything is
| What | Repo | Branch |
|---|---|---|
| Community line (latest: 1.4.5 12210) | Flux-Egy/GeneralsZH-Android-Port (public fork) | `v1.4.5-community` |
| Personal line (latest: 1.4.5-personal 12211, PC spoof) | Flux-Egy/flux-personal-ci (private) | `v1.4.5-personal` |
| ONA Phase 1 work in progress (paused; based on 12202) | public fork | `wip/ona-phase1` |
| Old community releases | public fork | `archive/v1.3.2-community`, `archive/v1.3.5-community` (+ v1.4.0..v1.4.4-community) |
| Old personal / dev / feature branches, old stashes | private repo | `archive/*` |
| CLAUDE.md, Claude memory notes, test samples, this file | private repo | `workspace/notes` |

All branches are history-less snapshots (the old local history held committed APKs and the PC-compat commit, which
must not go to GitHub). Left out on purpose: apk/, GeneralsOnlineRelease/ (PC install data, not to be hosted), and
any .apk. The APK signing key (android/app/debug.keystore) is in the trees, so new builds still update installed apps.

## Restore (inside proot Ubuntu)
    gh auth login                      # GitHub account Flux-Egy
    mkdir -p /root/GeneralsMerge/source_repo && cd /root/GeneralsMerge/source_repo
    git clone -b v1.4.5-personal https://github.com/Flux-Egy/flux-personal-ci.git GeneralsZH-Crossplay
    git clone -b v1.4.5-community https://github.com/Flux-Egy/GeneralsZH-Android-Port.git GeneralsZH-WB
    cd GeneralsZH-Crossplay && git remote rename origin flux-personal && git remote add flux-origin https://github.com/Flux-Egy/GeneralsZH-Android-Port.git
    cd ../GeneralsZH-WB && git remote rename origin flux-origin && git remote add flux-personal https://github.com/Flux-Egy/flux-personal-ci.git
    git -C ../GeneralsZH-Crossplay fetch flux-personal workspace/notes
    git -C ../GeneralsZH-Crossplay show flux-personal/workspace/notes:CLAUDE.md > CLAUDE.md && cp CLAUDE.md ../GeneralsZH-Crossplay/
    # Claude memory: same folder name as before, so it is found again
    mkdir -p ~/.claude/projects/-root-GeneralsMerge-source-repo-GeneralsZH-Crossplay/memory
    cd ../GeneralsZH-Crossplay && git archive flux-personal/workspace/notes claude-memory | tar -x --strip-components=1 -C ~/.claude/projects/-root-GeneralsMerge-source-repo-GeneralsZH-Crossplay/memory
    git archive flux-personal/workspace/notes samples | tar -x      # test samples back into samples/

Keep the same paths (/root/GeneralsMerge/source_repo/...): CLAUDE.md, the memory notes and the DXVK reference link
(references/fbraz3-dxvk is a submodule: `git submodule update --init references/fbraz3-dxvk` when needed) expect them.

## Working from now on
- Work directly on the cloned branches and push normally: new commits sit on top of the snapshots, so there is no
  more "local history + snapshot" step. Never push to MYSOREZ's repo.
- CI builds on every push to `v*-community` (fork) and `v*-personal` (private); the APK and its .sha256 are the
  run's artifact. Before each push raise versionCode in android/app/build.gradle and the engine build number in
  .github/flux-engine-build (last: community 180, personal 183; it must keep increasing).
- Community and personal are now two clones: move a change across with
  `git fetch flux-origin v1.4.5-community && git cherry-pick <sha>` (or the other way).
- Owner rules, release status and the open work are in CLAUDE.md and claude-memory/*.md (MEMORY.md is the index).
