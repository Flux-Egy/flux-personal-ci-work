# Draft message to the Generals Online team (18/12/2026)

Not sent. The owner decides whether, when and by whom it is sent. Placeholders are in [brackets].

---

Hi Ronin and the Generals Online team,

We maintain **Flux**, the native ARM64 Android port of *Command & Conquer: Generals Zero Hour* (`com.generalsx.flux`), which connects to your Generals Online service. Following up on our previous note, we have now completed our client rebase onto your current codebase and would like to align with your team on enabling **Quick Match** cleanly and safely on Android.

## Where our Android client stands right now (verified in code)

- **Simulation & GameLogic parity:** We synced both our Community and Personal branches onto Generals Online `v2026.12.5` (through commit `73569f540`), including `GeneralsMD` deterministic `GameLogic`, `AIPathfind`, `ReplaySimulation`, `Recorder`, `MessageStream`, `WWMath`, `PathUtil`, `GenOnlinePlayableArea`, `GenOnlineQuickPathRule`, `GenOnlineMapArchive` (`map.big`), and the 60 Hz base-frame updates.
- **Account, Sign-In, Network & Menus parity:** We also ported `v2026.12.5` menus/network updates (`GenOnlineLobbyDock`, `GenOnlineFeedbackDialog`, `GenOnlineMyReportsDialog`, `GenOnlineLobbyFilter`, `GenOnlineStartingCash`, `ConnectionManager` fair peer map-transfer scheduling, LAN cross-platform `UnsignedShort` packet strings) as well as the `v2026.12.6` multi-account / QR device-flow sign-in, mirror-discovery fixes (`e52ed3f05` through `490bca174`), and the per-match toggleable `GenOnlineGameplayFixes` (`9763f24a6`, `GF=` option & `service_config.gameplay_fixes`), excluding only desktop-only `bgfx` / `DiscordRPC` / `AdaptiveQuality` changes.
- **Replay determinism:** Prior to this rebase (at `v2026.12.3`, build `20005`), a `12.3` PC replay played on Android matched `975/975` checksum checkpoints (~97,600 frames, 0 mismatches). We also ran a 150-replay stability sweep on that installed `20005` (`12.3` sim) APK across Dec 17-18 Strata `Version 1.04` matches (`145` non-mod matches + `5` custom-rule maps filtered in follow-up audit): `0/150` crashed (`crash_file_updated=false` on all 150), `1` matched (`2/2`), `12` hit the `360s` missing-map abort timeout (fixed in `GameLogic.cpp`/`GXReplayCheck`), and `137` (`133` non-mod) diverged against `12.3` (`75` frame-100 mismatches traced 100% to random color slot-count `12` vs `8` fixed in `12.5`, and mid-game divergences traced to `12.5`/`12.6` timing & repath updates now synced and ready for CI verification).

## What we need from the GO team for Android Quick Match

Note: We are specifically asking about **Quick Match** (ranked or dedicated unranked queue) — we are not asking for Quick Join in custom lobbies.

1. **Android Integrity / Attestation Provider (`android_attest`):**
   Easy Anti-Cheat (`EAC`) does not ship for Android (`lobby.easy_anticheat_unavailable`). Rather than ever spoofing EAC or skipping integrity checks, we can contribute (via a PR for your team to review and own, or implement against a spec you publish) an Android attestation check using **Android Key Attestation (hardware-backed keystore certificate chain)** and optionally **Google Play Integrity API**, verified **server-side** through your service / linked-account validation before queuing Quick Match.
2. **Dedicated Android Quick Match Playlist (optional fallback):**
   If you prefer keeping Android separate from the main 1v1 ranked PC ladder, could you expose an Android-enabled Quick Match playlist using your integrated anti-cheat + server attestation (separate queue and/or unranked)?
3. **Android OAuth Client ID & Build Policy:**
   Could you issue a dedicated OAuth client ID for the Android port with server-side version/build-hash allow-listing and minimum-version enforcement, so your backend can audit or disable Android builds independently without impacting PC players?
4. **Live Playlist Discovery & Tournament Policy:**
   - Which Quick Match playlists are currently live (since `/v1/playlists` requires an authenticated session)?
   - What server/attestation guarantees would you require if a community tournament lets Android players compete alongside PC players?

## Our hard commitments

- **No spoofing / no bypassing:** Our public Community release does **not** report itself as a PC build, does **not** declare EAC when EAC is absent, and leaves all executable / `ini_crc` / anti-cheat gates enforced. (We enforce our own distinct `ini_crc` salt on public Community APK builds.)
- **[Include only after owner confirms]:** Our internal developer build currently uses a test flag (`GoPcBuild`) purely for private deterministic testing against PC `v2026.12.5` rooms; we would like to retire that completely once an official Android client ID and attestation flow exist.

We are happy to share replay test logs, full source diffs, and a draft architecture/PR for the `android_attest` verification hook whenever you are ready.

Thanks for all your work on Generals Online,
[Name / handle chosen by owner]
