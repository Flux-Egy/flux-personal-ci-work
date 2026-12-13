# Draft message to the Generals Online team (13/12/2026)

Not sent. The owner decides whether, when and by whom it is sent. Placeholders are in [brackets].

---

Hi Ronin,

We run an Android port of Zero Hour (Flux) that uses your online service. We would like your help with two things before a community tournament on [date, if known].

**Where we are (checked, not guessed)**
- We rebased our Android game simulation onto your client v2026.12.3 (commit 481526c51), including GameMath, the pathfinder and the 60 Hz base-frame changes.
- A replay recorded on a PC client 12.3 plays on the phone with 975 of 975 checksum checkpoints matching (about 97,600 frames, zero mismatches).
- A live room against a PC player ran without a desync in our log. A longer match and more maps are still to test.

**What we are asking**
1. Quick Match: playlist 1v1 requires Easy Anti-Cheat, which does not exist on Android, so our players are refused (`lobby.easy_anticheat_unavailable`). Do you have, or plan, any protection route for Android? We could offer OS-level attestation (Android Key Attestation, optionally Play Integrity) checked by your server through your linked-account hook, delivered as a pull request you review and own, or as a spec you implement.
2. Alternatively, would you open an Android-only playlist with your integrated anti-cheat, with its own queue (and no ladder if you prefer)? We can send desync logs, replays and anti-cheat reports as evidence.
3. Your own OAuth client id for the Android client, with a build allow-list and minimum version, so that you can set a policy for it (or switch it off) without touching PC players.
4. Tournament: you asked in October that Android clients stay out of PC rooms. For a tournament where Android players join PC rooms, what would you need from us, and are you willing to agree to it?
5. Which playlists are live right now? We can only read the seed from your public source; the live endpoint needs a sign-in.

**What we will not do**
We will not declare an anti-cheat we do not run, and we will not bypass any check of yours. Anything for Android should be something your server verifies, and that you can turn off.

**One more thing you should know**
[Include only after the owner confirms: our private test build, which is not published, currently reports the PC client's executable checksum so that rooms accept it. We would rather stop doing that and use an identity you approve, as in point 3.]

Thank you, and we are glad to send logs or the code of the attestation provider for review.

[Name / contact chosen by the owner]
