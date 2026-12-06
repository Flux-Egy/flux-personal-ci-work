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

## Polls and suggestions

Shown in the news card of 12219 and later (variables as for the news; `_XX` = per language):

| Variable | What it is |
|---|---|
| `POLL_ID` | The poll's name (letters, digits, `-`, `_`). Change it to start a new poll; votes are kept per id. |
| `POLL_QUESTION[_XX]` | The question. Empty: no poll. |
| `POLL_OPTIONS[_XX]` | The choices, separated by `|`, 2 to 10. Keep the same order in every language. |
| `FEEDBACK_ON` | `1` shows the suggestion box. |
| `FEEDBACK_PROMPT[_XX]` | Its title (empty: "Your suggestions" in the player's language). |

One vote per poll and phone (a random id the launcher keeps, not tied to the player); up to 3 suggestions a day per
phone and 30 per address, 500 characters, the newest 5000 kept (Durable Object `Community`, SQLite storage).
Read them at `https://flux-presence.flux-generals.workers.dev/v1/admin?key=<ADMIN_KEY>` (polls and suggestions on
one page). ADMIN_KEY is a Worker secret: change it with `npx wrangler secret put ADMIN_KEY`.

## Telegram bot (suggestions to your Telegram)

1. In Telegram, talk to @BotFather: `/newbot`, give it a name and a username; it answers with a token.
2. Cloudflare dashboard -> Workers & Pages -> flux-presence -> Settings -> Variables and Secrets -> Add, type
   **Secret**, name `TELEGRAM_BOT_TOKEN`, value: the token. (Never paste the token anywhere else.)
3. Open your new bot in Telegram and send `/start`.
4. Open `https://flux-presence.flux-generals.workers.dev/v1/admin/telegram?key=<ADMIN_KEY>` once: it finds your chat,
   connects the bot (a webhook with its own secret) and the bot says "Flux bot connected".
Then every suggestion arrives as a message, and in that chat only the bot answers `/results` (votes per poll) and
`/suggestions` (the latest 15). Players can change or take back their vote (12219+): one vote per phone and poll.

## Managing the news from the bot (12219+ shows pictures)

After the bot is connected, the owner's chat with it edits what the launcher shows; the first edit starts from the
dashboard variables, and from then the bot's settings win (kept in the Community object; /clearnews empties them).
Send /help to the bot for the list: /news [lang] text, /link n url [text], /label n [lang] text, /unlink n,
/poll [lang] Question? | a | b, /endpoll, /feedback on|off|[lang] title, a photo (the news picture, 1.5 MB at most),
/noimage, /clearnews, /show, /results, /suggestions. Language codes: en ar de es fa fr isv ko pl pt_br ru uk zh.

## News archive, "New" mark, scheduling, poll results (Flux 04/12/2026 v1.5)

- The Community object keeps the 30 newest past news (id, time, per-language text, buttons, picture). A new `/news`
  moves the item on show to the archive; `GET /v1/news/history?lang=XX` answers `{items: [{id, time, text, buttons,
  image}]}`, newest first. `GET /v1/news` gained `id`, `time` (ms) and `archive` (count); old launchers ignore them.
- The launcher remembers the last news `id` it showed and marks the card "New" until the player taps it.
- Bot (Arabic, English aliases in brackets): `تعديل_خبر` (/editnews), `الارشيف` (/archive), `تعديل_ارشيف 3 نص`
  (/editarchive), `احذف_خبر [رقم]` (/delnews), `جدولة 2026-12-05 18:00 النص` (/schedule, Cairo time),
  `المجدولة` (/scheduled), `الغي_جدولة 2` (/unschedule), `نتيجة_التصويت` (/pollresults).
- Scheduled posts are published by a Cron Trigger (`[triggers] crons = ["*/5 * * * *"]` in wrangler.toml): up to
  5 minutes after the chosen time. Deploy once so the trigger is registered.

## Bot 2 (Flux 06/12/2026 v1.5)

Everything from buttons; the typed commands above still work.

- Main menu: what is on show now, the open poll, new suggestions, scheduled posts.
- 🧩 Templates (update with a download button, event, maintenance, warning) and a news kind (`kind` in `/v1/news`
  and `/v1/news/history`: `""`, `update`, `event`, `maint`, `warn`), shown by the launcher as an icon and a colour.
- Preview before publishing, with the picture; publish now or schedule (the kind is kept).
- 🗞 News: edit text, kind, buttons (add / edit / remove), picture (set / remove), translations per language, show,
  clear. 📊 Poll: new, results, close. 💬 Suggestions: pages of 5, mark read, delete. 📈 Statistics: Flux players
  online, Quick Match per playlist, versions, suggestions, votes. ⚙️ Settings: suggestions box on/off and its question.
- Undo (10 minutes) after every delete / clear / close.
- Deploy: `npx wrangler deploy` in this folder (the tables get their new columns by themselves).
