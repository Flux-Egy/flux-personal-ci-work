/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.widget.LinearLayout;

import org.json.JSONObject;

import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

/**
 * GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 Community news line on Home (owner): a short text and its
 * buttons, set by the owner in the Cloudflare dashboard (the counter Worker's NEWS_* variables, tools/presence/README.md)
 * with no new APK. Fetched at most once an hour, kept for the next start; nothing is shown when the
 * text is empty or the phone is offline. Only http(s) links open. The request carries nothing about the player.
 */
final class NewsFeed {
    private static final String URL_NEWS = "https://flux-presence.flux-generals.workers.dev/v1/news";
    private static final String PREFS = "flux_news";
    private static final long REFRESH_MS = 60L * 60L * 1000L;

    private NewsFeed() {}

    /** The launcher's language as the Worker's variable suffix: "AR", "PT_BR", "ISV"; "" for the phone's own. */
    static String langCode(Activity activity) {
        String tag = LocaleHelper.getSavedLanguageTag(activity);
        if (tag == null || tag.isEmpty()) tag = java.util.Locale.getDefault().getLanguage();
        String code = tag.replace('-', '_').replace("+", "").toUpperCase(java.util.Locale.ROOT);
        return code.matches("[A-Z_]{2,6}") ? code : "";
    }

    // GeneralsX @feature Flux Build 28/11/2026 v1.5 12218 (owner) The news in the player's language and any number of
    // buttons (up to 4), each with its own text: the Worker answers {text, buttons: [{label, url}]} for ?lang=<code>.
    // A button without text gets "Visit Telegram" for a Telegram link, "Open" otherwise. The answer is kept as JSON.
    static void show(final Activity activity, final LinearLayout page) {
        final SharedPreferences prefs = activity.getSharedPreferences(PREFS, Activity.MODE_PRIVATE);
        final String lang = langCode(activity);
        final String cached = lang.equals(prefs.getString("lang", "")) ? prefs.getString("json", "") : "";
        final LinearLayout slot = new LinearLayout(activity);
        slot.setOrientation(LinearLayout.VERTICAL);
        page.addView(slot, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        fill(activity, slot, cached);
        // An empty answer (or another language) is asked again at every start, so new news shows at once; else hourly.
        boolean hasNews = !cached.isEmpty() && cached.contains("\"text\":\"") && !cached.contains("\"text\":\"\"");
        if (hasNews && System.currentTimeMillis() - prefs.getLong("time", 0) < REFRESH_MS) return;
        new Thread(() -> {
            String json = null;
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL(URL_NEWS + "?lang=" + lang).openConnection();
                c.setConnectTimeout(5000);
                c.setReadTimeout(5000);
                if (c.getResponseCode() == 200) {
                    try (InputStream in = c.getInputStream()) {
                        byte[] buf = new byte[8192];
                        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
                        int n;
                        while ((n = in.read(buf)) > 0 && b.size() < 32768) b.write(buf, 0, n);
                        json = new JSONObject(new String(b.toByteArray(), StandardCharsets.UTF_8)).toString();
                    }
                }
            } catch (Exception ignored) {
            } finally {
                if (c != null) c.disconnect();
            }
            if (json == null) return; // offline or no answer: keep the cache, try again next time
            prefs.edit().putString("json", json).putString("lang", lang).putLong("time", System.currentTimeMillis()).apply();
            if (json.equals(cached)) return;
            final String j = json;
            activity.runOnUiThread(() -> {
                if (activity.isFinishing() || activity.isDestroyed() || !slot.isAttachedToWindow()) return;
                slot.removeAllViews();
                fill(activity, slot, j);
            });
        }, "gx-news").start();
    }

    private static void fill(final Activity activity, LinearLayout slot, String json) {
        if (json == null || json.isEmpty()) return;
        JSONObject o;
        try {
            o = new JSONObject(json);
        } catch (Exception e) {
            return;
        }
        String text = o.optString("text", "").trim();
        if (text.isEmpty()) return;
        if (text.length() > 600) text = text.substring(0, 600);
        LinearLayout card = UiKit.card(slot);
        UiKit.sectionHeader(card, R.drawable.ic_gzh_info, activity.getString(R.string.news_title), false);
        UiKit.body(card, text);
        org.json.JSONArray buttons = o.optJSONArray("buttons");
        if ((buttons == null || buttons.length() == 0) && !o.optString("url", "").isEmpty()) {
            buttons = new org.json.JSONArray(); // an older Worker: one link, no text
            try {
                buttons.put(new JSONObject().put("url", o.optString("url")));
            } catch (Exception ignored) {
            }
        }
        for (int i = 0; buttons != null && i < buttons.length() && i < 4; i++) {
            JSONObject b = buttons.optJSONObject(i);
            if (b == null) continue;
            final String link = b.optString("url", "").trim();
            if (!link.startsWith("https://") && !link.startsWith("http://")) continue;
            String host = Uri.parse(link).getHost();
            boolean telegram = host != null && (host.equalsIgnoreCase("t.me") || host.equalsIgnoreCase("telegram.me"));
            String label = b.optString("label", "").trim();
            if (label.isEmpty()) label = activity.getString(telegram ? R.string.news_open_telegram : R.string.news_open);
            if (label.length() > 40) label = label.substring(0, 40);
            UiKit.button(card, UiKit.BTN_TONAL, telegram ? R.drawable.ic_gzh_telegram : R.drawable.ic_gzh_globe, label, () -> {
                try {
                    activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(link)));
                } catch (Exception ignored) {
                }
            });
        }
    }
}
