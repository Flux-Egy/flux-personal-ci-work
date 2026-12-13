# Quick Match for Flux Android: research and ranked plan (12/12/2026)

Read-only investigation. Nothing in the repo was edited, committed, pushed or built. GO's server source was shallow-cloned read-only
into this scratchpad (`gosrv/repo`, community-outpost/genonline-server, commit ecbbad58, 11/12/2026, AGPL-3.0) so that server behaviour
could be read rather than guessed. Paths `srv:` refer to that clone. Paths `wt:` refer to `/root/GeneralsMerge/wt/v20-work`.

Main track (owner's correction): make Flux Android an APPROVED, protected client for Quick Match by real, server-verifiable Android
attestation, never by claiming EAC. Flux's own server is the fallback and uses the same attestation.

## 1. What is verified

### 1.1 Why Quick Match is refused today (VERIFIED: server source and device log)
- Device log (`/data/data/com.generalsx.flux.personal|community/files/genonline/logs/genonline_zerohour.log`):
  `[Realtime] JoinQueue failed: lobby.easy_anticheat_unavailable` on 10/12 09:35 and 11/12 20:18. Both logs also show `[Plugin] No plugin configured`.
- Server: `srv:GenOnlineService/Realtime/RealtimeHub.Lobby.cs:815-833`. JoinQueue reads the session's registered build and calls
  `LobbyAnticheat.QueueRefusal(build.AnticheatID, playlist.RequireEasyAnticheat, ...)`.
- `srv:GenOnlineService/Realtime/Lobby/GameBuild.cs:38-55`. The queue refuses with `lobby.easy_anticheat_unavailable` only when the
  **playlist** has `RequireEasyAnticheat` and the build is not `EASY_ANTICHEAT` (9481). A build with `GO_INTEGRATED_AC` (0), which is
  what Flux sends, is admitted to every playlist that does not require EAC.
- EAC is a per-playlist flag, not a rule for all of Quick Match. `srv:.../Migrations/Postgres/20261208225601_PlaylistEasyAnticheat.cs`
  added `require_easy_anticheat` on 08/12/2026 and set it only on playlist 0 ("1v1 (Random Armies)"). In the seed
  (`srv:GenOnlineService/Playlists/PlaylistSeed.cs:28,71,72`), playlist 1 "6-8P FFA" does not require EAC. Playlists can be edited by
  admins (`srv:Playlists/PlaylistsController.cs`), so the **live** settings cannot be seen: `GET /api/v1/matchmaking/playlists`
  returns 401 without sign-in. GUESS: live still matches the seed.
- Matchmaking puts players together only when the build is the same (`srv:GenOnlineService/MatchmakingManager.cs:432 SameBuild`,
  `:795`). GameBuild = game, exe CRC, INI CRC and anticheat id (`GameBuild.cs:25`). So a Community build with its own INI number
  (`gxIniCrcSalt`) can only be matched with the same Community build, which means Android with Android, by design.
  The Personal build presents the PC's exe and INI numbers, so in a queue without EAC it could be matched with PC players.
  GO asked in October that Android stay out of PC matches, so **do not use Quick Match on the Personal build.**

### 1.2 What our client sends (VERIFIED: client source)
- Session registration: `wt:Core/GameEngine/Source/GameNetwork/GenOnline/GenOnlineAuth.cpp:624-660` sends
  `POST /api/v1/auth/session` with `exe_crc`, `ini_crc`, `anticheat_id` (`:632`, from `GenOnlinePluginHost::GetAnticheatIdentifier()`),
  `data_archives`, machine ids. The wire struct is at `wt:.../Realtime/RealtimeSignIn.h:511-533`.
- The id is 0 = GO integrated anti-cheat (`wt:.../AntiCheat/GenOnlineAntiCheat.h:30`, `GenOnlineAnticheatKind.cpp:15-24`).
  The enum is NONE -1, GO_INTEGRATED_AC 0, EASY_ANTICHEAT 9481 (`srv:LobbyManager.cs:2731-2736`).
- Join Quick Match: `wt:.../GenOnline/GenOnlineMatchmakingInterface.cpp:72-111`. The hub method `JoinQueue` carries only
  `playlist_id` and `map_indexes` (`wt:.../Realtime/RealtimeMessages.h:1204-1217`). The build and anticheat come from the session
  (comment at `:75`).
- The server takes `anticheat_id` from the client as declared, with no proof (`srv:Identity/AuthSessionController.cs:94,124`). What EAC
  actually enforces is the EOS anti-cheat layer between players plus EAC reports (`srv:Realtime/EacReports.cs`). This is why declaring
  9481 without real EAC would be spoofing (forbidden), and why any Android path has to be **proof-based on the server**, not a claimed number.
- Linked-account hook that already exists, client side: `GenOnlinePluginHost::LinkedAccount::SignIn` (`wt:.../Provider/GenOnlinePluginHost.cpp:1011-1036`)
  -> `RequestSignInToken` (`GenOnlineAuth.cpp:108`, `POST /api/v1/me/linked_accounts/{provider}/sign_in_token`, a short-lived token minted by the server)
  -> plugin `GetIdentityProof` (`wt:GenOnline/thirdparty/genonline-plugin-sdk/include/GenOnlinePluginApi.h:195-246`, "opaque proof the GO service verifies")
  -> `SendMiddlewareToken` (`GenOnlineAuth.cpp:125`, `PUT /api/v1/me/linked_accounts/{provider}` with `{proof}`). The call is made after every successful sign-in (`GenOnlineAuth.cpp:247`).
- The same hook on the server: `srv:Rest/MeController.cs:133,158` and `srv:Rest/LinkedAccounts.cs:25-32`. An `ILinkedAccountProvider`
  has `Name`, `IssueSignInToken`, `LinkAsync(userID, sessionType, proof)`. Today only `"eos"` exists (`srv:Rest/EosLink.cs:34`).
  **That is the natural, existing place to add an Android attestation provider.**
- Plugins load only as a GO-signed Windows `.dll` (`GenOnlinePluginHost.cpp:683`, signature check after it). Android needs a provider
  built into the engine, like the built-in anti-cheat (`LoadBuiltInAnticheat`, `GenOnlinePluginHost.cpp:465`).
- Quick Match UI: it is not gated on Android. The Welcome button opens `GenOnlineQuickMatchMenu.wnd` (`wt:.../GenOnlineWelcomeMenu.cpp:853-863`).
  The client playlist struct does not read the server's `require_easy_anticheat` (client `RealtimeMessages.h:674-699`, server
  `srv:Realtime/RealtimeMessages.cs:253-266`), so the menu cannot dim the EAC playlist.
- Each OAuth client has its own policy on the server: `srv:Identity/ClientRegistry.cs:128-135` (Kind, Game, FirstParty, Enabled,
  MinVersion, accepted builds). Flux signs in with GO's own client id `genonline_zerohour` (memory note), so today GO cannot set a
  separate policy for Android.

### 1.3 Blocker for any attestation (VERIFIED)
- `wt:android/app/build.gradle:18-27,117-126`: release APKs are signed with `android/app/debug.keystore`, which is in git, with password
  `android`. The CI workflow adds no other signing. Anyone can re-sign a modified APK with the same certificate, so "genuine Flux APK"
  cannot be proven until Flux has a private release key, kept only as a CI secret.
  Changing the key means users must uninstall and reinstall once (Android refuses an update signed by a different key). Keep the
  personal and debug builds on separate keys that the server does not accept.

## 2. Main track (a): Android as an approved, protected client

### 2.1 EAC / EOS Anti-Cheat on Android
- Official Epic documentation could not be read: dev.epicgames.com returned an empty page, easy.ac returned 403, the EOS FAQ needs a login.
  Epic's public news covers EAC on Windows, Linux, Mac, Steam Deck and Windows on Arm. **No official source found that says EAC protects Android clients.**
- From the earlier session's note (11/12, read from the EOS SDK headers; not re-read today): the SDK has `EOS_ACCCP_Android`, but an
  Android client can only register as `EOS_ACCCT_UnprotectedClient`. Third-party EOS docs (Redpoint) list "Desktop/Mobile Unprotected"
  as a category and say desktop and mobile cannot be "trusted platforms" because they cannot protect private keys. Only consoles can.
- GO's server enforces EAC by the 9481 build id plus the EAC layer between players. An Android client registered as unprotected would
  still be "not EAC". Claiming 9481 would be spoofing. **Verdict: real EAC on Android is not available. Porting genonline-eos-plugin to
  Android gives an unprotected client at best: real identity and reports, but no protection.** Ronin's "run EAC native" needs a
  clarifying question; it cannot mean Android EAC protection unless Epic offers something unpublished. Ask Epic or GO whether such a thing exists.
- Nearest honest route: platform attestation from the OS (below) as a separate, declared anti-cheat kind that GO's server verifies.

### 2.2 Android attestation pieces
1. **Play Integrity API** (official docs read: developer.android.com/google/play/integrity/setup and /verdicts).
   - Protects: `deviceIntegrity` (MEETS_DEVICE_INTEGRITY = genuine, certified device. On Android 13+ this has hardware-backed proof of a
     locked bootloader and a certified OS. Empty = rooted, hooked or an emulator). Optional labels MEETS_STRONG_INTEGRITY and BASIC.
     `requestDetails` binds the token to a server nonce or requestHash, which stops replay. `appIntegrity` gives the package name and the
     **signing certificate SHA-256**. Optional: app access risk (capture, overlay, control apps), Play Protect verdict, and recent activity
     (token farming).
   - Does not protect: Flux is sideloaded, so `appRecognitionVerdict` = UNRECOGNIZED_VERSION and `accountDetails` = UNLICENSED.
     PLAY_RECOGNIZED and LICENSED need a Play Store listing, which `build.gradle` rules out. The server must instead check the package
     name and the certificate digest itself. The optional verdicts and quota increases need the Cloud project linked in the Play Console,
     which needs a Play app. Unlinked projects get only the defaults and 10,000 requests a day. Devices without Google Play services
     (Huawei and others) get no verdict. Memory editing, data-file mods and maphacks on a device that passes are not seen.
   - Verification: the token is decrypted by Google (`decodeIntegrityToken`) **with credentials of the Cloud project that owns it**, which
     would be Flux's project. So either Flux gives GO a service account with decode-only access, or Flux runs a small verifier that GO
     calls. GO decides which.
2. **Android Key Attestation** (official docs read: developer.android.com/privacy-and-security/security-key-attestation).
   - Generate a key in the hardware keystore with `setAttestationChallenge(serverNonce)` and send the certificate chain. The server
     verifies it against Google's attestation roots (`android.googleapis.com/attestation/root`) and the revocation list
     (`android.googleapis.com/attestation/status`). The Kotlin library is `github.com/android/keyattestation`.
   - Protects: verified boot state and bootloader lock (RootOfTrust), OS patch level, `attestationApplicationId` (package plus signing
     certificate digests; field names from AOSP docs, not re-read today), and the challenge, which stops replay.
     **No Google account, no Play listing, no Flux secret is needed. GO can verify it alone.** This is the best fit for a sideloaded app.
   - Does not protect: devices without hardware attestation or with a non-Google root are "unknown" (fall back or refuse). Keybox-leak
     spoofing on rooted devices is fought with revocations. Nothing is said about game memory.
3. **APK signature / self-checks in the client** (checksum of `lib*.so`, signature check, root, emulator and Frida or Xposed heuristics).
   These run on the device, so a patched client can turn them off. They are only signals (the same category as GO's integrated
   anti-cheat), never proof. Report them inside the proof; never let the client decide alone.
4. **What already exists and stays:** exe and INI CRC with the build-partitioned queue, `data_archives` and content hashes at session
   registration (`srv:AuthSessionController.cs:40,130`), GO integrated anti-cheat reports, screenshots, stats and replays (memory: owner
   05/12). In lockstep every peer simulates everything, so state-changing cheats desync. The main real risk left is maphack and
   information cheats, which attestation reduces (no root, no hooks, no repack) but does not remove.

### 2.3 How it would plug into GO's existing flow (proposal for GO to decide)
- Server (GO's code, AGPL, Flux could offer a PR for GO to review and own):
  - New `ILinkedAccountProvider` named, for example, `android_attest`. `IssueSignInToken` returns a random nonce (an existing
    short-lived token). `LinkAsync(proof)` verifies a Key Attestation chain (challenge == nonce, Google root, not revoked, verified boot,
    locked, package + **Flux private release certificate digest** on an allow list, patch level floor) and, when present, a Play Integrity
    token (requestHash == SHA-256(nonce), MEETS_DEVICE_INTEGRITY, certificate digest, freshness). On success it marks **this session**
    as "Android attested until T". The server never trusts a number the client declares.
  - A new anti-cheat kind assigned by GO (for example `ANDROID_ATTESTED`, number chosen by GO) that the **server** sets on the session
    after verification. Alternatively, a playlist flag `require_android_attestation` / an allowed-kinds list. `LobbyAnticheat.Admits`
    and `QueueRefusal` gain the rule "an Android-attested build only meets Android-attested builds". EAC playlists stay EAC-only.
  - Its own OAuth client id for Flux Android (ClientRegistry: Kind, Game, MinVersion, accepted builds), so GO can disable it, raise the
    minimum version, or allow-list builds without touching PC.
- Client (Flux):
  - Java: `PlayIntegrity` standard request (`com.google.android.play:integrity`, version 1.6.0 per the setup page) and a KeyStore
    attestation key, called by JNI from a new built-in linked-account provider in `GenOnlinePluginHost` (Android only, provider
    `android_attest`). It returns the proof JSON `{key_chain:[...], integrity_token, app_version, signals:{...}}` through `GetIdentityProof`.
  - Re-attest before `JoinQueue` (`GenOnlineMatchmakingInterface.cpp:72`) if the server says it has expired (new error code from GO).
  - Read `require_easy_anticheat` (and any new flag) into the client `Playlist` (`RealtimeMessages.h:674`) and the menu, so that EAC
    playlists show as unavailable on Android instead of failing.
  - Prerequisite: a private release signing key and a new package or one reinstall; separate keys for personal and debug.
- Unchanged: `RegisterSession` fields, `anticheat_id` stays 0 until GO itself assigns a kind, exe and INI CRC, the join check,
  `GoPcBuild`, the EAC lobbies (still out of reach), and lockstep netcode.

### 2.4 What to ask GO (Ronin)
1. "Is there any EAC client protection for Android? If not, will you accept OS attestation as a separate anti-cheat kind for an
   Android-only pool?"
2. Their preference: we send a PR adding an `android_attest` linked-account provider, a new anticheat kind and a playlist rule
   (they review and own it), or they write it themselves from our spec.
3. Their own OAuth client id for Flux Android, plus a build allow list and min_version for it.
4. Play Integrity decoding: a decode-only service account from Flux's Cloud project, or Key Attestation only (no Google credentials needed).
5. Which playlists to open: one Android-only 1v1 with the attested kind. Separate leaderboard or none.
6. What to give them: the protocol spec above, the release certificate SHA-256, the open-source client code of the provider, test
   accounts, desync and replay uploads, and a kill switch (signed setting + their client toggle).

## 3. Other options, ranked after (a)

**(d) Stopgap available now, Flux alone, by GO's own server rules:** queue the **Community** build in a playlist that does not
require EAC (seed: "6-8P FFA"). The server admits integrated anti-cheat there and matches only the same build, so Android meets
Android. Needs: client reads `require_easy_anticheat`, dims EAC playlists, Quick Match only on the Community build (never Personal).
Effort small. Risk: the live playlist config is unknown; FFA needs 6 Android players at once (min 6, grace 30 s), so matches may never
fill; it is unprotected beyond the integrated anti-cheat. **Ask GO before shipping it** (it uses their queue and ladder).
A lobby-list "auto-join an open Android room" button is also legitimate and needs nobody's approval (it uses the normal join check).

**(b) Ask GO for an Android-only playlist** with integrated anti-cheat (no attestation). Easier for GO (one admin playlist edit),
weaker protection. A good first step while (a) is built. Evidence to offer: desync rates and logs, replays, GO integrated anti-cheat
reports, number of players.

**(c) Flux-owned Android-only Quick Match (fallback):** the client already supports a custom server origin
(`wt:.../ServiceEndpointPolicy.h:8-10`, `serverMode "custom"`, `GenOnlineSettings.cpp:450,1005`). The least server needed: OAuth or
sign-in, `/api/v1/auth/session`, a realtime hub with JoinQueue, LeaveQueue, lobby create/join and events, ICE/relay (STUN/TURN), and
the same `android_attest` verifier. The practical way is to self-host GO's own AGPL server with Flux settings (accounts separate from
GO, so no GO identity). Large effort, running cost, no GO ladder; it fits the earlier "new server/netcode" plan only as a fork. Use it
only if GO says no.

**(a-EAC) Port the EOS plugin to Android:** gives an unprotected EAC client only, needs GO's EOS credentials, and does not pass the EAC
playlists. Not recommended.

## 4. Recommendation and next step
- Recommend (a) with **Key Attestation first** (GO can verify it without Flux's secrets), Play Integrity as an extra signal, delivered
  through GO's existing linked-account provider hook, plus (b) or (d) as a stopgap only with GO's word.
- **Single next step:** send Ronin the 6 questions in 2.4 with a one-page spec. Nothing is coded before his answer and the owner's approval.
- Owner decisions: (1) move releases to a private signing key (one reinstall for users); (2) whether Flux may run a Google Cloud
  project; (3) whether Quick Match is Community-only; (4) whether Flux would ever host its own server.
- Not verified: live playlist settings; Epic's official Android anti-cheat statement; whether GO accepts any of this; Play Integrity
  behaviour for a sideloaded app beyond the docs (no device test); the exact key-attestation fields (AOSP page not re-read).
