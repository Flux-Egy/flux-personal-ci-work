// GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 Flux presence counter (GPL-3.0-or-later).
//
// A Cloudflare Worker + one Durable Object that counts the Flux clients online right now and the ones searching in
// Quick Match, per playlist. GeneralsOnline's service has no per-platform count and will not add one, so the
// Android client reports itself here (GXPresence.cpp) and reads the counts back in the same request.
//
// What a client sends: a random id made fresh at every game start (no account, no name, no device id), its
// versionCode, its state ("on" = logged in to GeneralsOnline, "qm" = searching in Quick Match, "off" = leaving) and
// the Quick Match playlist id. Nothing is written to storage: the counts live in the object's memory and an entry
// is forgotten when its client stops reporting (TTL below). If the object restarts, the counts rebuild within one
// report interval.
//
// Free plan budget: one request per report (the Worker forwards to the object: counted once on each side).
// Clients report every 300 s while online (180 s before 12219) and every 60 s while searching.

const ID_RE = /^[0-9a-f]{32}$/;
const LANGS = ["EN", "AR", "DE", "ES", "FA", "FR", "ISV", "KO", "PL", "PT_BR", "RU", "UK", "ZH"];
const HELP = `بوت أخبار Flux — اللي بيظهر في رئيسية اللانشر.
اكتب بالعربي (أو الإنجليزي) والبوت يترجم للغات الـ14 لوحده.

خبر النص — الخبر لكل اللغات (مترجم تلقائي)
خبر ru النص — نص بلغة واحدة بإيدك (en ar de es fa fr isv ko pl pt_br ru uk zh)
زرار 1 https://... نص الزرار — زرار (1 لـ 4)، والنص بيتترجم؛ من غير نص: "زور التيليجرام" / "افتح"
نص_زرار 1 ru النص — نص زرار بلغة واحدة بإيدك
شيل_زرار 1 — يشيل زرار
تصويت السؤال؟ | اختيار | اختيار — تصويت جديد (مترجم تلقائي)
انهي_تصويت — يشيل التصويت
اقتراحات تشغيل / ايقاف — خانة الاقتراحات
ابعت صورة — صورة الخبر؛ شيل_الصورة يشيلها
امسح_الخبر — مفيش حاجة تظهر
اعرض — اللي ظاهر دلوقتي
النتايج — الأصوات   الاقتراحات — آخر الاقتراحات

تعديل_خبر النص — تعديل الخبر الحالي (بيترجم من جديد، ومن غير علامة "جديد")
الارشيف — الأخبار القديمة (الأحدث أول)   تعديل_ارشيف 3 النص — تعديل خبر قديم
احذف_خبر — يحذف الخبر الحالي   احذف_خبر 3 — يحذف رقم 3 من الأرشيف
جدولة 2026-12-05 18:00 النص — خبر بيتنشر في الميعاد (بتوقيت القاهرة)
المجدولة — الأخبار المجدولة   الغي_جدولة 2 — يلغي واحد منها
نتيجة_التصويت — أصوات التصويت الحالي وآخر تصويت خلص (بالعدد والنسبة)

الأوامر الإنجليزي شغالة برضه: /news /link /label /unlink /poll /endpoll /feedback /noimage /clearnews /show /results /suggestions /editnews /editarchive /delnews /archive /schedule /scheduled /unschedule /pollresults
الموبايلات بتاخد التغيير خلال ساعة (على طول لو مكانش عندها خبر).`;
const TTL_ON_MS = 650 * 1000;  // a bit over two 300 s reports (1.5 12219+; older builds report every 180 s)
const TTL_QM_MS = 150 * 1000;  // a bit over two 60 s reports
const MAX_CLIENTS = 50000;     // memory guard against a flood of made-up ids

// Flux 04/12/2026 v1.5 bot UX: menu words, the commands that stay text commands, Telegram's command list, the menu keyboard.
const MENU_WORDS = ["/start", "/help", "/menu", "مساعدة", "القائمة", "القايمة"];
const KNOWN_CMDS = new Set(["/stats", "/news", "/link", "/label", "/unlink", "/poll", "/endpoll", "/feedback", "/noimage", "/clearnews", "/show",
  "/results", "/suggestions", "/editnews", "/editarchive", "/delnews", "/archive", "/schedule", "/scheduled", "/unschedule", "/pollresults", "/help"]);
const UI_COMMANDS = [{ command: "start", description: "القائمة الرئيسية" }, { command: "help", description: "مساعدة" },
  { command: "news", description: "خبر جديد" }, { command: "archive", description: "الأخبار القديمة" },
  { command: "schedule", description: "جدولة خبر" }, { command: "poll", description: "تصويت جديد" }, { command: "results", description: "النتائج" },
  { command: "stats", description: "الإحصائيات" }];
const btn = (text, data) => ({ text, callback_data: data });
const pickAr = (m) => (m && (m.AR || m[""] || Object.values(m)[0])) || "";
// Flux 06/12/2026 v1.5 bot 2 (owner: "شامل وأسهل"): the menu in five groups, every action a button; news types and templates.
const MENU_ROWS = [
  [btn("📰 خبر جديد", "n"), btn("🧩 خبر من قالب", "tp")],
  [btn("🗞 الأخبار", "nm"), btn("📊 التصويت", "pm")],
  [btn("💬 الاقتراحات", "fb:0"), btn("📈 الإحصائيات", "st")],
  [btn("⚙️ الإعدادات", "cf")],
];
const NEWS_ROWS = [
  [btn("📰 خبر جديد", "n"), btn("🧩 من قالب", "tp")],
  [btn("✏️ عدّل النص", "en"), btn("🏷 نوع الخبر", "ty")],
  [btn("🔗 الزراير", "lk"), btn("🖼 الصورة", "im")],
  [btn("🌍 الترجمات", "trv"), btn("👀 اعرض الحالي", "sh")],
  [btn("🗂 القديمة", "ar:0"), btn("⏰ جدولة", "s"), btn("🗓 المجدولة", "sl")],
  [btn("🧹 امسح الخبر", "cl")],
  [btn("⬅️ القائمة", "m")],
];
// The launcher shows an icon and a colour per kind (NewsFeed.java); "" is a plain news item.
const KINDS = { "": "📰 عادي", update: "🚀 تحديث", event: "🏆 إيفنت", maint: "🛠 صيانة", warn: "⚠️ تحذير" };
const TEMPLATES = {
  update: { kind: "update", link: true, label: "تحميل", ex: "🚀 نسخة Flux 1.5 نزلت!\nالجديد: ...\nنزّلها من الزرار تحت." },
  event: { kind: "event", ex: "🏆 بطولة Flux يوم الجمعة الساعة 9 بالليل!\nالجايزة: ...\nسجّل من الزرار تحت." },
  maint: { kind: "maint", ex: "🛠 السيرفر في صيانة النهارده من 2 لـ 4 العصر.\nاللعب أونلاين ممكن يقف شوية." },
  warn: { kind: "warn", ex: "⚠️ متنزّلش Flux غير من القناة الرسمية.\nأي نسخة من مكان تاني ممكن تكون مضروبة." },
};
const LANG_NAMES = { "": "English", AR: "العربي", DE: "Deutsch", ES: "Español", FA: "فارسی", FR: "Français", ISV: "Interslavic",
  KO: "한국어", PL: "Polski", PT_BR: "Português", RU: "Русский", UK: "Українська", ZH: "中文" };

function json(obj, status = 200) {
  return new Response(JSON.stringify(obj), {
    status,
    headers: { "content-type": "application/json", "cache-control": "no-store" },
  });
}

export class Presence {
  constructor(state, env) {
    this.clients = new Map(); // id -> { s, p, v, t }
  }

  async fetch(request) {
    // Flux 06/12/2026 v1.5 bot 2: the counts for the bot's statistics (Community calls this stub directly; the public
    // router never forwards this path). Versions come from the reports' versionCode.
    if (new URL(request.url).pathname === "/v1/presence-peek") {
      const now = Date.now(), qm = {}, versions = {};
      for (const [key, c] of this.clients) {
        if (now - c.t > (c.s === "qm" ? TTL_QM_MS : TTL_ON_MS)) { this.clients.delete(key); continue; }
        if (c.s === "qm") qm[c.p] = (qm[c.p] || 0) + 1;
        versions[c.v || 0] = (versions[c.v || 0] || 0) + 1;
      }
      return json({ online: this.clients.size, qm, versions });
    }
    let body;
    try {
      body = await request.json();
    } catch {
      return json({ error: "bad json" }, 400);
    }
    const id = typeof body.id === "string" ? body.id : "";
    const s = body.s;
    const p = Number.isInteger(body.p) && body.p >= 0 && body.p < 100000 ? body.p : 0;
    const v = Number.isInteger(body.v) && body.v > 0 && body.v < 10000000 ? body.v : 0;
    if (!ID_RE.test(id) || !["on", "qm", "off"].includes(s)) {
      return json({ error: "bad request" }, 400);
    }

    const now = Date.now();
    for (const [key, c] of this.clients) {
      if (now - c.t > (c.s === "qm" ? TTL_QM_MS : TTL_ON_MS)) this.clients.delete(key);
    }
    if (s === "off") {
      this.clients.delete(id);
    } else if (this.clients.has(id) || this.clients.size < MAX_CLIENTS) {
      this.clients.set(id, { s, p, v, t: now });
    }

    const qm = {};
    for (const c of this.clients.values()) {
      if (c.s === "qm") qm[c.p] = (qm[c.p] || 0) + 1;
    }
    return json({ online: this.clients.size, qm });
  }
}

// GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 The launcher's news (NewsFeed.java) from the dashboard variables,
// every text optionally per launcher language with a suffix (_AR, _DE, _ES, _FA, _FR, _ISV, _KO, _PL, _PT_BR, _RU, _UK,
// _ZH; none = English / fallback): NEWS_TEXT[_XX]; NEWS_LINK1..4 and NEWS_LINK<n>_LABEL[_XX]; NEWS_URL (older single
// link); POLL_ID, POLL_QUESTION[_XX], POLL_OPTIONS[_XX]; FEEDBACK_ON, FEEDBACK_PROMPT[_XX]. Used until the owner first
// edits the news from the Telegram bot; from then the bot's settings (Community storage) are what the launcher gets.
function envNews(env, lang) {
  const pick = (base) => (lang && env[base + "_" + lang]) || env[base] || "";
  const buttons = [];
  for (let i = 1; i <= 4; i++) {
    const link = env["NEWS_LINK" + i] || (i === 1 ? env.NEWS_URL || "" : "");
    if (!link) continue;
    buttons.push({ label: pick("NEWS_LINK" + i + "_LABEL"), url: link });
  }
  let poll = null;
  const pollId = env.POLL_ID || "";
  if (/^[A-Za-z0-9_-]{1,32}$/.test(pollId) && pick("POLL_QUESTION")) {
    const options = pick("POLL_OPTIONS").split("|").map((x) => x.trim()).filter((x) => x).slice(0, 10);
    if (options.length >= 2) poll = { id: pollId, question: pick("POLL_QUESTION"), options };
  }
  const feedback = env.FEEDBACK_ON === "1" ? { prompt: pick("FEEDBACK_PROMPT") } : null;
  return { text: pick("NEWS_TEXT"), url: buttons.length ? buttons[0].url : "", buttons, poll, feedback, image: "", id: 0, time: 0, archive: 0 };
}

// GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 Polls and suggestions (owner), in the Durable Object's own
// SQLite storage (one object, "community"; the presence counts stay in memory in "global"). A voter is a random id
// the launcher keeps (not the presence id, nothing about the player); one vote per poll and voter, at most 3
// suggestions a day per voter and 30 a day per address. Only the owner reads them: GET /v1/admin?key=<ADMIN_KEY>.
export class Community {
  constructor(state, env) {
    this.sql = state.storage.sql;
    this.env = env;
    this.sql.exec(`CREATE TABLE IF NOT EXISTS votes (poll TEXT, voter TEXT, opt INTEGER, t INTEGER, PRIMARY KEY (poll, voter))`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS feedback (id INTEGER PRIMARY KEY AUTOINCREMENT, t INTEGER, voter TEXT, ip TEXT, lang TEXT, version TEXT, text TEXT)`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS kv (k TEXT PRIMARY KEY, v TEXT)`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS images (v TEXT PRIMARY KEY, mime TEXT, data BLOB)`);
    // Flux 04/12/2026 v1.5: the news archive (past items, newest 30) and the scheduled posts (at = UTC ms).
    this.sql.exec(`CREATE TABLE IF NOT EXISTS archive (id INTEGER PRIMARY KEY, t INTEGER, data TEXT)`);
    this.sql.exec(`CREATE TABLE IF NOT EXISTS sched (id INTEGER PRIMARY KEY AUTOINCREMENT, at INTEGER, text TEXT)`);
    // Flux 06/12/2026 v1.5 bot 2: a suggestion can be marked read; a scheduled post keeps its kind.
    try { this.sql.exec(`ALTER TABLE feedback ADD COLUMN seen INTEGER DEFAULT 0`); } catch (e) { /* already there */ }
    try { this.sql.exec(`ALTER TABLE sched ADD COLUMN kind TEXT DEFAULT ''`); } catch (e) { /* already there */ }
  }

  // Flux 04/12/2026 v1.5: news ids count up (the launcher remembers the last one it showed: the "New" mark);
  // a post keeps its id when edited. The archive keeps the 30 newest past items: {text, links, image} per id.
  nextId() { const n = Number(this.get("news_seq") || 0) + 1; this.set("news_seq", String(n)); return n; }

  archivePush(c) {
    if (!c || !Object.keys(c.text || {}).length) return;
    if (!c.id) c.id = this.nextId(); // Flux 04/12/2026 v1.5: an id-less (pre-update) item keeps the id it got, so a retry replaces its row
    const id = c.id;
    this.sql.exec(`INSERT OR REPLACE INTO archive (id, t, data) VALUES (?, ?, ?)`, id, c.t || Date.now(),
      JSON.stringify({ text: c.text, links: c.links || [], image: c.image || "", kind: c.kind || "" }));
    this.sql.exec(`DELETE FROM archive WHERE id NOT IN (SELECT id FROM archive ORDER BY id DESC LIMIT 30)`);
    this.gcImages(c);
  }

  archiveRows() { return this.sql.exec(`SELECT id, t, data FROM archive ORDER BY id DESC`).toArray(); }

  // Pictures still used by the current news or an archived item stay; the rest go.
  gcImages(c) {
    const keep = new Set();
    if (c && c.image) keep.add(c.image);
    for (const r of this.archiveRows()) { try { const d = JSON.parse(r.data); if (d.image) keep.add(d.image); } catch {} }
    try { const u = JSON.parse(this.get("ui_state") || "null"); if (u && u.draft && u.draft.image) keep.add(u.draft.image); } catch {}
    try { const u = JSON.parse(this.get("ui_undo") || "null"); // Flux 06/12/2026 v1.5 bot 2: what an undo can bring back keeps its picture
      if (u && u.prev && u.prev.image) keep.add(u.prev.image);
      if (u && u.type === "arch" && u.row) { const d = JSON.parse(u.row.data); if (d.image) keep.add(d.image); } } catch {} // Flux 04/12/2026 v1.5 bot UX: a picture waiting in a guided step stays
    for (const r of this.sql.exec(`SELECT v FROM images`).toArray()) if (!keep.has(r.v)) this.sql.exec(`DELETE FROM images WHERE v = ?`, r.v);
  }

  // A new post: the item on show goes to the archive, the new text (translated) gets the next id.
  async publish(c, text, kind) {
    this.archivePush(c);
    c.text = await this.translateAll(text);
    c.id = this.nextId();
    c.t = Date.now();
    c.kind = KINDS[kind || ""] ? kind || "" : ""; // Flux 06/12/2026 v1.5 bot 2
  }

  static cairo(ms) {
    const f = new Intl.DateTimeFormat("en-GB", { timeZone: "Africa/Cairo", year: "numeric", month: "2-digit", day: "2-digit",
      hour: "2-digit", minute: "2-digit", hourCycle: "h23" });
    const o = {}; for (const x of f.formatToParts(new Date(ms))) o[x.type] = x.value;
    return `${o.year}-${o.month}-${o.day} ${o.hour}:${o.minute}`;
  }

  // "2026-12-05 18:00" in Cairo time -> UTC ms (null when the date is not real or that wall time does not exist).
  static cairoToUtc(y, mo, d, h, mi) {
    const wall = Date.UTC(y, mo - 1, d, h, mi);
    const off = (ms) => { const q = Community.cairo(ms); const [dd, tt] = q.split(" "); const [yy, mm, da] = dd.split("-").map(Number);
      const [hh, mn] = tt.split(":").map(Number); return Date.UTC(yy, mm - 1, da, hh, mn) - ms; };
    let ms = wall - off(wall);
    ms = wall - off(ms);
    const pad = (n) => String(n).padStart(2, "0");
    return Community.cairo(ms) === `${y}-${pad(mo)}-${pad(d)} ${pad(h)}:${pad(mi)}` ? ms : null;
  }

  // Cron Trigger (every 5 minutes): publish what is due. The row goes first, so a failure never repeats.
  async runDue() {
    const due = this.sql.exec(`SELECT id, text, kind FROM sched WHERE at <= ? ORDER BY at`, Date.now()).toArray();
    for (const r of due) {
      this.sql.exec(`DELETE FROM sched WHERE id = ?`, r.id);
      try {
        const c = this.editableCfg();
        await this.publish(c, r.text, r.kind || "");
        this.saveCfg(c);
        await this.tell("⏰ اتنشر الخبر المجدول:\n\n" + r.text.slice(0, 500)).catch(() => {});
      } catch (e) {
        await this.tell("⚠️ فشل نشر الخبر المجدول، انشره بإيدك:\n\n" + r.text.slice(0, 500)).catch(() => {});
      }
    }
    return due.length;
  }

  // ---- news managed from the bot -----------------------------------------------------------------------------
  // cfg = { text: {"": en, AR: ..}, links: [{url, label: {"": .., AR: ..}}], poll: {id, question: {..}, options: {..}}|null,
  //         feedback: {on, prompt: {..}}, image: "<version>"|"" }; a text map falls back to "" (the default language).
  cfg() {
    const raw = this.get("news");
    if (raw) { try { return JSON.parse(raw); } catch {} }
    return null;
  }
  saveCfg(c) { this.set("news", JSON.stringify(c)); }

  // The first edit starts from what the dashboard variables say today, so nothing shown disappears.
  editableCfg() {
    const c = this.cfg();
    if (c) return c;
    const e = this.env;
    const map = (base) => { const m = {}; if (e[base]) m[""] = e[base];
      for (const k of LANGS) if (e[base + "_" + k]) m[k] = e[base + "_" + k]; return m; };
    const links = [];
    for (let i = 1; i <= 4; i++) {
      const u = e["NEWS_LINK" + i] || (i === 1 ? e.NEWS_URL || "" : "");
      if (u) links.push({ url: u, label: map("NEWS_LINK" + i + "_LABEL") });
    }
    let poll = null;
    if (e.POLL_ID && e.POLL_QUESTION) poll = { id: e.POLL_ID, question: map("POLL_QUESTION"), options: map("POLL_OPTIONS") };
    return { text: map("NEWS_TEXT"), links, poll, feedback: { on: e.FEEDBACK_ON === "1", prompt: map("FEEDBACK_PROMPT") }, image: "" };
  }

  newsFor(lang, origin) {
    const c = this.cfg();
    if (!c) return envNews(this.env, lang);
    const pick = (m) => (m && ((lang && m[lang]) || m[""])) || "";
    const buttons = (c.links || []).map((l) => ({ label: pick(l.label), url: l.url }));
    let poll = null;
    if (c.poll && c.poll.id) {
      const options = pick(c.poll.options).split("|").map((x) => x.trim()).filter((x) => x).slice(0, 10);
      if (pick(c.poll.question) && options.length >= 2) poll = { id: c.poll.id, question: pick(c.poll.question), options };
    }
    const feedback = c.feedback && c.feedback.on ? { prompt: pick(c.feedback.prompt) } : null;
    const image = c.image ? `${origin}/v1/news/image?v=${c.image}` : "";
    const archive = this.sql.exec(`SELECT COUNT(*) AS n FROM archive`).one().n;
    return { text: pick(c.text), url: buttons.length ? buttons[0].url : "", buttons, poll, feedback, image,
      id: c.id || 0, time: c.t || 0, archive, kind: c.kind || "" };
  }

  // Flux 04/12/2026 v1.5: GET /v1/news/history?lang= -> {items: [{id, time, text, buttons, image}]}, newest first.
  historyFor(lang, origin) {
    const pick = (m) => (m && ((lang && m[lang]) || m[""])) || "";
    const items = [];
    for (const r of this.archiveRows()) {
      let d; try { d = JSON.parse(r.data); } catch { continue; }
      items.push({ id: r.id, time: r.t, text: pick(d.text),
        buttons: (d.links || []).map((l) => ({ label: pick(l.label), url: l.url })),
        image: d.image ? `${origin}/v1/news/image?v=${d.image}` : "", kind: d.kind || "" });
    }
    return { items };
  }

  // Flux 04/12/2026 v1.5 bot UX: download + store a picture without touching the news (the guided steps apply it on publish).
  async storeImage(fileId) {
    const f = await this.tg("getFile", { file_id: fileId });
    const path = f && f.result && f.result.file_path;
    if (!path) return { error: "Telegram did not give the file." };
    const r = await fetch(`https://api.telegram.org/file/bot${this.env.TELEGRAM_BOT_TOKEN}/${path}`);
    const data = new Uint8Array(await r.arrayBuffer());
    if (data.length > 1500000) return { error: "The picture is over 1.5 MB; send it as a photo (compressed), not as a file." };
    const v = crypto.randomUUID().replace(/-/g, "").slice(0, 12);
    this.sql.exec(`INSERT INTO images (v, mime, data) VALUES (?, ?, ?)`, v, path.endsWith(".png") ? "image/png" : "image/jpeg", data);
    return { v, size: data.length };
  }

  async setImage(fileId) {
    const r = await this.storeImage(fileId);
    if (r.error) return r.error;
    const c = this.editableCfg(); c.image = r.v; this.saveCfg(c); this.gcImages(c); // Flux 04/12/2026 v1.5: archive pictures stay
    return `🖼 Picture set (${Math.round(r.size / 1024)} KB).`;
  }

  // GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 (owner) Automatic translation with Workers AI (m2m100, free
  // daily allowance): a text written in Arabic (or English) fills every other launcher language; "" (the default for
  // unlisted languages and older launchers) is English. Interslavic has no model: it falls back to the default.
  async translateAll(text) {
    const src = /[\u0600-\u06FF]/.test(text) ? "ar" : "en";
    const out = { [src === "ar" ? "AR" : ""]: text };
    const targets = { "": "en", AR: "ar", DE: "de", ES: "es", FA: "fa", FR: "fr", KO: "ko", PL: "pl", PT_BR: "pt", RU: "ru", UK: "uk", ZH: "zh" };
    // Names and numbers in an Arabic text (Flux 1.5, Quick Match, links) go through as X1, X2... and come back
    // unchanged: the model otherwise translates "Flux" (measured: zh "流量"), and keeps these placeholders.
    const kept = [];
    const masked = src === "ar"
      ? text.replace(/[A-Za-z0-9][A-Za-z0-9.:\/_%?=&+#-]*(?:[ ][A-Za-z0-9][A-Za-z0-9.:\/_%?=&+#-]*)*/g, (m) => { kept.push(m); return "X" + kept.length; })
      : text;
    const unmask = (t) => t.replace(/X(\d+)/g, (m, n) => kept[Number(n) - 1] !== undefined ? kept[Number(n) - 1] : m);
    await Promise.all(Object.entries(targets).map(async ([k, code]) => {
      if (code === src || !this.env.AI) return;
      try {
        const r = await this.env.AI.run("@cf/meta/m2m100-1.2b", { text: masked, source_lang: src, target_lang: code });
        const t = r && (r.translated_text || (r.result && r.result.translated_text));
        if (t && t.trim()) out[k] = unmask(t.trim());
      } catch (e) { /* that language keeps the default */ }
    }));
    if (!out[""]) out[""] = text;
    return out;
  }

  // Arabic words the owner can type instead of the English commands.
  static alias(text) {
    const words = { "خبر": "/news", "زرار": "/link", "زر": "/link", "نص_زرار": "/label", "شيل_زرار": "/unlink", "تصويت": "/poll",
      "انهي_تصويت": "/endpoll", "اقتراحات": "/feedback", "شيل_الصورة": "/noimage", "امسح_الخبر": "/clearnews", "اعرض": "/show",
      "تعديل_خبر": "/editnews", "تعديل_ارشيف": "/editarchive", "تعديل_أرشيف": "/editarchive", "احذف_خبر": "/delnews",
      "الارشيف": "/archive", "الأرشيف": "/archive", "جدولة": "/schedule", "المجدولة": "/scheduled", "الغي_جدولة": "/unschedule",
      "الغاء_جدولة": "/unschedule", "نتيجة_التصويت": "/pollresults", "نتائج_التصويت": "/pollresults", "النتايج": "/results", "النتائج": "/results", "الاقتراحات": "/suggestions", "مساعدة": "/help", "الإحصائيات": "/stats", "الاحصائيات": "/stats", "الأوامر": "/help", "الاوامر": "/help" };
    const t = text.trim();
    const first = t.split(/\s+/)[0];
    if (!words[first]) return t;
    let rest = t.slice(first.length);
    if (words[first] === "/feedback") rest = rest.replace(/^\s*(تشغيل|شغل)\b/, " on").replace(/^\s*(ايقاف|إيقاف|اقفل)\b/, " off");
    return words[first] + rest;
  }

  // Owner commands (the bot's chat with the owner only). LANG is an optional language code after the command
  // (en ar de es fa fr isv ko pl pt_br ru uk zh); without it the text is the default (English / everyone else).
  async command(text) {
    text = Community.alias(text);
    const parts = text.trim().split(/\s+/);
    const cmd = (parts.shift() || "").toLowerCase().replace(/@.*$/, "");
    let lang = "", langToken = "";
    const takeLang = () => {
      if (parts.length && LANGS.includes(parts[0].toUpperCase())) { langToken = parts.shift(); lang = langToken.toUpperCase(); }
      if (lang === "EN") lang = "";
    };
    // The text after the command (and after the language code, when one was given), spacing kept.
    const rest = () => { let r = text.trim().replace(/^\S+\s*/, ""); if (langToken) r = r.slice(langToken.length).replace(/^\s+/, ""); return r; };
    const c = this.editableCfg();
    const save = (msg) => { this.saveCfg(c); return msg + "\n\n" + this.summary(c); };
    switch (cmd) {
      case "/news": {
        takeLang(); const t = rest().trim(); if (!t) return "اكتب: خبر النص";
        if (langToken) { c.text[lang] = t; return save("📰 اتحط النص (" + (lang || "EN") + ")."); }
        await this.publish(c, t); // Flux 04/12/2026 v1.5: the old item goes to the archive, the new one is "New"
        return save("📰 الخبر اتحط واتترجم لـ " + Object.keys(c.text).length + " لغة (الخبر القديم راح الأرشيف).");
      }
      // Flux 04/12/2026 v1.5: edit the current news (same id: no new "New" mark) or an archived one, translated like a post.
      case "/editnews": {
        takeLang(); const t = rest().trim(); if (!t) return "اكتب: تعديل_خبر النص";
        if (!Object.keys(c.text || {}).length) return "مفيش خبر ظاهر دلوقتي. استخدم: خبر النص";
        if (langToken) { c.text[lang] = t; return save("✏️ اتعدل النص (" + (lang || "EN") + ")."); }
        c.text = await this.translateAll(t);
        return save("✏️ الخبر اتعدل واتترجم لـ " + Object.keys(c.text).length + " لغة.");
      }
      case "/editarchive": {
        const n = parseInt(parts.shift() || "", 10), rows = this.archiveRows();
        const t = parts.join(" ").trim();
        if (!(n >= 1 && n <= rows.length) || !t) return "اكتب: تعديل_ارشيف 3 النص (الرقم من أمر الارشيف)";
        const d = JSON.parse(rows[n - 1].data); d.text = await this.translateAll(t);
        this.sql.exec(`UPDATE archive SET data = ? WHERE id = ?`, JSON.stringify(d), rows[n - 1].id);
        return "✏️ خبر الأرشيف رقم " + n + " اتعدل واتترجم.";
      }
      case "/delnews": {
        const arg = parts.shift();
        if (arg === undefined) {
          if (!Object.keys(c.text || {}).length) return "مفيش خبر ظاهر دلوقتي.";
          c.text = {}; c.links = []; c.image = ""; c.id = 0; c.t = 0;
          this.gcImages(c);
          return save("🗑 الخبر الحالي اتحذف (مش في الأرشيف).");
        }
        const n = parseInt(arg, 10), rows = this.archiveRows();
        if (!(n >= 1 && n <= rows.length)) return "اكتب: احذف_خبر 3 (الرقم من أمر الارشيف) أو احذف_خبر لوحده للخبر الحالي";
        this.sql.exec(`DELETE FROM archive WHERE id = ?`, rows[n - 1].id); this.gcImages(c);
        return "🗑 خبر الأرشيف رقم " + n + " اتحذف.";
      }
      case "/archive": return this.archiveText();
      case "/schedule": {
        const m = /^(\d{4})-(\d{1,2})-(\d{1,2})[ T]+(\d{1,2}):(\d{2})\s+([\s\S]+)$/.exec(rest().trim());
        if (!m) return "اكتب: جدولة 2026-12-05 18:00 النص (بتوقيت القاهرة)";
        const at = Community.cairoToUtc(+m[1], +m[2], +m[3], +m[4], +m[5]);
        if (at === null) return "التاريخ أو الساعة مش صح.";
        if (at <= Date.now()) return "الميعاد ده عدّى. اكتب ميعاد جاي.";
        if (this.sql.exec(`SELECT COUNT(*) AS n FROM sched`).one().n >= 20) return "فيه 20 خبر مجدول؛ الغي واحد الأول.";
        this.sql.exec(`INSERT INTO sched (at, text) VALUES (?, ?)`, at, m[6].trim().slice(0, 1500));
        return "⏰ اتجدول الخبر على " + Community.cairo(at) + " (القاهرة). بيتنشر في خلال 5 دقايق من الميعاد.\n\n" + this.scheduledText();
      }
      case "/scheduled": return this.scheduledText();
      case "/unschedule": {
        const n = parseInt(parts.shift() || "", 10), rows = this.sql.exec(`SELECT id FROM sched ORDER BY at`).toArray();
        if (!(n >= 1 && n <= rows.length)) return "اكتب: الغي_جدولة 2 (الرقم من أمر المجدولة)\n\n" + this.scheduledText();
        this.sql.exec(`DELETE FROM sched WHERE id = ?`, rows[n - 1].id);
        return "❌ الجدولة رقم " + n + " اتلغت.\n\n" + this.scheduledText();
      }
      case "/pollresults": return this.pollResultsText(c);
      case "/clearnews": {
        this.archivePush(c); // Flux 04/12/2026 v1.5: what was on show stays in the archive
        if (c.poll) this.set("last_poll", JSON.stringify(c.poll));
        const fresh = { text: {}, links: [], poll: null, feedback: { on: false, prompt: {} }, image: "", id: 0, t: 0 };
        this.saveCfg(fresh); this.gcImages(fresh); return "🧹 News cleared: no card is shown.\n\n" + this.summary(fresh); }
      case "/link": {
        const n = parseInt(parts.shift() || "", 10), u = parts.shift() || "";
        if (!(n >= 1 && n <= 4) || !/^https?:\/\//.test(u)) return "Send: /link 1 https://... [button text]";
        const label = parts.join(" ").trim();
        while (c.links.length < n) c.links.push({ url: "", label: {} });
        c.links[n - 1] = { url: u, label: label ? await this.translateAll(label) : (c.links[n - 1].label || {}) };
        c.links = c.links.filter((l) => l.url);
        return save("🔗 الزرار " + n + " اتحط" + (label ? " واتترجم." : " (نص تلقائي)."));
      }
      case "/label": {
        const n = parseInt(parts.shift() || "", 10); takeLang();
        const t = parts.join(" ").trim();
        if (!(n >= 1 && n <= c.links.length) || !t) return "Send: /label 1 [lang] button text";
        c.links[n - 1].label[lang] = t; return save("🏷 Button " + n + " text set" + (lang ? " (" + lang + ")" : "") + ".");
      }
      case "/unlink": { const n = parseInt(parts.shift() || "", 10); if (!(n >= 1 && n <= c.links.length)) return "Send: /unlink 1"; c.links.splice(n - 1, 1); return save("Button " + n + " removed."); }
      case "/poll": {
        takeLang();
        const seg = rest().split("|").map((x) => x.trim()).filter((x) => x);
        if (seg.length < 3) return "اكتب: تصويت السؤال؟ | اختيار 1 | اختيار 2";
        if (langToken && c.poll) {
          c.poll.question[lang] = seg[0]; c.poll.options[lang] = seg.slice(1, 11).join(" | ");
          return save("🗳 ترجمة التصويت اتحطت (" + (lang || "EN") + ")؛ خلي ترتيب الاختيارات زي ما هو.");
        }
        await this.newPoll(c, seg);
        return save("🗳 تصويت جديد اتعمل واتترجم (الأصوات بتبدأ من صفر).");
      }
      case "/endpoll": { if (c.poll) this.set("last_poll", JSON.stringify(c.poll)); c.poll = null; return save("Poll removed (its votes stay in /results)."); }
      case "/feedback": {
        const a = (parts[0] || "").toLowerCase();
        if (a === "on" || a === "off") { c.feedback.on = a === "on"; return save("💬 Suggestions " + a + "."); }
        takeLang(); const t = rest().replace(/^(on|off)\s*/i, "").trim();
        if (!t) return "اكتب: اقتراحات تشغيل  أو  اقتراحات ايقاف";
        if (langToken) c.feedback.prompt[lang] = t; else c.feedback.prompt = await this.translateAll(t);
        return save("💬 عنوان الاقتراحات اتحط.");
      }
      case "/noimage": { c.image = ""; this.gcImages(c); return save("Picture removed."); }
      case "/show": return this.summary(c);
      case "/results": return this.resultsText();
      case "/suggestions": return this.suggestionsText(15);
      default: return HELP;
    }
  }

  // Flux 04/12/2026 v1.5 bot UX: poll creation shared by /poll and the guided poll steps (seg = [question, option, ...], max 10 options).
  async newPoll(c, seg) {
    if (c.poll) this.set("last_poll", JSON.stringify(c.poll)); // Flux 04/12/2026 v1.5: for /pollresults
    c.poll = { id: "p" + Date.now().toString(36), question: await this.translateAll(seg[0]), options: {} };
    const opts = await Promise.all(seg.slice(1, 11).map((x) => this.translateAll(x)));
    for (const k of Object.keys(c.poll.question)) c.poll.options[k] = opts.map((o) => o[k] || o[""] || "").join(" | ");
  }

  // Flux 04/12/2026 v1.5: texts for the archive, the schedule and the poll results (bot replies, Arabic first).
  archiveText() {
    const rows = this.archiveRows();
    if (!rows.length) return "الأرشيف فاضي.";
    return "🗂 الأرشيف (الأحدث أول):\n" + rows.map((r, i) => {
      let d = {}; try { d = JSON.parse(r.data); } catch {}
      const t = (d.text && (d.text.AR || d.text[""] || Object.values(d.text)[0]) || "").replace(/\s+/g, " ").slice(0, 70);
      return `${i + 1}. [${Community.cairo(r.t)}]${d.image ? " 🖼" : ""} ${t}`;
    }).join("\n").slice(0, 3900);
  }

  scheduledText() {
    const rows = this.sql.exec(`SELECT at, text FROM sched ORDER BY at`).toArray();
    if (!rows.length) return "مفيش أخبار مجدولة.";
    return "⏰ المجدولة (بتوقيت القاهرة):\n" + rows.map((r, i) => `${i + 1}. [${Community.cairo(r.at)}] ${r.text.replace(/\s+/g, " ").slice(0, 70)}`).join("\n");
  }

  pollResultsText(c) {
    const block = (p, title) => {
      const pick = (m) => (m && (m.AR || m[""] || Object.values(m)[0])) || "";
      const names = pick(p.options).split("|").map((x) => x.trim()).filter((x) => x);
      const counts = this.counts(p.id);
      let total = 0; for (let i = 0; i < names.length; i++) total += counts[i] || 0;
      let out = `${title}\n❓ ${pick(p.question)}\n`;
      names.forEach((nm, i) => { const n = counts[i] || 0; out += `  ${i + 1}. ${nm}: ${n} (${total ? Math.round(n * 100 / total) : 0}%)\n`; });
      return out + `  المجموع: ${total} صوت`;
    };
    const parts = [];
    if (c.poll && c.poll.id) parts.push(block(c.poll, "📊 التصويت الحالي"));
    const raw = this.get("last_poll");
    if (raw) { try { const lp = JSON.parse(raw); if (!c.poll || lp.id !== c.poll.id) parts.push(block(lp, "📊 آخر تصويت خلص")); } catch {} }
    return parts.length ? parts.join("\n\n") : "مفيش تصويت حالي ولا قديم.";
  }

  summary(c) {
    const t = (m) => Object.entries(m || {}).map(([k, v]) => `  ${k || "default"}: ${v}`).join("\n") || "  (none)";
    let out = "اللي ظاهر في اللانشر دلوقتي:\n📰 الخبر" + (c.id ? " (#" + c.id + ")" : "") + ":\n" + t(c.text);
    out += "\n🔗 الأزرار:" + ((c.links || []).length ? "" : " (مفيش)");
    (c.links || []).forEach((l, i) => { out += `\n  ${i + 1}. ${l.url}` + (Object.keys(l.label || {}).length ? "\n" + t(l.label).replace(/^/gm, "  ") : "  (automatic text)"); });
    out += "\n🗳 التصويت: " + (c.poll ? "\n" + t(c.poll.question) + "\n" + t(c.poll.options) : "(مفيش)");
    out += "\n💬 الاقتراحات: " + (c.feedback && c.feedback.on ? "شغالة" : "مقفولة");
    out += "\n🖼 الصورة: " + (c.image ? "موجودة" : "مفيش");
    return out.slice(0, 3900);
  }

  // ---- Flux 04/12/2026 v1.5 bot UX: inline menu + guided steps (kv "ui_state" {step, draft, at}, 30 min) + undo (kv "ui_undo", 10 min) ----
  uiGet() {
    const raw = this.get("ui_state");
    if (!raw) return null;
    try { const s = JSON.parse(raw); if (s && s.step && Date.now() - s.at < 30 * 60000) return s; } catch {}
    this.uiDel("ui_state");
    return null;
  }
  uiSet(step, draft) { const s = { step, draft: draft || {}, at: Date.now() }; this.set("ui_state", JSON.stringify(s)); return s; }
  uiClear() { this.uiDel("ui_state"); }
  uiDel(k) { this.sql.exec(`DELETE FROM kv WHERE k = ?`, k); }
  undoGet() {
    const raw = this.get("ui_undo");
    if (!raw) return null;
    try { const u = JSON.parse(raw); if (Date.now() - u.at < 10 * 60000) return u; } catch {}
    this.uiDel("ui_undo");
    return null;
  }

  // Edit the menu message in place when we have its id (a button press); otherwise (or when Telegram refuses) send a new one.
  // Flux 06/12/2026 v1.5 bot 2: with a photo (a Telegram file id or a URL) the preview goes as a picture with the text
  // under it and the buttons; a photo message can not be edited into text, so the next screen comes as a new message.
  async uiShow(mid, text, rows, photo) {
    const chat = this.get("owner_chat"), markup = { inline_keyboard: rows };
    if (photo) {
      if (text.length <= 1000) {
        const r = await this.tg("sendPhoto", { chat_id: chat, photo, caption: text, reply_markup: markup });
        if (r && r.ok) return;
      } else {
        await this.tg("sendPhoto", { chat_id: chat, photo, caption: "👀 الصورة" });
      }
    }
    if (mid) {
      const r = await this.tg("editMessageText", { chat_id: chat, message_id: mid, text: text.slice(0, 4000), reply_markup: markup });
      if (!r || r.ok !== false || /not modified/i.test(r.description || "")) return;
    }
    await this.tg("sendMessage", { chat_id: chat, text: text.slice(0, 4000), reply_markup: markup });
  }
  async uiMenu(mid, note) { await this.uiShow(mid, (note || "") + this.menuText(), MENU_ROWS); }

  // Flux 06/12/2026 v1.5 bot 2: the main menu says what is on show now, at a glance.
  menuText() {
    const c = this.editableCfg();
    const cur = pickAr(c.text).replace(/\s+/g, " ").slice(0, 60);
    const unread = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback WHERE seen IS NULL OR seen = 0`).one().n;
    const sched = this.sql.exec(`SELECT COUNT(*) AS n FROM sched`).one().n;
    return "أهلاً 👋\n\n" + (cur ? `${KINDS[c.kind || ""].split(" ")[0]} الخبر دلوقتي: ${cur}${c.image ? " 🖼" : ""}` : "📰 مفيش خبر ظاهر دلوقتي")
      + `\n📊 التصويت: ${c.poll ? "شغال" : "مفيش"}` + `\n💬 اقتراحات جديدة: ${unread}` + (sched ? `\n🗓 مجدولة: ${sched}` : "")
      + "\n\nعايز تعمل إيه؟ دوس على زرار 👇";
  }

  // Once (lazily, or when the bot is connected): the command list and the webhook's allowed updates (buttons are callback_query).
  async uiInit(origin) {
    if (this.get("ui_init") === "1") return;
    const chat = this.get("owner_chat"), secret = this.get("hook_secret");
    const a = await this.tg("setMyCommands", { commands: UI_COMMANDS, scope: { type: "chat", chat_id: Number(chat) } });
    const b = await this.tg("setWebhook", { url: `${origin}/v1/telegram`, secret_token: secret, allowed_updates: ["message", "callback_query"] });
    if (a && a.ok && b && b.ok) this.set("ui_init", "1");
  }

  static cairoNow() {
    const [dd, tt] = Community.cairo(Date.now()).split(" "), [y, mo, d] = dd.split("-").map(Number), [h, mi] = tt.split(":").map(Number);
    return { y, mo, d, h, mi };
  }
  static addDays(p, n) { const t = new Date(Date.UTC(p.y, p.mo - 1, p.d + n)); return { y: t.getUTCFullYear(), mo: t.getUTCMonth() + 1, d: t.getUTCDate() }; }

  // The message + buttons for a step (used when a step starts and when a stray text/old button needs a re-prompt).
  render(st) {
    const d = st.draft || {}, X = [btn("❌ إلغاء", "x")], snip = (t) => String(t || "").replace(/\s+/g, " ").slice(0, 80);
    switch (st.step) {
      case "news_text": {
        const tp = d.tpl && TEMPLATES[d.tpl];
        return { text: (tp ? KINDS[tp.kind] + "\nاكتب الخبر وابعته. مثال تنسخه وتعدّله:\n\n" + tp.ex
          : "📰 اكتب نص الخبر وابعته.") + "\n\nعربي أو إنجليزي، والبوت بيترجمه لكل اللغات.", kb: [X] };
      }
      case "news_kind": return { text: "🏷 نوع الخبر إيه؟ (بيبان في اللانشر بأيقونة ولون)", kb: [
        [btn(KINDS[""], "k:"), btn(KINDS.update, "k:update")], [btn(KINDS.event, "k:event"), btn(KINDS.maint, "k:maint")], [btn(KINDS.warn, "k:warn")], X] };
      case "news_link": return { text: "🔗 ابعت لينك التحميل (يبدأ بـ https://).\nهيبقى أول زرار في الخبر.", kb: [[btn("من غير زرار", "nl:n")], X] };
      case "link_url": return { text: `🔗 الزرار ${d.idx + 1}: ابعت اللينك (يبدأ بـ https://).`, kb: [X] };
      case "link_label": return { text: `🏷 اكتب الكلمة اللي على الزرار (مثلاً: تحميل، التيليجرام).\nأو دوس «تلقائي».`, kb: [[btn("تلقائي", "ll:a")], X] };
      case "img_set": return { text: "🖼 ابعتلي الصورة الجديدة (كصورة عادية مش ملف).", kb: [X] };
      case "tr_text": return { text: `🌍 ${LANG_NAMES[d.lang] || d.lang}:\n\n${d.cur || "(مفيش)"}\n\nاكتب الترجمة الصح وابعتها.`, kb: [X] };
      case "fb_prompt": return { text: "💬 اكتب السؤال اللي بيظهر فوق خانة الاقتراحات (مثلاً: عايز إيه في التحديث الجاي؟).", kb: [X] };
      case "edit_text": return { text: "✏️ ده الخبر اللي ظاهر دلوقتي:\n\n" + d.cur + "\n\nاكتب النص الجديد وابعته.", kb: [X] };
      case "arch_text": return { text: "✏️ ده الخبر القديم:\n\n" + d.cur + "\n\nاكتب النص الجديد وابعته.", kb: [X] };
      case "sched_text": return { text: "⏰ اكتب نص الخبر اللي عايزه يتنشر في ميعاد، وابعته.", kb: [[btn("🗓 شوف المجدولة", "sl")], X] };
      case "poll_q": return { text: "📊 اكتب سؤال التصويت وابعته.\nمثال: أحسن لون؟", kb: [X] };
      case "poll_opts": {
        const n = (d.opts || []).length;
        const list = (d.opts || []).map((o, i) => `${i + 1}. ${o}`).join("\n");
        const ask = n === 0 ? "ابعت الاختيار الأول." : n === 1 ? "ابعت الاختيار التاني." : n >= 10 ? "" : "ابعت اختيار تاني، أو دوس ✅ خلصت.";
        return { text: `❓ ${d.q}\n\n${list ? list + "\n\n" : ""}${ask}`, kb: n >= 2 ? [[btn("✅ خلصت", "pd")], X] : [X] };
      }
      case "news_img": return { text: "🖼 تضيف صورة للخبر؟", kb: [[btn("🖼 أيوه", "img:y"), btn("لأ، كمل", "img:n")], X] };
      case "news_img_wait": return { text: "🖼 ابعتلي الصورة دلوقتي (كصورة عادية مش ملف).", kb: [[btn("لأ، كمل", "img:n")], X] };
      case "sched_time": return { text: "⏰ إمتى تنشره؟\n\n«" + snip(d.text) + "»", kb: [[btn("بعد ساعة", "t:1h")], [btn("النهارده 9 بالليل", "t:t9")],
        [btn("بكرة 10 الصبح", "t:b10")], [btn("بكرة 9 بالليل", "t:b9")], [btn("وقت تاني", "t:o")], X] };
      case "sched_day": {
        const now = Community.cairoNow(), rows = [];
        for (let i = 0; i < 7; i += 2) {
          rows.push([i, i + 1].filter((j) => j < 7).map((j) => { const p = Community.addDays(now, j);
            const wd = new Intl.DateTimeFormat("ar-EG", { weekday: "long", timeZone: "UTC" }).format(Date.UTC(p.y, p.mo - 1, p.d));
            return btn((j === 0 ? "النهارده" : j === 1 ? "بكرة" : wd) + ` ${p.d}/${p.mo}`, "d:" + j); }));
        }
        return { text: "📅 اختار اليوم:", kb: [...rows, X] };
      }
      case "sched_hour": {
        const rows = [];
        for (let h = 0; h < 24; h += 6) rows.push([0, 1, 2, 3, 4, 5].map((k) => { const x = String(h + k).padStart(2, "0"); return btn(x, "h:" + x); }));
        return { text: "🕐 اختار الساعة (بتوقيت القاهرة، من 00 لـ 23):", kb: [...rows, X] };
      }
      case "sched_min": return { text: "🕐 اختار الدقايق:", kb: [["00", "15", "30", "45"].map((x) => btn(x, "mi:" + x)), X] };
      case "confirm": {
        const c = this.editableCfg();
        const links = (c.links || []).map((l) => `🔗 ${pickAr(l.label) || "زرار تلقائي"} ← ${l.url}`).join("\n");
        let text, ok = "✅ انشر", chg = "✏️ غيّر النص";
        if (d.mode === "news") {
          const dl = d.link ? `🔗 ${(d.tpl && TEMPLATES[d.tpl] && TEMPLATES[d.tpl].label) || "تحميل"} ← ${d.link}\n` : "";
          text = "👀 ده اللي اللاعبين هيشوفوه:\n\n" + KINDS[d.kind || ""] + "\n" + d.text + "\n\n" + (d.image ? "🖼 معاه الصورة دي" : c.image ? "🖼 الصورة الحالية هتفضل" : "🖼 من غير صورة")
            + (dl || links ? "\n" + dl + links : "") + "\n\nتنشره دلوقتي، ولا تجدوله؟";
          return { text, kb: [[btn("✅ انشر دلوقتي", "ok"), btn("⏰ جدوله", "cs")], [btn("✏️ غيّر النص", "ed"), btn("❌ إلغاء", "x")]], photo: d.fileId || "" };
        } else if (d.mode === "edit") {
          text = "👀 الخبر بعد التعديل:\n\n" + d.text + (links ? "\n\n" + links : "") + "\n\nهيفضل بنفس الرقم (من غير علامة «جديد»). تحفظه؟"; ok = "✅ احفظ التعديل";
        } else if (d.mode === "arch") {
          text = "👀 الخبر القديم بعد التعديل:\n\n" + d.text + "\n\nتحفظه؟"; ok = "✅ احفظ التعديل";
        } else if (d.mode === "sched") {
          text = `⏰ هيتنشر ${Community.cairo(d.at)} (بتوقيت القاهرة):\n\n${d.text}\n\nتأكد؟`; ok = "✅ اجدول";
        } else {
          text = `📊 التصويت:\n❓ ${d.q}\n` + (d.opts || []).map((o, i) => `${i + 1}. ${o}`).join("\n") + "\n\nالأصوات بتبدأ من صفر. تعمله؟";
          ok = "✅ اعمل التصويت"; chg = "✏️ ابدأ من الأول";
        }
        return { text, kb: [[btn(ok, "ok")], [btn(chg, "ed"), btn("❌ إلغاء", "x")]] };
      }
    }
    return { text: this.menuText(), kb: MENU_ROWS };
  }

  archiveView(page, note) {
    const rows = this.archiveRows();
    if (!rows.length) return { text: (note || "") + "🗂 الأرشيف فاضي.", kb: [[btn("⬅️ القائمة", "m")]] };
    const pages = Math.ceil(rows.length / 10), p = Math.min(Math.max(page, 0), pages - 1), kb = [];
    const lines = rows.slice(p * 10, p * 10 + 10).map((r, i) => {
      const n = p * 10 + i + 1; let d = {}; try { d = JSON.parse(r.data); } catch {}
      kb.push([btn("✏️ عدّل " + n, "ae:" + r.id), btn("🗑 احذف " + n, "ad:" + r.id)]);
      return `${n}. [${Community.cairo(r.t)}]${d.image ? " 🖼" : ""} ${pickAr(d.text).replace(/\s+/g, " ").slice(0, 60)}`;
    });
    const nav = []; if (p > 0) nav.push(btn("◀️", "ar:" + (p - 1))); if (p < pages - 1) nav.push(btn("▶️", "ar:" + (p + 1)));
    if (nav.length) kb.push(nav);
    kb.push([btn("⬅️ القائمة", "m")]);
    return { text: (note || "") + `🗂 الأخبار القديمة (الأحدث أول)${pages > 1 ? ` - صفحة ${p + 1}/${pages}` : ""}:\n\n` + lines.join("\n"), kb };
  }

  schedView(note) {
    const rows = this.sql.exec(`SELECT id, at, text FROM sched ORDER BY at`).toArray();
    const kb = rows.map((r, i) => [btn(`❌ الغي ${i + 1}`, "sc:" + r.id)]);
    kb.push([btn("⏰ جدولة جديدة", "s"), btn("⬅️ القائمة", "m")]);
    return { text: (note || "") + (rows.length ? "🗓 الأخبار المجدولة (بتوقيت القاهرة):\n\n" + rows.map((r, i) => `${i + 1}. [${Community.cairo(r.at)}] ${r.text.replace(/\s+/g, " ").slice(0, 60)}`).join("\n") : "🗓 مفيش أخبار مجدولة."), kb };
  }

  // A typed message while a guided step waits (the text is the answer), or the stray text for a button-only step.
  async uiText(st, text) {
    const d = st.draft, t = text.trim();
    const go = async (step, pre) => { if (step === "confirm") d.ready = true; const s = this.uiSet(step, d); const v = this.render(s); await this.uiShow(0, (pre || "") + v.text, v.kb, v.photo); };
    switch (st.step) {
      case "news_text": case "edit_text": case "arch_text": case "sched_text":
        d.text = t.slice(0, st.step === "sched_text" ? 1500 : 3000);
        if (st.step === "news_text" && !d.ready) { // Flux 06/12/2026 v1.5 bot 2: template link, then the kind, then the picture
          const tp = d.tpl && TEMPLATES[d.tpl];
          return go(tp && tp.link && d.link === undefined ? "news_link" : d.kind === undefined ? "news_kind" : "news_img");
        }
        return go(d.ready || st.step === "edit_text" || st.step === "arch_text" ? "confirm" : st.step === "news_text" ? "news_img" : "sched_time");
      // Flux 06/12/2026 v1.5 bot 2 ----
      case "news_link":
        if (!/^https?:\/\/\S+$/.test(t)) return go("news_link", "ده مش لينك 🤔 لازم يبدأ بـ https://\n\n");
        d.link = t.slice(0, 500); return go(d.ready ? "confirm" : d.kind === undefined ? "news_kind" : "news_img");
      case "link_url":
        if (!/^https?:\/\/\S+$/.test(t)) return go("link_url", "ده مش لينك 🤔 لازم يبدأ بـ https://\n\n");
        d.url = t.slice(0, 500); return go("link_label");
      case "link_label": return this.uiSaveLink(d, t.slice(0, 40), 0);
      case "tr_text": {
        const c = this.editableCfg(), prev = JSON.parse(JSON.stringify(c));
        if (!Object.keys(c.text || {}).length) { this.uiClear(); return this.uiMenu(0, "مفيش خبر ظاهر دلوقتي 🤷\n\n"); }
        c.text[d.lang] = t.slice(0, 3000); this.saveCfg(c); this.uiClear(); this.undoCfg(prev, c);
        const v = this.trView(`✅ ترجمة ${LANG_NAMES[d.lang] || d.lang} اتصلّحت.\n\n`); return this.uiShow(0, v.text, v.kb);
      }
      case "fb_prompt": {
        const c = this.editableCfg(); c.feedback = c.feedback || { on: false, prompt: {} };
        await this.tell("⏳ بترجم...");
        c.feedback.prompt = await this.translateAll(t.slice(0, 200)); this.saveCfg(c); this.uiClear();
        const v = this.cfView("✅ السؤال اتحط واتترجم.\n\n"); return this.uiShow(0, v.text, v.kb);
      }
      case "img_set": return go("img_set", "ابعتلي صورة، مش كلام 🙂\n\n");
      case "poll_q": d.q = t.replace(/\|/g, "/").slice(0, 200); d.opts = []; return go("poll_opts");
      case "poll_opts": d.opts = (d.opts || []).concat(t.replace(/\|/g, "/").slice(0, 100)); return go(d.opts.length >= 10 ? "confirm" : "poll_opts");
      case "news_img_wait": return go("news_img_wait", "ابعتلي صورة، أو دوس «لأ، كمل» 👇\n\n");
      default: return go(st.step, "دوس على واحد من الزراير اللي تحت 👇\n\n");
    }
  }

  async uiPhoto(st, fileId) {
    let r; try { r = await this.storeImage(fileId); } catch (e) { r = { error: "x" }; }
    if (r.error) { const v = this.render(st); await this.uiShow(0, "⚠️ الصورة ماتحفظتش (لازم تكون صورة عادية أصغر من 1.5 ميجا، مش ملف). ابعتها تاني أو دوس «لأ، كمل» 👇\n\n" + v.text, v.kb, v.photo); return; }
    if (st.step === "img_set") { // Flux 06/12/2026 v1.5 bot 2: the picture of the news on show, changed from the picture screen
      const c = this.editableCfg(), prev = JSON.parse(JSON.stringify(c));
      c.image = r.v; this.saveCfg(c); this.gcImages(c); this.uiClear(); this.undoCfg(prev, c);
      const v = this.imView("✅ الصورة اتغيّرت.\n\n"); await this.uiShow(0, v.text, v.kb, v.photo); return;
    }
    st.draft.image = r.v; st.draft.fileId = fileId; st.draft.ready = true;
    const s = this.uiSet("confirm", st.draft), v = this.render(s);
    await this.uiShow(0, v.text, v.kb, v.photo);
  }

  // A text message from the owner. Returns true when the UI handled it (menu, guided step, bare command), false to run the old command path.
  async uiMessage(text) {
    const raw = text.trim(), low = raw.toLowerCase().replace(/@\w+$/, "");
    if (MENU_WORDS.includes(low)) { this.uiClear(); await this.uiMenu(0); return true; }
    const al = Community.alias(raw), first = al.split(/\s+/)[0].toLowerCase().replace(/@.*$/, "");
    const st = this.uiGet();
    if (st && !raw.startsWith("/")) { await this.uiText(st, raw); return true; }
    if (!KNOWN_CMDS.has(first)) { this.uiClear(); await this.uiMenu(0, raw.startsWith("/") ? "مش فاهم الأمر ده 🤔 اختار من هنا:\n\n" : ""); return true; }
    this.uiClear();
    const bare = al.trim().split(/\s+/).length === 1, start = async (step, draft) => { const v = this.render(this.uiSet(step, draft)); await this.uiShow(0, v.text, v.kb, v.photo); return true; };
    if (bare && first === "/news") return start("news_text", { mode: "news" });
    if (bare && first === "/schedule") return start("sched_text", { mode: "sched" });
    if (bare && first === "/poll") return start("poll_q", { mode: "poll" });
    if (low === "/archive") { const v = this.archiveView(0); await this.uiShow(0, v.text, v.kb, v.photo); return true; }
    if (low === "/stats") { await this.uiShow(0, await this.statsText(), [[btn("🔄 حدّث", "st")], [btn("⬅️ القائمة", "m")]]); return true; } // Flux 06/12/2026 v1.5 bot 2
    return false;
  }

  // A button press from the owner (callback_query). The spinner is always answered first; "ok" says it is working.
  async uiCallback(cb) {
    const data = String(cb.data || ""), mid = cb.message.message_id, [k, arg, arg2] = data.split(":");
    let toast = "";
    if (k === "ok") toast = "⏳ ثانية واحدة...";
    if (k === "u" && !this.undoGet()) toast = "الوقت خلص ⏳";
    await this.tg("answerCallbackQuery", { callback_query_id: cb.id, text: toast || undefined });
    try { await this.uiDo(k, arg, mid, arg2); } catch (e) {
      await this.uiShow(mid, "⚠️ حصلت مشكلة صغيرة. دوس «القائمة» وجرّب تاني 👇", [[btn("⬅️ القائمة", "m")]]);
    }
  }

  async uiDo(k, arg, mid, arg2) {
    const st = this.uiGet(), back = [[btn("⬅️ القائمة", "m")]];
    const show = async (v, pre) => this.uiShow(mid, (pre || "") + v.text, v.kb, v.photo);
    const begin = async (step, draft) => show(this.render(this.uiSet(step, draft)));
    const go = async (step, pre) => { if (step === "confirm") st.draft.ready = true; await show(this.render(this.uiSet(step, st.draft)), pre); };
    // a button of a step that is not the current one (old message / expired): re-show where we are
    const need = async (...steps) => {
      if (st && steps.includes(st.step)) return true;
      if (st) await show(this.render(st), "الزرار ده قديم، كمّل من هنا 👇\n\n"); else await this.uiMenu(mid, "⌛ الوقت خلص. ابدأ من أول:\n\n");
      return false;
    };
    const at = async (ms, again) => {
      if (ms === null) { await go("sched_hour", "الساعة دي مش موجودة في اليوم ده (تغيير التوقيت). اختار ساعة تانية 👇\n\n"); return; }
      if (ms <= Date.now()) { await go(again, "الميعاد ده عدّى ⏪ اختار ميعاد جاي 👇\n\n"); return; }
      st.draft.at = ms; await go("confirm");
    };
    switch (k) {
      case "m": this.uiClear(); return this.uiMenu(mid);
      case "x": this.uiClear(); return this.uiMenu(mid, "❌ اتلغى. مفيش حاجة اتغيرت.\n\n");
      case "all": return this.uiShow(mid, HELP, back);
      case "n": return begin("news_text", { mode: "news" });
      case "en": {
        const c = this.editableCfg();
        if (!Object.keys(c.text || {}).length) return this.uiShow(mid, "مفيش خبر ظاهر دلوقتي 🤷\nابدأ بخبر جديد 👇", [[btn("📰 خبر جديد", "n")], ...back]);
        return begin("edit_text", { mode: "edit", cur: pickAr(c.text).slice(0, 1500) });
      }
      case "ar": { const v = this.archiveView(parseInt(arg, 10) || 0); return this.uiShow(mid, v.text, v.kb, v.photo); }
      case "ae": {
        const r = this.sql.exec(`SELECT data FROM archive WHERE id = ?`, Number(arg)).toArray();
        if (!r.length) { const v = this.archiveView(0, "الخبر ده مش موجود (اتحذف قبل كده).\n\n"); return this.uiShow(mid, v.text, v.kb, v.photo); }
        let d = {}; try { d = JSON.parse(r[0].data); } catch {}
        return begin("arch_text", { mode: "arch", aid: Number(arg), cur: pickAr(d.text).slice(0, 1500) });
      }
      case "ad": {
        const r = this.sql.exec(`SELECT data FROM archive WHERE id = ?`, Number(arg)).toArray();
        if (!r.length) { const v = this.archiveView(0, "الخبر ده مش موجود (اتحذف قبل كده).\n\n"); return this.uiShow(mid, v.text, v.kb, v.photo); }
        let d = {}; try { d = JSON.parse(r[0].data); } catch {}
        return this.uiShow(mid, "🗑 متأكد إنك عايز تحذف الخبر ده؟\n\n" + pickAr(d.text).slice(0, 300), [[btn("🗑 أيوه احذف", "ay:" + arg), btn("لأ", "ar:0")]]);
      }
      case "ay": {
        const row = this.sql.exec(`SELECT id, t, data FROM archive WHERE id = ?`, Number(arg)).toArray();
        this.sql.exec(`DELETE FROM archive WHERE id = ?`, Number(arg)); // Flux 06/12/2026 v1.5 bot 2: pictures stay until the undo time passes
        if (!row.length) { const v = this.archiveView(0, "الخبر ده مش موجود (اتحذف قبل كده).\n\n"); return this.uiShow(mid, v.text, v.kb); }
        this.set("ui_undo", JSON.stringify({ at: Date.now(), type: "arch", row: row[0] }));
        const v = this.archiveView(0, "🗑 اتحذف.\n\n"); return this.uiShow(mid, v.text, [[btn("↩️ رجّعه", "u")], ...v.kb]);
      }
      case "s": return begin("sched_text", { mode: "sched" });
      case "sl": { const v = this.schedView(); return this.uiShow(mid, v.text, v.kb, v.photo); }
      case "sc": {
        const r = this.sql.exec(`SELECT at, text FROM sched WHERE id = ?`, Number(arg)).toArray();
        if (!r.length) { const v = this.schedView("الجدولة دي مش موجودة (اتلغت أو اتنشرت).\n\n"); return this.uiShow(mid, v.text, v.kb, v.photo); }
        return this.uiShow(mid, `❌ متأكد إنك عايز تلغي الخبر ده؟\n[${Community.cairo(r[0].at)}] ${r[0].text.slice(0, 200)}`, [[btn("❌ أيوه الغي", "sk:" + arg), btn("لأ", "sl")]]);
      }
      case "sk": {
        const row = this.sql.exec(`SELECT * FROM sched WHERE id = ?`, Number(arg)).toArray();
        this.sql.exec(`DELETE FROM sched WHERE id = ?`, Number(arg));
        if (row.length) this.set("ui_undo", JSON.stringify({ at: Date.now(), type: "sched", row: row[0] })); // Flux 06/12/2026 v1.5 bot 2
        const v = this.schedView("❌ اتلغت.\n\n"); return this.uiShow(mid, v.text, [[btn("↩️ رجّعها", "u")], ...v.kb]);
      }
      case "p": return begin("poll_q", { mode: "poll" });
      case "res": return this.uiShow(mid, this.pollResultsText(this.editableCfg()).slice(0, 3900), back);
      case "pd": if (!(await need("poll_opts"))) return; if ((st.draft.opts || []).length < 2) return show(this.render(st), "لازم اختيارين على الأقل 👇\n\n"); return go("confirm");
      case "img": if (!(await need("news_img", "news_img_wait"))) return; return arg === "y" ? go("news_img_wait") : go("confirm");
      case "t": {
        if (!(await need("sched_time"))) return;
        if (arg === "o") return go("sched_day");
        const n = Community.cairoNow(), tm = arg === "t9" ? [0, 21] : arg === "b10" ? [1, 10] : arg === "b9" ? [1, 21] : null;
        if (!tm) return at(Date.now() + 3600000, "sched_time");
        const p = Community.addDays(n, tm[0]);
        return at(Community.cairoToUtc(p.y, p.mo, p.d, tm[1], 0), "sched_time");
      }
      case "d": if (!(await need("sched_day"))) return; st.draft.day = Community.addDays(Community.cairoNow(), Math.min(Math.max(parseInt(arg, 10) || 0, 0), 6)); return go("sched_hour");
      case "h": if (!(await need("sched_hour"))) return; st.draft.hour = Math.min(Math.max(parseInt(arg, 10) || 0, 0), 23); return go("sched_min");
      case "mi": {
        if (!(await need("sched_min"))) return;
        const p = st.draft.day;
        return at(Community.cairoToUtc(p.y, p.mo, p.d, st.draft.hour, Math.min(Math.max(parseInt(arg, 10) || 0, 0), 59)), "sched_day");
      }
      case "ed": {
        if (!(await need("confirm"))) return;
        const m = st.draft.mode;
        if (m === "poll") return begin("poll_q", { mode: "poll" });
        return go(m === "news" ? "news_text" : m === "edit" ? "edit_text" : m === "arch" ? "arch_text" : "sched_text");
      }
      case "ok": if (!(await need("confirm"))) return; return this.uiConfirm(st, mid);
      case "u": return this.uiUndo(mid);
      // ---- Flux 06/12/2026 v1.5 bot 2 ----
      case "nm": this.uiClear(); return this.uiShow(mid, "🗞 الأخبار: اختار 👇", NEWS_ROWS);
      case "tp": return this.uiShow(mid, "🧩 اختار القالب، والبوت يكمّل معاك 👇", [[btn(KINDS.update, "tq:update"), btn(KINDS.event, "tq:event")],
        [btn(KINDS.maint, "tq:maint"), btn(KINDS.warn, "tq:warn")], [btn("⬅️ القائمة", "m")]]);
      case "tq": { const tp = TEMPLATES[arg]; if (!tp) return this.uiMenu(mid); return begin("news_text", { mode: "news", tpl: arg, kind: tp.kind }); }
      case "k": if (!(await need("news_kind"))) return; st.draft.kind = KINDS[arg || ""] ? arg || "" : ""; return go(st.draft.ready ? "confirm" : "news_img");
      case "nl": if (!(await need("news_link"))) return; st.draft.link = ""; return go(st.draft.ready ? "confirm" : st.draft.kind === undefined ? "news_kind" : "news_img");
      case "cs": { // the preview's "schedule it": the news text goes to the schedule steps (kind kept)
        if (!(await need("confirm"))) return;
        return begin("sched_time", { mode: "sched", text: st.draft.text.slice(0, 1500), kind: st.draft.kind || "" });
      }
      case "ty": {
        const c = this.editableCfg();
        if (!Object.keys(c.text || {}).length) return this.uiShow(mid, "مفيش خبر ظاهر دلوقتي 🤷", [[btn("📰 خبر جديد", "n")], [btn("⬅️ الأخبار", "nm")]]);
        return this.uiShow(mid, `🏷 نوع الخبر دلوقتي: ${KINDS[c.kind || ""]}\nاختار النوع الجديد 👇`, [[btn(KINDS[""], "tk:"), btn(KINDS.update, "tk:update")],
          [btn(KINDS.event, "tk:event"), btn(KINDS.maint, "tk:maint")], [btn(KINDS.warn, "tk:warn")], [btn("⬅️ الأخبار", "nm")]]);
      }
      case "tk": { const c = this.editableCfg(); c.kind = KINDS[arg || ""] ? arg || "" : ""; this.saveCfg(c);
        return this.uiShow(mid, `✅ النوع بقى: ${KINDS[c.kind]}`, NEWS_ROWS); }
      case "lk": { const v = this.lkView(); return this.uiShow(mid, v.text, v.kb); }
      case "la": { const c = this.editableCfg(); if ((c.links || []).length >= 4) { const v = this.lkView("فيه 4 زراير، ده الأقصى. احذف واحد الأول.\n\n"); return this.uiShow(mid, v.text, v.kb); }
        return begin("link_url", { mode: "link", idx: (c.links || []).length }); }
      case "le": { const c = this.editableCfg(), i = parseInt(arg, 10); if (!(i >= 0 && i < (c.links || []).length)) { const v = this.lkView(); return this.uiShow(mid, v.text, v.kb); }
        return begin("link_url", { mode: "link", idx: i }); }
      case "ll": if (!(await need("link_label"))) return; return this.uiSaveLink(st.draft, "", mid);
      case "ld": {
        const c = this.editableCfg(), i = parseInt(arg, 10);
        if (!(i >= 0 && i < (c.links || []).length)) { const v = this.lkView(); return this.uiShow(mid, v.text, v.kb); }
        const prev = JSON.parse(JSON.stringify(c)); c.links.splice(i, 1); this.saveCfg(c); this.undoCfg(prev, c);
        const v = this.lkView("🗑 الزرار اتشال.\n\n"); return this.uiShow(mid, v.text, [[btn("↩️ رجّعه", "u")], ...v.kb]);
      }
      case "im": { const v = this.imView(); return this.uiShow(mid, v.text, v.kb, v.photo); }
      case "is": return begin("img_set", { mode: "img" });
      case "iy": {
        const c = this.editableCfg(); if (!c.image) { const v = this.imView(); return this.uiShow(mid, v.text, v.kb); }
        const prev = JSON.parse(JSON.stringify(c)); c.image = ""; this.saveCfg(c); this.undoCfg(prev, c); // gc waits: the undo may bring it back
        return this.uiShow(mid, "🗑 الصورة اتشالت.", [[btn("↩️ رجّعها", "u")], [btn("⬅️ الأخبار", "nm")]]);
      }
      case "trv": { const v = this.trView(); return this.uiShow(mid, v.text, v.kb); }
      case "tl": {
        const c = this.editableCfg(), lang = arg === "EN" ? "" : arg || "";
        if (!(lang in LANG_NAMES)) { const v = this.trView(); return this.uiShow(mid, v.text, v.kb); }
        return begin("tr_text", { mode: "tr", lang, cur: ((c.text || {})[lang] || (c.text || {})[""] || "").slice(0, 1500) });
      }
      case "sh": {
        const c = this.editableCfg(), origin = this.get("origin");
        const photo = c.image && origin ? `${origin}/v1/news/image?v=${c.image}` : "";
        return this.uiShow(mid, (KINDS[c.kind || ""] + "\n" + this.summary(c)).slice(0, photo ? 1000 : 3900), [[btn("⬅️ الأخبار", "nm")]], photo);
      }
      case "cl": return this.uiShow(mid, "🧹 متأكد؟ الخبر هيختفي من اللانشر (ويروح الأرشيف).", [[btn("🧹 أيوه امسح", "cy"), btn("لأ", "nm")]]);
      case "cy": {
        const c = this.editableCfg(), prev = JSON.parse(JSON.stringify(c));
        if (!Object.keys(c.text || {}).length) return this.uiShow(mid, "مفيش خبر ظاهر أصلاً 🤷", NEWS_ROWS);
        if (!c.id) c.id = this.nextId();
        this.archivePush(c); if (c.poll) this.set("last_poll", JSON.stringify(c.poll));
        const fresh = { text: {}, links: [], poll: null, feedback: c.feedback || { on: false, prompt: {} }, image: "", id: 0, t: 0, kind: "" };
        this.saveCfg(fresh);
        this.set("ui_undo", JSON.stringify({ at: Date.now(), prev, expect: 0, archivedId: c.id }));
        return this.uiShow(mid, "🧹 الخبر اتمسح ومفيش حاجة ظاهرة دلوقتي.", [[btn("↩️ رجّعه", "u")], [btn("⬅️ القائمة", "m")]]);
      }
      case "pm": { const c = this.editableCfg();
        return this.uiShow(mid, "📊 التصويت: " + (c.poll ? "شغال ✅\n❓ " + pickAr(c.poll.question) : "مفيش تصويت دلوقتي"), [[btn("📊 تصويت جديد", "p"), btn("📈 النتائج", "res")],
          ...(c.poll ? [[btn("🛑 اقفل التصويت", "pe")]] : []), [btn("⬅️ القائمة", "m")]]); }
      case "pe": return this.uiShow(mid, "🛑 تقفل التصويت؟ (الأصوات بتفضل في النتائج)", [[btn("🛑 أيوه اقفله", "py"), btn("لأ", "pm")]]);
      case "py": {
        const c = this.editableCfg(), prev = JSON.parse(JSON.stringify(c));
        if (c.poll) this.set("last_poll", JSON.stringify(c.poll)); c.poll = null; this.saveCfg(c); this.undoCfg(prev, c);
        return this.uiShow(mid, "🛑 التصويت اتقفل. نتايجه في «📈 النتائج».", [[btn("↩️ رجّعه", "u")], [btn("⬅️ القائمة", "m")]]);
      }
      case "fb": { const v = this.fbView(parseInt(arg, 10) || 0); return this.uiShow(mid, v.text, v.kb); }
      case "fs": { this.sql.exec(`UPDATE feedback SET seen = 1 WHERE id = ?`, Number(arg)); const v = this.fbView(parseInt(arg2, 10) || 0); return this.uiShow(mid, v.text, v.kb); }
      case "fa": { this.sql.exec(`UPDATE feedback SET seen = 1`); const v = this.fbView(0, "✅ كله اتعلّم إنه اتقرا.\n\n"); return this.uiShow(mid, v.text, v.kb); }
      case "fx": {
        const r = this.sql.exec(`SELECT * FROM feedback WHERE id = ?`, Number(arg)).toArray();
        if (r.length) { this.sql.exec(`DELETE FROM feedback WHERE id = ?`, Number(arg)); this.set("ui_undo", JSON.stringify({ at: Date.now(), type: "fb", row: r[0] })); }
        const v = this.fbView(parseInt(arg2, 10) || 0, "🗑 الاقتراح اتحذف.\n\n"); return this.uiShow(mid, v.text, [[btn("↩️ رجّعه", "u")], ...v.kb]);
      }
      case "st": return this.uiShow(mid, await this.statsText(), [[btn("🔄 حدّث", "st")], [btn("⬅️ القائمة", "m")]]);
      case "cf": { this.uiClear(); const v = this.cfView(); return this.uiShow(mid, v.text, v.kb); }
      case "ft": { const c = this.editableCfg(); c.feedback = c.feedback || { on: false, prompt: {} }; c.feedback.on = !c.feedback.on; this.saveCfg(c);
        const v = this.cfView(c.feedback.on ? "✅ خانة الاقتراحات اتفتحت في اللانشر.\n\n" : "🔒 خانة الاقتراحات اتقفلت.\n\n"); return this.uiShow(mid, v.text, v.kb); }
      case "fp": return begin("fb_prompt", { mode: "fbp" });
    }
    return this.uiMenu(mid);
  }

  // ✅ pressed: do it with the same paths as the typed commands (publish(), archive update, sched insert, newPoll()).
  async uiConfirm(st, mid) {
    const d = st.draft, back = [[btn("⬅️ القائمة", "m")]], undoRows = [[btn("↩️ رجّع اللي كان قبله", "u")], ...back];
    const c = this.editableCfg(), hasText = Object.keys(c.text || {}).length > 0;
    if (d.mode === "news" || d.mode === "edit") {
      if (d.mode === "edit" && !hasText) { this.uiClear(); return this.uiShow(mid, "مفيش خبر ظاهر دلوقتي 🤷 ابدأ بخبر جديد 👇", [[btn("📰 خبر جديد", "n")], ...back]); }
      if (d.mode === "news" && hasText && !c.id) c.id = this.nextId(); // the id the archived copy gets (undo removes it)
      const prev = JSON.parse(JSON.stringify(c));
      if (d.mode === "news") {
        await this.publish(c, d.text, d.kind || ""); if (d.image) c.image = d.image;
        if (d.link) { // Flux 06/12/2026 v1.5 bot 2: the template's download button goes first (4 at most)
          const label = await this.translateAll((d.tpl && TEMPLATES[d.tpl] && TEMPLATES[d.tpl].label) || "تحميل");
          c.links = [{ url: d.link, label }, ...(c.links || []).filter((l) => l.url !== d.link)].slice(0, 4);
        }
      } else c.text = await this.translateAll(d.text);
      this.saveCfg(c); this.uiClear(); this.gcImages(c);
      this.set("ui_undo", JSON.stringify({ at: Date.now(), prev, expect: c.id || 0, archivedId: d.mode === "news" && hasText ? prev.id : 0 }));
      return this.uiShow(mid, (d.mode === "news" ? "✅ اتنشر! 🎉 واتترجم لـ " + Object.keys(c.text).length + " لغة.\nالخبر القديم راح الأرشيف." : "✅ الخبر اتعدل واتترجم لـ " + Object.keys(c.text).length + " لغة.")
        + "\n\nغلطت؟ تقدر ترجّع اللي كان قبله خلال 10 دقايق 👇", undoRows);
    }
    if (d.mode === "arch") {
      const r = this.sql.exec(`SELECT data FROM archive WHERE id = ?`, d.aid).toArray();
      this.uiClear();
      if (!r.length) { const v = this.archiveView(0, "الخبر ده اتحذف قبل ما تحفظ.\n\n"); return this.uiShow(mid, v.text, v.kb, v.photo); }
      const x = JSON.parse(r[0].data); x.text = await this.translateAll(d.text);
      this.sql.exec(`UPDATE archive SET data = ? WHERE id = ?`, JSON.stringify(x), d.aid);
      const v = this.archiveView(0, "✅ الخبر القديم اتعدل واتترجم.\n\n"); return this.uiShow(mid, v.text, v.kb, v.photo);
    }
    if (d.mode === "sched") {
      if (d.at <= Date.now()) { const v = this.render(this.uiSet("sched_time", d)); return this.uiShow(mid, "الميعاد ده عدّى ⏪ اختار ميعاد جاي 👇\n\n" + v.text, v.kb, v.photo); }
      if (this.sql.exec(`SELECT COUNT(*) AS n FROM sched`).one().n >= 20) { this.uiClear(); const v = this.schedView("فيه 20 خبر مجدول، الغي واحد الأول 👇\n\n"); return this.uiShow(mid, v.text, v.kb, v.photo); }
      this.sql.exec(`INSERT INTO sched (at, text, kind) VALUES (?, ?, ?)`, d.at, d.text.slice(0, 1500), d.kind || ""); this.uiClear();
      const v = this.schedView(`✅ اتجدول ${Community.cairo(d.at)} (القاهرة). بيتنشر في خلال 5 دقايق من الميعاد.\n\n`); return this.uiShow(mid, v.text, v.kb, v.photo);
    }
    await this.newPoll(c, [d.q, ...d.opts]); this.saveCfg(c); this.uiClear();
    return this.uiShow(mid, "✅ التصويت اتعمل واتترجم 📊 (الأصوات بتبدأ من صفر).\nشوف النتايج من «📈 النتائج».", back);
  }

  // ---- Flux 06/12/2026 v1.5 bot 2: screens and helpers ----
  undoCfg(prev, c) { this.set("ui_undo", JSON.stringify({ at: Date.now(), prev, expect: c.id || 0, archivedId: 0 })); }

  async uiSaveLink(d, label, mid) {
    const c = this.editableCfg(), prev = JSON.parse(JSON.stringify(c));
    c.links = c.links || [];
    if (label) await this.tell("⏳ بترجم...");
    const lab = label ? await this.translateAll(label) : {};
    const i = Math.min(d.idx, c.links.length, 3);
    c.links[i] = { url: d.url, label: lab };
    this.saveCfg(c); this.uiClear(); this.undoCfg(prev, c);
    const v = this.lkView("✅ الزرار اتحفظ.\n\n"); return this.uiShow(mid, v.text, v.kb);
  }

  lkView(note) {
    const c = this.editableCfg(), L = c.links || [], kb = [];
    const lines = L.map((l, i) => { kb.push([btn(`✏️ ${i + 1}`, "le:" + i), btn(`🗑 ${i + 1}`, "ld:" + i)]);
      return `${i + 1}. ${pickAr(l.label) || "(نص تلقائي)"} ← ${l.url}`; });
    if (L.length < 4) kb.push([btn("➕ زرار جديد", "la")]);
    kb.push([btn("⬅️ الأخبار", "nm")]);
    return { text: (note || "") + "🔗 زراير الخبر (لحد 4):\n\n" + (lines.join("\n") || "مفيش زراير."), kb };
  }

  imView(note) {
    const c = this.editableCfg(), origin = this.get("origin");
    const kb = [[btn(c.image ? "🖼 غيّر الصورة" : "🖼 حط صورة", "is")], ...(c.image ? [[btn("🗑 شيل الصورة", "iy")]] : []), [btn("⬅️ الأخبار", "nm")]];
    return { text: (note || "") + (c.image ? "🖼 دي صورة الخبر دلوقتي." : "🖼 الخبر من غير صورة."), kb,
      photo: c.image && origin ? `${origin}/v1/news/image?v=${c.image}` : "" };
  }

  trView(note) {
    const c = this.editableCfg(), T = c.text || {}, kb = [];
    if (!Object.keys(T).length) return { text: (note || "") + "مفيش خبر ظاهر دلوقتي 🤷", kb: [[btn("⬅️ الأخبار", "nm")]] };
    const keys = Object.keys(LANG_NAMES), lines = [];
    for (let i = 0; i < keys.length; i += 3) kb.push(keys.slice(i, i + 3).map((k) => btn(LANG_NAMES[k], "tl:" + (k || "EN"))));
    for (const k of keys) lines.push(`• ${LANG_NAMES[k]}: ${String(T[k] || T[""] || "").replace(/\s+/g, " ").slice(0, 45)}${T[k] ? "" : " (زي الإنجليزي)"}`);
    kb.push([btn("⬅️ الأخبار", "nm")]);
    return { text: (note || "") + "🌍 الخبر في كل لغة. دوس على لغة عشان تصلّحها 👇\n\n" + lines.join("\n"), kb };
  }

  fbView(page, note) {
    const total = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback`).one().n;
    const unread = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback WHERE seen IS NULL OR seen = 0`).one().n;
    const c = this.editableCfg(), on = c.feedback && c.feedback.on;
    const head = (note || "") + `💬 الاقتراحات: ${total} (جديد ${unread}) - الخانة ${on ? "مفتوحة ✅" : "مقفولة 🔒"}`;
    if (!total) return { text: head + "\n\nمفيش اقتراحات لسه.", kb: [[btn(on ? "🔒 اقفل الخانة" : "✅ افتح الخانة", "ft")], [btn("⬅️ القائمة", "m")]] };
    const per = 5, pages = Math.ceil(total / per), p = Math.min(Math.max(page, 0), pages - 1);
    const rows = this.sql.exec(`SELECT id, t, lang, version, text, seen FROM feedback ORDER BY id DESC LIMIT ? OFFSET ?`, per, p * per).toArray();
    const kb = [];
    const lines = rows.map((r, i) => { const n = p * per + i + 1;
      kb.push([...(r.seen ? [] : [btn(`✅ ${n} اتقرا`, `fs:${r.id}:${p}`)]), btn(`🗑 ${n}`, `fx:${r.id}:${p}`)]);
      return `${r.seen ? "" : "🆕 "}${n}. [${Community.cairo(r.t)} ${r.lang || "?"} ${r.version || ""}]\n${String(r.text).slice(0, 450)}`; });
    const nav = []; if (p > 0) nav.push(btn("◀️", "fb:" + (p - 1))); if (p < pages - 1) nav.push(btn("▶️", "fb:" + (p + 1)));
    if (nav.length) kb.push(nav);
    if (unread) kb.push([btn("✅ علّم الكل اتقرا", "fa")]);
    kb.push([btn("⬅️ القائمة", "m")]);
    return { text: head + (pages > 1 ? ` - صفحة ${p + 1}/${pages}` : "") + "\n\n" + lines.join("\n\n"), kb };
  }

  cfView(note) {
    const c = this.editableCfg(), on = c.feedback && c.feedback.on;
    return { text: (note || "") + "⚙️ الإعدادات\n\n💬 خانة الاقتراحات في اللانشر: " + (on ? "مفتوحة ✅" : "مقفولة 🔒")
      + "\n❓ سؤالها: " + (pickAr(c.feedback && c.feedback.prompt) || "(العادي)"),
      kb: [[btn(on ? "🔒 اقفل الاقتراحات" : "✅ افتح الاقتراحات", "ft")], [btn("✏️ غيّر سؤال الاقتراحات", "fp")], [btn("📜 كل الأوامر المكتوبة", "all")], [btn("⬅️ القائمة", "m")]] };
  }

  async statsText() {
    let p = null;
    try { if (this.env.PRESENCE) p = await (await this.env.PRESENCE.get(this.env.PRESENCE.idFromName("global")).fetch("https://flux-internal/v1/presence-peek")).json(); } catch (e) { p = null; }
    let out = "📈 الإحصائيات\n\n";
    if (p) {
      const qm = Object.entries(p.qm || {}).map(([k, n]) => `  قايمة ${k}: ${n}`).join("\n");
      const vs = Object.entries(p.versions || {}).sort((a, b) => Number(b[0]) - Number(a[0])).slice(0, 8).map(([k, n]) => `  ${k === "0" ? "قديمة" : k}: ${n}`).join("\n");
      out += `🟢 لاعيبة Flux أونلاين دلوقتي: ${p.online}\n🔎 بيدوروا في Quick Match: ${Object.values(p.qm || {}).reduce((a, b) => a + b, 0)}` + (qm ? "\n" + qm : "")
        + (vs ? "\n📦 النسخ:\n" + vs : "") + "\n\n";
    } else out += "🟢 عدّاد الأونلاين مش بيرد دلوقتي.\n\n";
    const day = Date.now() - 86400000;
    const fb = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback`).one().n, fbd = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback WHERE t > ?`, day).one().n;
    const unread = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback WHERE seen IS NULL OR seen = 0`).one().n;
    out += `💬 الاقتراحات: ${fb} (آخر 24 ساعة ${fbd}، جديد ${unread})\n`;
    const c = this.editableCfg();
    if (c.poll && c.poll.id) { const cnt = this.counts(c.poll.id); out += `📊 أصوات التصويت الحالي: ${Object.values(cnt).reduce((a, b) => a + b, 0)}\n`; }
    const arch = this.sql.exec(`SELECT COUNT(*) AS n FROM archive`).one().n, sched = this.sql.exec(`SELECT COUNT(*) AS n FROM sched`).one().n;
    out += `🗂 أخبار قديمة: ${arch}   🗓 مجدولة: ${sched}\n🕐 ${Community.cairo(Date.now())} (القاهرة)`;
    return out;
  }

  async uiUndo(mid) {
    const u = this.undoGet(), back = [[btn("⬅️ القائمة", "m")]];
    if (!u) return this.uiMenu(mid, "⏳ الوقت خلص، مفيش رجوع دلوقتي.\n\n");
    this.uiDel("ui_undo");
    // Flux 06/12/2026 v1.5 bot 2: a deleted archive item, suggestion or scheduled post comes back as it was.
    if (u.type === "arch") { const r = u.row; this.sql.exec(`INSERT OR REPLACE INTO archive (id, t, data) VALUES (?, ?, ?)`, r.id, r.t, r.data); const v = this.archiveView(0, "↩️ رجع.\n\n"); return this.uiShow(mid, v.text, v.kb); }
    if (u.type === "sched") { const r = u.row; this.sql.exec(`INSERT INTO sched (id, at, text, kind) VALUES (?, ?, ?, ?)`, r.id, r.at, r.text, r.kind || ""); const v = this.schedView("↩️ رجعت.\n\n"); return this.uiShow(mid, v.text, v.kb); }
    if (u.type === "fb") { const r = u.row; this.sql.exec(`INSERT INTO feedback (id, t, voter, ip, lang, version, text, seen) VALUES (?, ?, ?, ?, ?, ?, ?, ?)`, r.id, r.t, r.voter, r.ip, r.lang, r.version, r.text, r.seen || 0); const v = this.fbView(0, "↩️ رجع.\n\n"); return this.uiShow(mid, v.text, v.kb); }
    const c = this.editableCfg();
    if ((c.id || 0) !== u.expect) return this.uiShow(mid, "الخبر اتغيّر بعد كده فمينفعش أرجّع 🙈\nتقدر تعدّله من القائمة.", back);
    if (u.archivedId) this.sql.exec(`DELETE FROM archive WHERE id = ?`, u.archivedId);
    this.saveCfg(u.prev); this.gcImages(u.prev);
    return this.uiMenu(mid, "↩️ تمام، رجّعت اللي كان قبله.\n\n");
  }

  // GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 Telegram bot (owner): TELEGRAM_BOT_TOKEN is a Worker secret
  // the owner sets; the owner's chat is learned by /v1/admin/telegram (after the owner sent /start to the bot) and
  // kept here. Then every suggestion is sent to that chat, and the bot answers /results and /suggestions there only.
  get(k) { const r = this.sql.exec(`SELECT v FROM kv WHERE k = ?`, k).toArray(); return r.length ? r[0].v : ""; }
  set(k, v) { this.sql.exec(`INSERT OR REPLACE INTO kv (k, v) VALUES (?, ?)`, k, v); }

  async tg(method, body) {
    if (!this.env.TELEGRAM_BOT_TOKEN) return null;
    // Flux 04/12/2026 v1.5: a Telegram outage must not fail the webhook (Telegram would redeliver and re-run the command)
    try {
      const r = await fetch(`https://api.telegram.org/bot${this.env.TELEGRAM_BOT_TOKEN}/${method}`, {
        method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(body || {}) });
      return await r.json().catch(() => null);
    } catch (e) { return null; }
  }

  async tell(text) {
    const chat = this.get("owner_chat");
    if (chat) await this.tg("sendMessage", { chat_id: chat, text: text.slice(0, 4000) });
  }

  resultsText() {
    const rows = this.sql.exec(`SELECT poll, opt, COUNT(*) AS n FROM votes GROUP BY poll, opt ORDER BY poll, opt`).toArray();
    if (!rows.length) return "No votes yet.";
    let out = "", last = null;
    for (const r of rows) {
      if (r.poll !== last) { out += `\n📊 ${r.poll}\n`; last = r.poll; }
      const names = r.poll === this.env.POLL_ID ? String(this.env.POLL_OPTIONS || "").split("|").map((x) => x.trim()) : [];
      out += `  ${names[r.opt] || r.opt + 1}: ${r.n}\n`;
    }
    return out.trim();
  }

  suggestionsText(n) {
    const rows = this.sql.exec(`SELECT t, lang, text FROM feedback ORDER BY id DESC LIMIT ?`, n).toArray();
    if (!rows.length) return "No suggestions yet.";
    return rows.map((r) => `• [${new Date(r.t).toISOString().slice(0, 16).replace("T", " ")} ${r.lang}] ${r.text}`).join("\n\n");
  }

  counts(poll) {
    const rows = this.sql.exec(`SELECT opt, COUNT(*) AS n FROM votes WHERE poll = ? GROUP BY opt`, poll).toArray();
    const out = {};
    for (const r of rows) out[r.opt] = r.n;
    return out;
  }

  async fetch(request) {
    const url = new URL(request.url);
    const now = Date.now();
    if (url.pathname === "/v1/news" && request.method === "GET") {
      const lang = (url.searchParams.get("lang") || "").toUpperCase().replace(/[^A-Z_]/g, "").slice(0, 6);
      return new Response(JSON.stringify(this.newsFor(lang === "EN" ? "" : lang, url.origin)), {
        headers: { "content-type": "application/json", "cache-control": "no-store" } });
    }
    if (url.pathname === "/v1/news/history" && request.method === "GET") {
      const lang = (url.searchParams.get("lang") || "").toUpperCase().replace(/[^A-Z_]/g, "").slice(0, 6);
      return new Response(JSON.stringify(this.historyFor(lang === "EN" ? "" : lang, url.origin)), {
        headers: { "content-type": "application/json", "cache-control": "no-store" } });
    }
    // Flux 04/12/2026 v1.5: called by the Worker's own scheduled() only (the public router never forwards this path).
    if (url.pathname === "/v1/cron-internal" && request.method === "POST") return json({ published: await this.runDue() });
    if (url.pathname === "/v1/news/image" && request.method === "GET") {
      const r = this.sql.exec(`SELECT mime, data FROM images WHERE v = ?`, url.searchParams.get("v") || "").toArray();
      if (!r.length) return new Response("not found", { status: 404 });
      return new Response(r[0].data, { headers: { "content-type": r[0].mime, "cache-control": "public, max-age=31536000, immutable" } });
    }
    if (url.pathname === "/v1/poll") {
      let poll, voter, opt = null;
      if (request.method === "POST") {
        let b;
        try { b = await request.json(); } catch { return json({ error: "bad json" }, 400); }
        poll = String(b.poll || ""); voter = String(b.voter || ""); opt = b.option;
      } else {
        poll = url.searchParams.get("poll") || ""; voter = url.searchParams.get("voter") || "";
      }
      if (!/^[A-Za-z0-9_-]{1,32}$/.test(poll) || !ID_RE.test(voter)) return json({ error: "bad request" }, 400);
      if (opt !== null) {
        // 12219+: a new choice replaces the old one, -1 takes the vote back (still one vote per voter).
        if (!Number.isInteger(opt) || opt < -1 || opt > 9) return json({ error: "bad option" }, 400);
        if (opt === -1) {
          this.sql.exec(`DELETE FROM votes WHERE poll = ? AND voter = ?`, poll, voter);
        } else {
          this.sql.exec(`INSERT OR REPLACE INTO votes (poll, voter, opt, t) VALUES (?, ?, ?, ?)`, poll, voter, opt, now);
        }
      }
      const mine = this.sql.exec(`SELECT opt FROM votes WHERE poll = ? AND voter = ?`, poll, voter).toArray();
      return json({ counts: this.counts(poll), mine: mine.length ? mine[0].opt : -1 });
    }
    if (url.pathname === "/v1/feedback" && request.method === "POST") {
      let b;
      try { b = await request.json(); } catch { return json({ error: "bad json" }, 400); }
      const voter = String(b.voter || "");
      const text = String(b.text || "").trim().slice(0, 500);
      if (!ID_RE.test(voter) || text.length < 3) return json({ error: "bad request" }, 400);
      const ip = request.headers.get("CF-Connecting-IP") || "";
      const day = now - 86400 * 1000;
      const mine = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback WHERE voter = ? AND t > ?`, voter, day).one().n;
      const fromIp = this.sql.exec(`SELECT COUNT(*) AS n FROM feedback WHERE ip = ? AND t > ?`, ip, day).one().n;
      if (mine >= 3 || fromIp >= 30) return json({ error: "limit" }, 429);
      this.sql.exec(`INSERT INTO feedback (t, voter, ip, lang, version, text) VALUES (?, ?, ?, ?, ?, ?)`,
        now, voter, ip, String(b.lang || "").slice(0, 8), String(b.version || "").slice(0, 32), text);
      // Keep the newest 5000 only.
      this.sql.exec(`DELETE FROM feedback WHERE id NOT IN (SELECT id FROM feedback ORDER BY id DESC LIMIT 5000)`);
      await this.tell(`💬 New suggestion (${String(b.lang || "?")}, ${String(b.version || "?")}):\n\n${text}`).catch(() => {});
      return json({ ok: true });
    }
    if (url.pathname === "/v1/admin/telegram" && request.method === "GET") {
      if (!this.env.ADMIN_KEY || url.searchParams.get("key") !== this.env.ADMIN_KEY) return new Response("forbidden\n", { status: 403 });
      if (!this.env.TELEGRAM_BOT_TOKEN) return new Response("Set the TELEGRAM_BOT_TOKEN secret first.\n", { status: 400 });
      await this.tg("deleteWebhook", {});
      const up = await this.tg("getUpdates", { limit: 100 });
      const msgs = (up && up.result ? up.result : []).map((u) => u.message).filter((m) => m && m.chat && m.chat.type === "private");
      if (!msgs.length) return new Response("Send /start to your bot from your own Telegram, then open this page again.\n", { status: 404 });
      const chat = String(msgs[msgs.length - 1].chat.id);
      this.set("owner_chat", chat);
      const secret = crypto.randomUUID().replace(/-/g, "");
      this.set("hook_secret", secret);
      await this.tg("setWebhook", { url: `${url.origin}/v1/telegram`, secret_token: secret, allowed_updates: ["message", "callback_query"] }); // Flux 04/12/2026 v1.5 bot UX: buttons are callback_query
      this.uiDel("ui_init"); await this.uiInit(url.origin); // Flux 04/12/2026 v1.5 bot UX: command list
      await this.tell("✅ Flux bot connected. You will get every suggestion here.\n\n" + HELP);
      await this.uiMenu(0);
      return new Response(`Connected to chat ${chat}. Check your Telegram.\n`);
    }
    if (url.pathname === "/v1/telegram" && request.method === "POST") {
      if (!this.get("hook_secret") || request.headers.get("X-Telegram-Bot-Api-Secret-Token") !== this.get("hook_secret")) {
        return new Response("forbidden", { status: 403 });
      }
      let u;
      try { u = await request.json(); } catch { return new Response("ok"); }
      // Flux 04/12/2026 v1.5 bot UX: a button press is owner-only too (the chat and the user must both be the owner's).
      const cq = u && u.callback_query, owner = this.get("owner_chat");
      if (cq) {
        if (cq.message && cq.message.chat && String(cq.message.chat.id) === owner && cq.from && String(cq.from.id) === owner) {
          if (this.get("origin") !== url.origin) this.set("origin", url.origin); // Flux 06/12/2026 v1.5 bot 2
          await this.uiInit(url.origin);
          await this.uiCallback(cq);
        }
        return new Response("ok");
      }
      const m = u && u.message;
      if (m && m.chat && String(m.chat.id) === this.get("owner_chat")) {
        try {
          if (this.get("origin") !== url.origin) this.set("origin", url.origin); // Flux 06/12/2026 v1.5 bot 2
          await this.uiInit(url.origin);
          if (Array.isArray(m.photo) && m.photo.length) {
            const best = m.photo.filter((p) => !p.file_size || p.file_size <= 1500000).pop() || m.photo[0];
            const st = this.uiGet();
            if (st && (st.step === "news_img" || st.step === "news_img_wait" || st.step === "img_set")) await this.uiPhoto(st, best.file_id); // Flux 04/12/2026 v1.5 bot UX
            else await this.tell(await this.setImage(best.file_id) + "\n\n" + this.summary(this.editableCfg()));
          } else if (typeof m.text === "string" && !(await this.uiMessage(m.text))) {
            const c0 = Community.alias(m.text).split(/\s+/)[0];
            if (["/news", "/poll", "/link", "/feedback", "/editnews", "/editarchive"].includes(c0) && !/^\S+\s+(on|off|en|ar|de|es|fa|fr|isv|ko|pl|pt_br|ru|uk|zh)\b/i.test(Community.alias(m.text))) {
              await this.tell("⏳ بترجم...");
            }
            await this.tell(await this.command(m.text));
          }
        } catch (e) {
          await this.tell("⚠️ " + String(e && e.message || e).slice(0, 300));
        }
      }
      return new Response("ok");
    }
    if (url.pathname === "/v1/admin" && request.method === "GET") {
      const key = url.searchParams.get("key") || "";
      if (!this.env.ADMIN_KEY || key !== this.env.ADMIN_KEY) return new Response("forbidden\n", { status: 403 });
      const esc = (x) => String(x).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
      let html = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Flux</title>
<style>body{font:15px system-ui;margin:16px;background:#111;color:#eee}td,th{border-bottom:1px solid #333;padding:6px;text-align:start;vertical-align:top}table{border-collapse:collapse;width:100%}h2{margin-top:28px}</style>`;
      html += `<h2>Polls</h2><table><tr><th>poll</th><th>option</th><th>votes</th></tr>`;
      for (const r of this.sql.exec(`SELECT poll, opt, COUNT(*) AS n FROM votes GROUP BY poll, opt ORDER BY poll, opt`).toArray()) {
        html += `<tr><td>${esc(r.poll)}</td><td>${r.opt + 1}</td><td>${r.n}</td></tr>`;
      }
      html += `</table><h2>Suggestions (newest 300)</h2><table><tr><th>time (UTC)</th><th>lang</th><th>version</th><th>text</th></tr>`;
      for (const r of this.sql.exec(`SELECT t, lang, version, text FROM feedback ORDER BY id DESC LIMIT 300`).toArray()) {
        html += `<tr><td>${new Date(r.t).toISOString().slice(0, 16).replace("T", " ")}</td><td>${esc(r.lang)}</td><td>${esc(r.version)}</td><td dir="auto">${esc(r.text)}</td></tr>`;
      }
      html += `</table>`;
      return new Response(html, { headers: { "content-type": "text/html; charset=utf-8", "cache-control": "no-store" } });
    }
    return json({ error: "not found" }, 404);
  }
}

export default {
  // Flux 04/12/2026 v1.5: Cron Trigger (wrangler.toml) publishes the scheduled news that are due.
  async scheduled(event, env, ctx) {
    ctx.waitUntil(env.COMMUNITY.get(env.COMMUNITY.idFromName("community")).fetch("https://flux-internal/v1/cron-internal", { method: "POST" }));
  },
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === "POST" && url.pathname === "/v1/presence") {
      const stub = env.PRESENCE.get(env.PRESENCE.idFromName("global"));
      return stub.fetch(request);
    }
    if (url.pathname === "/v1/poll" || url.pathname === "/v1/feedback" || url.pathname.startsWith("/v1/admin")
        || url.pathname === "/v1/telegram" || url.pathname.startsWith("/v1/news")) {
      return env.COMMUNITY.get(env.COMMUNITY.idFromName("community")).fetch(request);
    }
    if (request.method === "GET" && url.pathname === "/") {
      return new Response("Flux presence counter\n", { headers: { "content-type": "text/plain" } });
    }
    return json({ error: "not found" }, 404);
  },
};
