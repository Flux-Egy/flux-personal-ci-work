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
import android.widget.TextView;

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
    // GeneralsX @tweak Flux Build 05/12/2026 v1.5 (owner) new news shows at the next opening of the launcher: asked at
    // every Home page build, at most once a minute (was hourly). The Worker answers with no-store, a few hundred bytes.
    private static final long REFRESH_MS = 60L * 1000L;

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

    /** {header icon, label string (0 = none), colour} of a news kind; "" and unknown kinds are a plain item. */
    static int[] kindInfo(String kind) {
        switch (kind == null ? "" : kind) {
            case "update": return new int[] { R.drawable.ic_gzh_download, R.string.news_kind_update, 0xFF43A047 };
            case "event": return new int[] { R.drawable.ic_gzh_play, R.string.news_kind_event, 0xFFFFB300 };
            case "maint": return new int[] { R.drawable.ic_gzh_wrench, R.string.news_kind_maint, 0xFFFB8C00 };
            case "warn": return new int[] { R.drawable.ic_gzh_shield, R.string.news_kind_warn, 0xFFE53935 };
            default: return new int[] { R.drawable.ic_gzh_info, 0, 0 };
        }
    }

    /** The kind's coloured label (nothing for a plain item). */
    static void addKindChip(Activity activity, LinearLayout card, String kind) {
        int[] k = kindInfo(kind);
        if (k[1] == 0) return;
        TextView chip = new TextView(activity);
        chip.setText(k[1]);
        chip.setTextColor(k[2]);
        chip.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        int ph = UiKit.dp(activity, 10), pv = UiKit.dp(activity, 3);
        chip.setPadding(ph, pv, ph, pv);
        android.graphics.drawable.GradientDrawable bg = new android.graphics.drawable.GradientDrawable();
        bg.setCornerRadius(UiKit.dp(activity, 12));
        bg.setColor((k[2] & 0x00FFFFFF) | 0x2E000000);
        bg.setStroke(UiKit.dp(activity, 1), k[2]);
        chip.setBackground(bg);
        LinearLayout.LayoutParams clp = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        clp.topMargin = UiKit.dp(activity, 6);
        clp.bottomMargin = UiKit.dp(activity, 4);
        card.addView(chip, clp);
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
        final JSONObject poll = o.optJSONObject("poll");
        final JSONObject feedback = o.optJSONObject("feedback");
        if (text.isEmpty() && poll == null && feedback == null) return;
        if (text.length() > 600) text = text.substring(0, 600);
        LinearLayout card = UiKit.card(slot);
        // GeneralsX @feature Flux Build 04/12/2026 v1.5 "New" mark: the Worker's news id against the last id the player
        // opened (kept in this app's preferences); tapping the card, a button or the archive marks it as seen.
        final SharedPreferences seenPrefs = activity.getSharedPreferences(PREFS, Activity.MODE_PRIVATE);
        final int newsId = o.optInt("id", 0);
        final boolean unread = newsId > 0 && newsId != seenPrefs.getInt("seen_id", 0);
        // GeneralsX @feature Flux Build 06/12/2026 v1.5 the news kind the bot's templates set ("update", "event", "maint",
        // "warn"; "" a plain item): its own header icon and a coloured label under the title.
        final String kind = o.optString("kind", "");
        final TextView badge = UiKit.sectionHeader(card, kindInfo(kind)[0], activity.getString(R.string.news_title), true);
        addKindChip(activity, card, kind);

        final Runnable markSeen = () -> {
            if (newsId > 0) seenPrefs.edit().putInt("seen_id", newsId).apply();
            if (badge != null) badge.setVisibility(android.view.View.GONE);
        };
        if (badge != null) {
            badge.setText(R.string.news_new);
            badge.setVisibility(unread ? android.view.View.VISIBLE : android.view.View.GONE);
        }
        if (unread) card.setOnClickListener(v -> {
            markSeen.run();
            card.setOnClickListener(null);
            card.setClickable(false);
        });
        // GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 (owner) The news picture, sent to the bot: loaded off the
        // UI thread from the Worker (only its own https address), at most 2 MB, scaled to the card's width.
        final String image = o.optString("image", "");
        if (image.startsWith(BASE + "/v1/news/image")) addImage(activity, card, image);
        if (!text.isEmpty()) UiKit.body(card, text);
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
                markSeen.run();
                try {
                    activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(link)));
                } catch (Exception ignored) {
                }
            });
        }
        if (poll != null) addPoll(activity, card, poll);
        if (feedback != null) addFeedback(activity, card, feedback);
        // GeneralsX @feature Flux Build 04/12/2026 v1.5 Previous news: the Worker says how many past items it keeps.
        if (o.optInt("archive", 0) > 0) {
            UiKit.button(card, UiKit.BTN_TONAL, R.drawable.ic_gzh_doc, activity.getString(R.string.news_archive), () -> {
                markSeen.run();
                showArchive(activity);
            });
        }
    }

    // GeneralsX @feature Flux Build 04/12/2026 v1.5 Previous news: a dialog with a scrollable list, newest first, from
    // GET /v1/news/history?lang= (each item: id, time, text, buttons, image), in the same card look as the news.
    private static void showArchive(final Activity activity) {
        final android.widget.ScrollView scroll = new android.widget.ScrollView(activity);
        final LinearLayout list = new LinearLayout(activity);
        list.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(activity, 12);
        list.setPadding(pad, 0, pad, pad);
        scroll.addView(list, new android.view.ViewGroup.LayoutParams(
            android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT));
        UiKit.caption(list, activity.getString(R.string.news_poll_sending));
        final androidx.appcompat.app.AlertDialog dialog = new com.google.android.material.dialog.MaterialAlertDialogBuilder(activity)
            .setTitle(R.string.news_archive)
            .setView(scroll)
            .setNegativeButton(R.string.news_archive_close, null)
            .show();
        call(activity, "/v1/news/history?lang=" + langCode(activity), null, a -> {
            if (!dialog.isShowing()) return;
            list.removeAllViews();
            org.json.JSONArray items = a == null ? null : a.optJSONArray("items");
            if (items == null) {
                UiKit.caption(list, activity.getString(R.string.news_archive_failed));
                return;
            }
            if (items.length() == 0) {
                UiKit.caption(list, activity.getString(R.string.news_archive_empty));
                return;
            }
            java.text.DateFormat df = java.text.DateFormat.getDateInstance(java.text.DateFormat.MEDIUM);
            for (int i = 0; i < items.length() && i < 30; i++) {
                JSONObject it = items.optJSONObject(i);
                if (it == null) continue;
                LinearLayout card = UiKit.card(list);
                long time = it.optLong("time", 0);
                if (time > 0) UiKit.caption(card, df.format(new java.util.Date(time)));
                addKindChip(activity, card, it.optString("kind", "")); // GeneralsX @feature Flux Build 06/12/2026 v1.5
                String image = it.optString("image", "");
                if (image.startsWith(BASE + "/v1/news/image")) addImage(activity, card, image);
                String text = it.optString("text", "").trim();
                if (text.length() > 600) text = text.substring(0, 600);
                if (!text.isEmpty()) UiKit.body(card, text);
                org.json.JSONArray buttons = it.optJSONArray("buttons");
                for (int k = 0; buttons != null && k < buttons.length() && k < 4; k++) {
                    JSONObject b = buttons.optJSONObject(k);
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
        });
    }

    // GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 Polls and suggestions (owner), on the counter Worker
    // (/v1/poll, /v1/feedback). The voter is a random id kept in this app's preferences (not the presence id, nothing
    // about the player). One vote per poll; the results show once voted. Suggestions: up to 500 characters, 3 a day.
    private static final String BASE = "https://flux-presence.flux-generals.workers.dev";

    private static void addImage(final Activity activity, final LinearLayout card, final String url) {
        final android.widget.ImageView view = new android.widget.ImageView(activity);
        view.setAdjustViewBounds(true);
        view.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
        view.setMaxHeight(UiKit.dp(activity, 260));
        view.setVisibility(android.view.View.GONE);
        card.addView(view, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        new Thread(() -> {
            android.graphics.Bitmap bmp = null;
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL(url).openConnection();
                c.setConnectTimeout(5000);
                c.setReadTimeout(8000);
                if (c.getResponseCode() == 200) {
                    try (InputStream in = c.getInputStream()) {
                        byte[] buf = new byte[16384];
                        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
                        int n;
                        while ((n = in.read(buf)) > 0) {
                            b.write(buf, 0, n);
                            if (b.size() > 2 * 1024 * 1024) return;
                        }
                        byte[] data = b.toByteArray();
                        android.graphics.BitmapFactory.Options o = new android.graphics.BitmapFactory.Options();
                        o.inJustDecodeBounds = true;
                        android.graphics.BitmapFactory.decodeByteArray(data, 0, data.length, o);
                        int sample = 1;
                        while (o.outWidth / sample > 1600 || o.outHeight / sample > 1600) sample *= 2;
                        android.graphics.BitmapFactory.Options d = new android.graphics.BitmapFactory.Options();
                        d.inSampleSize = sample;
                        bmp = android.graphics.BitmapFactory.decodeByteArray(data, 0, data.length, d);
                    }
                }
            } catch (Exception ignored) {
            } finally {
                if (c != null) c.disconnect();
            }
            final android.graphics.Bitmap shown = bmp;
            if (shown == null) return;
            activity.runOnUiThread(() -> {
                if (activity.isFinishing() || activity.isDestroyed()) return;
                view.setImageBitmap(shown);
                view.setVisibility(android.view.View.VISIBLE);
            });
        }, "gx-news-image").start();
    }

    static String voterId(android.content.Context ctx) {
        SharedPreferences prefs = ctx.getSharedPreferences(PREFS, android.content.Context.MODE_PRIVATE);
        String id = prefs.getString("voter", "");
        if (!id.matches("[0-9a-f]{32}")) {
            java.security.SecureRandom r = new java.security.SecureRandom();
            byte[] b = new byte[16];
            r.nextBytes(b);
            StringBuilder sb = new StringBuilder();
            for (byte x : b) sb.append(String.format(java.util.Locale.ROOT, "%02x", x));
            id = sb.toString();
            prefs.edit().putString("voter", id).apply();
        }
        return id;
    }

    /** One request to the Worker off the UI thread; the JSON answer (or null) on the UI thread. */
    private static void call(final Activity activity, final String path, final String body,
                             final java.util.function.Consumer<JSONObject> done) {
        new Thread(() -> {
            JSONObject answer = null;
            int code = -1;
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL(BASE + path).openConnection();
                c.setConnectTimeout(5000);
                c.setReadTimeout(5000);
                if (body != null) {
                    c.setRequestMethod("POST");
                    c.setDoOutput(true);
                    c.setRequestProperty("Content-Type", "application/json");
                    try (java.io.OutputStream out = c.getOutputStream()) {
                        out.write(body.getBytes(StandardCharsets.UTF_8));
                    }
                }
                code = c.getResponseCode();
                try (InputStream in = code < 400 ? c.getInputStream() : c.getErrorStream()) {
                    if (in != null) {
                        byte[] buf = new byte[8192];
                        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
                        int n;
                        while ((n = in.read(buf)) > 0 && b.size() < 262144) b.write(buf, 0, n); // v1.5: the archive answer is larger
                        answer = new JSONObject(new String(b.toByteArray(), StandardCharsets.UTF_8));
                    }
                }
            } catch (Exception ignored) {
            } finally {
                if (c != null) c.disconnect();
            }
            final JSONObject a = answer;
            final int status = code;
            if (a != null && status >= 400) {
                try {
                    a.put("status", status);
                } catch (Exception ignored) {
                }
            }
            activity.runOnUiThread(() -> {
                if (activity.isFinishing() || activity.isDestroyed()) return;
                done.accept(a);
            });
        }, "gx-news-call").start();
    }

    private static void addPoll(final Activity activity, final LinearLayout card, final JSONObject poll) {
        final String id = poll.optString("id", "");
        final org.json.JSONArray options = poll.optJSONArray("options");
        if (id.isEmpty() || options == null || options.length() < 2) return;
        UiKit.body(card, poll.optString("question", ""));
        final LinearLayout box = new LinearLayout(activity);
        box.setOrientation(LinearLayout.VERTICAL);
        card.addView(box, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        final String voter = voterId(activity);
        final boolean[] changing = { false }; // "Change my vote": the choices again, with the current one marked
        final java.util.function.Consumer<JSONObject> show = new java.util.function.Consumer<JSONObject>() {
            @Override
            public void accept(JSONObject a) {
                if (!box.isAttachedToWindow() && box.getParent() == null) return;
                box.removeAllViews();
                final int mine = a == null ? -1 : a.optInt("mine", -1);
                final java.util.function.Consumer<JSONObject> self = this;
                if (mine < 0 || changing[0]) {
                    changing[0] = false;
                    for (int i = 0; i < options.length() && i < 10; i++) {
                        final int opt = i;
                        UiKit.button(box, UiKit.BTN_TONAL, R.drawable.ic_gzh_check,
                            (i == mine ? "✔ " : "") + options.optString(i), () -> {
                            box.removeAllViews();
                            UiKit.caption(box, activity.getString(R.string.news_poll_sending));
                            String body = "{\"poll\":" + JSONObject.quote(id) + ",\"voter\":\"" + voter + "\",\"option\":" + opt + "}";
                            call(activity, "/v1/poll", body, self);
                        });
                    }
                    if (mine >= 0) {
                        // GeneralsX @feature Flux Build 28/11/2026 v1.5 12219 (owner) take the vote back
                        UiKit.button(box, UiKit.BTN_TONAL, R.drawable.ic_gzh_trash, activity.getString(R.string.news_poll_cancel), () -> {
                            box.removeAllViews();
                            UiKit.caption(box, activity.getString(R.string.news_poll_sending));
                            String body = "{\"poll\":" + JSONObject.quote(id) + ",\"voter\":\"" + voter + "\",\"option\":-1}";
                            call(activity, "/v1/poll", body, self);
                        });
                    }
                    if (a == null) UiKit.caption(box, activity.getString(R.string.news_poll_offline));
                    return;
                }
                JSONObject counts = a.optJSONObject("counts");
                int total = 0;
                for (int i = 0; i < options.length(); i++) total += counts == null ? 0 : counts.optInt(String.valueOf(i), 0);
                for (int i = 0; i < options.length() && i < 10; i++) {
                    int n = counts == null ? 0 : counts.optInt(String.valueOf(i), 0);
                    int pct = total == 0 ? 0 : Math.round(n * 100f / total);
                    UiKit.caption(box, (i == mine ? "✔ " : "") + options.optString(i) + " — " + pct + "%");
                }
                UiKit.caption(box, activity.getString(R.string.news_poll_votes, total));
                final JSONObject last = a;
                UiKit.button(box, UiKit.BTN_TONAL, R.drawable.ic_gzh_refresh, activity.getString(R.string.news_poll_change), () -> {
                    changing[0] = true;
                    self.accept(last);
                });
            }
        };
        call(activity, "/v1/poll?poll=" + Uri.encode(id) + "&voter=" + voter, null, show);
    }

    private static void addFeedback(final Activity activity, final LinearLayout card, JSONObject feedback) {
        String prompt = feedback.optString("prompt", "").trim();
        UiKit.body(card, prompt.isEmpty() ? activity.getString(R.string.news_feedback_title) : prompt);
        final android.widget.EditText field = new android.widget.EditText(activity);
        field.setHint(R.string.news_feedback_hint);
        field.setMinLines(2);
        field.setMaxLines(6);
        field.setFilters(new android.text.InputFilter[] { new android.text.InputFilter.LengthFilter(500) });
        field.setTextColor(UiKit.color(activity, R.color.gzh_on_surface));
        card.addView(field, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        UiKit.caption(card, activity.getString(R.string.news_feedback_note));
        UiKit.button(card, UiKit.BTN_TONAL, R.drawable.ic_gzh_share, activity.getString(R.string.news_feedback_send), () -> {
            String text = field.getText().toString().trim();
            if (text.length() < 3) return;
            try {
                JSONObject body = new JSONObject();
                body.put("voter", voterId(activity));
                body.put("text", text);
                body.put("lang", langCode(activity));
                body.put("version", BuildConfig.VERSION_NAME + " " + BuildConfig.VERSION_CODE);
                call(activity, "/v1/feedback", body.toString(), a -> {
                    int msg = a != null && a.optBoolean("ok") ? R.string.news_feedback_sent
                        : a != null && a.optInt("status") == 429 ? R.string.news_feedback_limit : R.string.news_feedback_failed;
                    if (msg == R.string.news_feedback_sent) field.setText("");
                    android.widget.Toast.makeText(activity, msg, android.widget.Toast.LENGTH_LONG).show();
                });
            } catch (Exception ignored) {
            }
        });
    }
}
