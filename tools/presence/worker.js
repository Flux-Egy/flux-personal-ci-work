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
// Clients report every 180 s while online and every 60 s while searching.

const ID_RE = /^[0-9a-f]{32}$/;
const TTL_ON_MS = 400 * 1000;  // a bit over two 180 s reports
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

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (request.method === "POST" && url.pathname === "/v1/presence") {
      const stub = env.PRESENCE.get(env.PRESENCE.idFromName("global"));
      return stub.fetch(request);
    }
    // GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 The launcher's news line (NewsFeed.java). Variables, all set
    // in the dashboard (Settings -> Variables), every text optionally per launcher language with a suffix
    // (_AR, _DE, _ES, _FA, _FR, _ISV, _KO, _PL, _PT_BR, _RU, _UK, _ZH; none = English / fallback):
    //   NEWS_TEXT[_XX]                      the text; empty: no news card
    //   NEWS_LINK1 .. NEWS_LINK4            a button's link (https only)
    //   NEWS_LINK1_LABEL[_XX] .. _LINK4_..  that button's text (empty: "Visit Telegram" / "Open" in the app)
    //   NEWS_URL                            older single link, used as NEWS_LINK1 when that is not set
    if (request.method === "GET" && url.pathname === "/v1/news") {
      const lang = (url.searchParams.get("lang") || "").toUpperCase().replace(/[^A-Z_]/g, "").slice(0, 6);
      const pick = (base) => (lang && env[base + "_" + lang]) || env[base] || "";
      const buttons = [];
      for (let i = 1; i <= 4; i++) {
        const link = env["NEWS_LINK" + i] || (i === 1 ? env.NEWS_URL || "" : "");
        if (!link) continue;
        buttons.push({ label: pick("NEWS_LINK" + i + "_LABEL"), url: link });
      }
      return new Response(JSON.stringify({ text: pick("NEWS_TEXT"), url: buttons.length ? buttons[0].url : "", buttons }), {
        headers: { "content-type": "application/json", "cache-control": "no-store" },
      });
    }
    if (request.method === "GET" && url.pathname === "/") {
      return new Response("Flux presence counter\n", { headers: { "content-type": "text/plain" } });
    }
    return json({ error: "not found" }, 404);
  },
};
