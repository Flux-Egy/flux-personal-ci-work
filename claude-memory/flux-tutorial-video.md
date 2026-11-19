---
name: flux-tutorial-video
description: "Flux Generals v1.4.5 tutorial video edit (Nov 2026) -- constraints, source facts, where the work lives"
metadata:
  node_type: memory
  type: project
  originSessionId: f45b1046-4110-4cb0-9436-637616ffbbf4
  modified: 2026-11-15T23:07:05.163Z
---

Owner is editing a 16:38 portrait screen-recording tutorial (Levantine Arabic voiceover) into a normal video for Telegram (not a Short).
Source (read-only): /sdcard/Download/video for edit/4_6039572712303632978.mp4 -- 720x1280 VFR ~24 fps, game shown as a
720x324 band at y=478, Android "show taps" dots visible. Work dir: /root/GeneralsMerge/video-edit/ (outside the repo; build/ was wiped once). make_previews.py, work/master30.mkv (30 fps CFR master), edit/transcript_groq.json (Groq whisper-large-v3 word times), assets/sfx-kit, fonts/Tajawal.

Hard constraints from the owner:
- **NO MUSIC of any kind (religious reason).** Voice + SFX only; avoid tonal/musical SFX (stings, shimmers, drones).
- Clean modern tutorial look, no moody LUT, no aggressive shakes.
- Privacy blur 651.900-662.633 s (Discord avatar + "Signed in as" name, frame-checked) AND gamer tag "Nscroled" (web page ~662.6-664.6, launcher card ~665.5-670; cut the app switcher ~665).
- Force CFR (AV sync); previews before any full render; wait for "Approved. Proceed."

**Why:** stated explicitly by the owner across several briefs.
**How to apply:** never add a music bed even if a skill/template suggests one; SFX from wyzowl/sfx-kit (CC0) only.
Video skills installed 2026-11-16 in ~/.claude-second/skills (vargHQ edit-footage-with-code, media-judge, ...;
naomimetzger recipes). Related: [[flux-owner-rules]].

Hook v2 (16/11): hook_cues.json + hook_render.py (OpenCV, 2-subframe 180-deg shutter, footage sampled once per frame, libass sprites matted black/white). Output previews/hook_v2.mp4. Owner reviews hooks personally -- do NOT run a reviewer agent unless asked. Owner removed tap rings.

FULL VIDEO DONE 16/11: final/Flux_Generals_Pro_Tutorial.mp4 (14:52, 210.7 MB, CRF 19, sha f83a107b...), copied to /sdcard/Download/Flux_Video_Output/ at owner request. Pipeline: build_edl.py -> chapter_cards.py (+fix_scrim.py) -> full_render.py (15 privacy regions incl. Wi-Fi/carrier + LAN name "abdo", speed badges, top progress bar, outro). Owner wants privacy leaks blurred automatically.
