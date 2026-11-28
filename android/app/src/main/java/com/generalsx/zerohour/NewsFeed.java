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
 * GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 Community news line on Home (owner): one short text and an
 * optional link, set by the owner in the Cloudflare dashboard (the counter Worker's NEWS_TEXT / NEWS_URL variables,
 * tools/presence) with no new APK. Fetched at most once an hour, kept for the next start; nothing is shown when the
 * text is empty or the phone is offline. Only http(s) links open. The request carries nothing about the player.
 */
final class NewsFeed {
    private static final String URL_NEWS = "https://flux-presence.flux-generals.workers.dev/v1/news";
    private static final String PREFS = "flux_news";
    private static final long REFRESH_MS = 60L * 60L * 1000L;

    private NewsFeed() {}

    static void show(final Activity activity, final LinearLayout page) {
        final SharedPreferences prefs = activity.getSharedPreferences(PREFS, Activity.MODE_PRIVATE);
        final String cachedText = prefs.getString("text", "");
        final String cachedLink = prefs.getString("url", "");
        final LinearLayout slot = new LinearLayout(activity);
        slot.setOrientation(LinearLayout.VERTICAL);
        page.addView(slot, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        fill(activity, slot, cachedText, prefs.getString("url", ""));
        if (System.currentTimeMillis() - prefs.getLong("time", 0) < REFRESH_MS) return;
        new Thread(() -> {
            String text = null;
            String link = "";
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL(URL_NEWS).openConnection();
                c.setConnectTimeout(5000);
                c.setReadTimeout(5000);
                if (c.getResponseCode() == 200) {
                    try (InputStream in = c.getInputStream()) {
                        byte[] buf = new byte[8192];
                        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
                        int n;
                        while ((n = in.read(buf)) > 0 && b.size() < 16384) b.write(buf, 0, n);
                        JSONObject o = new JSONObject(new String(b.toByteArray(), StandardCharsets.UTF_8));
                        text = o.optString("text", "").trim();
                        link = o.optString("url", "").trim();
                    }
                }
            } catch (Exception ignored) {
            } finally {
                if (c != null) c.disconnect();
            }
            if (text == null) return; // offline or no answer: keep the cache, try again next time
            if (text.length() > 280) text = text.substring(0, 280);
            prefs.edit().putString("text", text).putString("url", link)
                .putLong("time", System.currentTimeMillis()).apply();
            final String t = text;
            final String l = link;
            if (t.equals(cachedText) && l.equals(cachedLink)) return;
            activity.runOnUiThread(() -> {
                if (activity.isFinishing() || activity.isDestroyed() || !slot.isAttachedToWindow()) return;
                slot.removeAllViews();
                fill(activity, slot, t, l);
            });
        }, "gx-news").start();
    }

    private static void fill(final Activity activity, LinearLayout slot, String text, final String link) {
        if (text == null || text.isEmpty()) return;
        LinearLayout card = UiKit.card(slot);
        UiKit.sectionHeader(card, R.drawable.ic_gzh_info, activity.getString(R.string.news_title), false);
        UiKit.body(card, text);
        if (link.startsWith("https://") || link.startsWith("http://")) {
            UiKit.button(card, UiKit.BTN_TONAL, R.drawable.ic_gzh_globe, activity.getString(R.string.news_open), () -> {
                try {
                    activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(link)));
                } catch (Exception ignored) {
                }
            });
        }
    }
}
