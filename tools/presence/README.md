# tools/presence: Flux presence counter

Counts the Flux clients (1.5 and later) that are logged in to GeneralsOnline right now, and the ones searching in
Quick Match per playlist. GeneralsOnline's service has no per-platform count and its developers will not add one, so
each client reports itself here (`GXPresence.cpp`) and reads the counts back in the same reply. The welcome screen
adds the players in lobbies of older Android builds from the lobby list (`WOLWelcomeMenu.cpp`).

## What is sent and kept

- Sent: a random 128-bit id made at every game start, the state (`on` / `qm` / `off`) and the Quick Match playlist id.
- Not sent: the GeneralsOnline token (service auth is off for these requests), account, player name, device id.
- Kept: nothing on disk. The Durable Object holds the live entries in memory; an entry expires when its client stops
  reporting (400 s online, 150 s searching). A player can opt out in the launcher (Diagnostics: "Don't count me as
  an Android player", `gx_presence_off.txt`).

## Cost (Workers Free plan)

The Free plan allows 100,000 Worker requests and 100,000 Durable Object requests a day (reset 00:00 UTC). A client
reports every 180 s while online and every 60 s while searching: about 20 requests per player-hour online, so roughly
4,800 player-hours a day (200 players online around the clock) fit. Past the limit the requests fail until the reset
and the game simply shows no Android count; nothing is billed on the Free plan.

## Deploy (once)

1. Create a free Cloudflare account and, under Workers & Pages, pick a workers.dev subdomain.
2. Create an API token: My Profile -> API Tokens -> Create Token -> template "Edit Cloudflare Workers".
3. From this folder: `CLOUDFLARE_API_TOKEN=<token> npx wrangler deploy --keep-vars`
4. The output names the URL, `https://flux-presence.<subdomain>.workers.dev`. The game posts to `<URL>/v1/presence`:
   put that in `kDefaultURL` (`GXPresence.cpp`), or in the signed settings as `presence_url` to change it without a
   new APK (an empty value turns every report off).

Check it: `curl -s -X POST <URL>/v1/presence -d '{"id":"00000000000000000000000000000001","s":"on"}'` answers
`{"online":1,"qm":{}}`.

## News line

`GET /v1/news?lang=<XX>` answers `{"text", "buttons": [{"label", "url"}], "url"}` for the launcher's Home (NewsFeed.java).
Set the variables in the Cloudflare dashboard: Workers & Pages -> flux-presence -> Settings -> Variables and Secrets
(plain text). Every text can be given per launcher language with a suffix: `_EN _AR _DE _ES _FA _FR _ISV _KO _PL
_PT_BR _RU _UK _ZH`; without one (or when that language is not set) the plain variable is used.

| Variable | What it is |
|---|---|
| `NEWS_TEXT`, `NEWS_TEXT_AR`, ... | The news text. Empty `NEWS_TEXT`: no news card. |
| `NEWS_LINK1` ... `NEWS_LINK4` | A button's link (https). Up to four buttons. |
| `NEWS_LINK1_LABEL`, `NEWS_LINK1_LABEL_AR`, ... | That button's text. Empty: "Visit Telegram" for a Telegram link, "Open" otherwise, in the player's language. |
| `NEWS_URL` | The older single link (1.5 / 12217 reads only `text` and `url`); used as `NEWS_LINK1` when that is not set. |

1.5 (12217) asks without a language and shows `NEWS_TEXT` and `NEWS_URL`; keep `NEWS_TEXT` readable for everyone.
Phones ask at most hourly, or at every start while they have no news. Redeploy with `npx wrangler deploy --keep-vars`.
