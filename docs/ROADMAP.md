# Flux Build: roadmap

Owner decisions that span several releases. Each item says what is decided, why, and what has to be true before it moves.

## Frozen

### TheSuperHackers #3613: XferCRC without the byte swaps (frozen until 3000+ active members)
- Source: GeneralsOnline `release/2026.11`, commit `b1fec67c7` ("perf(xfercrc): Reduce cost of XferCRC by removing unnecessary 4 byte swaps").
- With `RETAIL_COMPATIBLE_CRC` at 0 (Flux), the patch changes the CRC algorithm (no byte swap per added word), so the
  **CRC values change**. Every player on an older build would desync against a build with it, and the CRC check of replays
  recorded by older builds would fail.
- Decision (owner, 28/11/2026): not applied. It ships only in a release that every player updates to at once, and only
  once the community has 3000+ active members. The patch stays in the GeneralsOnline history; nothing is kept in this repo.

## Experimental branches

### `v1.4.5-exp-perf` (12216, app id `com.generalsx.flux.expperf`, installs beside the community app)
- Contents: TheSuperHackers #3266 (allocator: null exits, sized deletes, no `preMainInitMemoryManager` on frees,
  `freeBytes` noexcept) and DEBUG-UI / DEBUG-JOIN lobby logging behind `gx_trace.txt`.
- 12217 adds #3140 (smudge early exit) and #3415 (BIG timestamps from the cached archive info). Not in it: #3288 (glyph cache,
  conflicts with Flux's glyph pool), #3613 (frozen).
- Merge rule: into `v1.4.5-community` only after crash-free play and no desync against 12214 (no CRC change is expected).

### `v2-network-overhaul` (GeneralsOnline netcode)
Status 05/12/2026, branch `v1.5-netcode` (part of 12223), one commit per step:
1. DONE: GNS peer transport on by default; kill switch `gx_netv1.txt` (or env `GX_NETV1`) gives the old behaviour.
2. DONE: adaptive command redundancy and the packet feedback envelope (channel 7, only after both peers said HELLO v2).
3. DONE: the run-ahead cushion controller and its metrics message (new layout on internet netv2 matches only).
   The controller only picks the number the packet router sends in the ordinary run ahead command.
4. DONE (exchange only): MatchKeys Ed25519 keys swapped on channel 3. Failed checks are logged and counted, nobody is
   refused or kicked. Signing of game packets, the start blocker on keys and relayed-frame signatures are NOT ported.
5. DONE: protocol/version gate: HELLO on channel 6; the host blocks the start with an old peer and says so once in lobby chat.
Not ported: GO anticheat (channel 1), PING/START/SELECT channels (2, 4, 5 reserved), direct-send, start run-ahead handshake.
Cross-play with GeneralsOnline stays OFF. Needs a test on two devices before release.

## Planned (not started)

### Map import for 5000+ maps
- Scan in a background service in batches (about 200 files), with a progress notification and cancel.
- A SQLite index (path, size, mtime, CRC, players, thumbnail path): only changed files are read again.
- ZIPs read as streams, never whole in memory. The map list pages from the index (`RecyclerView`, thumbnails loaded
  when visible, `LruCache`).

### Replay import (bulk)
- Single `.rep` files and many from a ZIP: version check and duplicate check before copying, the same background service
  and progress UI as maps.

### ONA controls editor
- Multi-select, align and distribute, snap grid, per-element size, custom icons from the player's images (scaled to a
  fixed size), undo/redo.

### Map transfer (LAN / online)
- Client-only first: read and prepare the file off the engine thread, show real byte progress, skip the transfer when
  the receiver already has the same file (CRC).
- With netv2 (all peers on the same build): compression announced in the file announce (uncompressed to a receiver that
  cannot unpack it), resend of the missing chunks only, file chunks on their own lower-priority GNS lane.
