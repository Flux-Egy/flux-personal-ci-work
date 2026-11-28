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

الأوامر الإنجليزي شغالة برضه: /news /link /label /unlink /poll /endpoll /feedback /noimage /clearnews /show /results /suggestions
الموبايلات بتاخد التغيير خلال ساعة (على طول لو مكانش عندها خبر).`;
const TTL_ON_MS = 650 * 1000;  // a bit over two 300 s reports (1.5 12219+; older builds report every 180 s)
const TTL_QM_MS = 150 * 1000;  // a bit over two 60 s reports
const MAX_CLIENTS = 50000;     // memory guard against a flood of made-up ids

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
  return { text: pick("NEWS_TEXT"), url: buttons.length ? buttons[0].url : "", buttons, poll, feedback, image: "" };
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
    return { text: pick(c.text), url: buttons.length ? buttons[0].url : "", buttons, poll, feedback, image };
  }

  async setImage(fileId) {
    const f = await this.tg("getFile", { file_id: fileId });
    const path = f && f.result && f.result.file_path;
    if (!path) return "Telegram did not give the file.";
    const r = await fetch(`https://api.telegram.org/file/bot${this.env.TELEGRAM_BOT_TOKEN}/${path}`);
    const data = new Uint8Array(await r.arrayBuffer());
    if (data.length > 1500000) return "The picture is over 1.5 MB; send it as a photo (compressed), not as a file.";
    const v = crypto.randomUUID().replace(/-/g, "").slice(0, 12);
    this.sql.exec(`DELETE FROM images`);
    this.sql.exec(`INSERT INTO images (v, mime, data) VALUES (?, ?, ?)`, v, path.endsWith(".png") ? "image/png" : "image/jpeg", data);
    const c = this.editableCfg(); c.image = v; this.saveCfg(c);
    return `🖼 Picture set (${Math.round(data.length / 1024)} KB).`;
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
      "النتايج": "/results", "النتائج": "/results", "الاقتراحات": "/suggestions", "مساعدة": "/help", "الأوامر": "/help", "الاوامر": "/help" };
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
        c.text = await this.translateAll(t);
        return save("📰 الخبر اتحط واتترجم لـ " + Object.keys(c.text).length + " لغة.");
      }
      case "/clearnews": { const fresh = { text: {}, links: [], poll: null, feedback: { on: false, prompt: {} }, image: "" }; this.saveCfg(fresh); this.sql.exec(`DELETE FROM images`); return "🧹 News cleared: no card is shown.\n\n" + this.summary(fresh); }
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
        c.poll = { id: "p" + Date.now().toString(36), question: await this.translateAll(seg[0]), options: {} };
        const opts = await Promise.all(seg.slice(1, 11).map((x) => this.translateAll(x)));
        for (const k of Object.keys(c.poll.question)) c.poll.options[k] = opts.map((o) => o[k] || o[""] || "").join(" | ");
        return save("🗳 تصويت جديد اتعمل واتترجم (الأصوات بتبدأ من صفر).");
      }
      case "/endpoll": { c.poll = null; return save("Poll removed (its votes stay in /results)."); }
      case "/feedback": {
        const a = (parts[0] || "").toLowerCase();
        if (a === "on" || a === "off") { c.feedback.on = a === "on"; return save("💬 Suggestions " + a + "."); }
        takeLang(); const t = rest().replace(/^(on|off)\s*/i, "").trim();
        if (!t) return "اكتب: اقتراحات تشغيل  أو  اقتراحات ايقاف";
        if (langToken) c.feedback.prompt[lang] = t; else c.feedback.prompt = await this.translateAll(t);
        return save("💬 عنوان الاقتراحات اتحط.");
      }
      case "/noimage": { c.image = ""; this.sql.exec(`DELETE FROM images`); return save("Picture removed."); }
      case "/show": return this.summary(c);
      case "/results": return this.resultsText();
      case "/suggestions": return this.suggestionsText(15);
      default: return HELP;
    }
  }

  summary(c) {
    const t = (m) => Object.entries(m || {}).map(([k, v]) => `  ${k || "default"}: ${v}`).join("\n") || "  (none)";
    let out = "اللي ظاهر في اللانشر دلوقتي:\n📰 الخبر:\n" + t(c.text);
    out += "\n🔗 الأزرار:" + ((c.links || []).length ? "" : " (مفيش)");
    (c.links || []).forEach((l, i) => { out += `\n  ${i + 1}. ${l.url}` + (Object.keys(l.label || {}).length ? "\n" + t(l.label).replace(/^/gm, "  ") : "  (automatic text)"); });
    out += "\n🗳 التصويت: " + (c.poll ? "\n" + t(c.poll.question) + "\n" + t(c.poll.options) : "(مفيش)");
    out += "\n💬 الاقتراحات: " + (c.feedback && c.feedback.on ? "شغالة" : "مقفولة");
    out += "\n🖼 الصورة: " + (c.image ? "موجودة" : "مفيش");
    return out.slice(0, 3900);
  }

  // GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 Telegram bot (owner): TELEGRAM_BOT_TOKEN is a Worker secret
  // the owner sets; the owner's chat is learned by /v1/admin/telegram (after the owner sent /start to the bot) and
  // kept here. Then every suggestion is sent to that chat, and the bot answers /results and /suggestions there only.
  get(k) { const r = this.sql.exec(`SELECT v FROM kv WHERE k = ?`, k).toArray(); return r.length ? r[0].v : ""; }
  set(k, v) { this.sql.exec(`INSERT OR REPLACE INTO kv (k, v) VALUES (?, ?)`, k, v); }

  async tg(method, body) {
    if (!this.env.TELEGRAM_BOT_TOKEN) return null;
    const r = await fetch(`https://api.telegram.org/bot${this.env.TELEGRAM_BOT_TOKEN}/${method}`, {
      method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(body || {}) });
    return r.json().catch(() => null);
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
      await this.tg("setWebhook", { url: `${url.origin}/v1/telegram`, secret_token: secret, allowed_updates: ["message"] });
      await this.tell("✅ Flux bot connected. You will get every suggestion here.\n\n" + HELP);
      return new Response(`Connected to chat ${chat}. Check your Telegram.\n`);
    }
    if (url.pathname === "/v1/telegram" && request.method === "POST") {
      if (!this.get("hook_secret") || request.headers.get("X-Telegram-Bot-Api-Secret-Token") !== this.get("hook_secret")) {
        return new Response("forbidden", { status: 403 });
      }
      let u;
      try { u = await request.json(); } catch { return new Response("ok"); }
      const m = u && u.message;
      if (m && m.chat && String(m.chat.id) === this.get("owner_chat")) {
        try {
          if (Array.isArray(m.photo) && m.photo.length) {
            const best = m.photo.filter((p) => !p.file_size || p.file_size <= 1500000).pop() || m.photo[0];
            await this.tell(await this.setImage(best.file_id) + "\n\n" + this.summary(this.editableCfg()));
          } else if (typeof m.text === "string") {
            const c0 = Community.alias(m.text).split(/\s+/)[0];
            if (["/news", "/poll", "/link", "/feedback"].includes(c0) && !/^\S+\s+(on|off|en|ar|de|es|fa|fr|isv|ko|pl|pt_br|ru|uk|zh)\b/i.test(Community.alias(m.text))) {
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
