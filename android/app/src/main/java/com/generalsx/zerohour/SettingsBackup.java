/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import java.util.Iterator;
import java.util.Map;
import java.util.Set;

/**
 * GeneralsX @feature Flux Build 28/11/2026 v1.5 12217 Settings backup (owner): the launcher's settings, the touch
 * layout and the ONA control profiles in one JSON file, to keep or to move to another phone. Launcher only.
 *
 * Left out on purpose, on export and again on import:
 * - anything tied to this phone: the game folder paths and folder grants, the resolution written for this screen,
 *   the per-device driver / renderer migration flags, install and update bookkeeping, running-session state;
 * - anything private: the GeneralsOnline session (its preferences file is not read at all), tokens, user ids.
 * The key names below are matched exactly, and any key that mentions a path, uri, token, session or id is skipped
 * as well, so a setting added later cannot leak by default.
 */
final class SettingsBackup {
    static final String FORMAT = "flux-settings-1";

    /** Preferences files that hold settings (never GeneralsOnlineSession's or the updater's). */
    private static final String[] PREF_FILES = {
        SetupActivity.PREFS_NAME, OnaProfile.PREFS, TouchControlConfig.PREFS_NAME, "flux_launcher_theme",
    };

    private static final Set<String> SKIP_KEYS = new HashSet<>(java.util.Arrays.asList(
        "game", "game_path", "game_path_generals", "base_generals_path", "install_id", "serial", "last_check",
        "settings_date", "engine_channel", "auto_check", "datapack_latest", "datapack_version", "deps_ok_for",
        "auto_config_done_v1", "gx_res_written", "gx_custom_resolution", "internal_resolution_mode",
        "gsr_auto_bilinear_cleared_v1", "gsr_user_set", "vulkan_moved_to_gles", "vulkan_unlocked",
        "hud_bundle_failed", "hud_bundle_stamp", "hud_bundle_verdict", "net_trace_by_check", "crc_every_frame",
        "gx_datascripts_session_active", "gx_datascripts_session_game", "gx_datascripts_session_started",
        "display_name", "user_id", "ws_uri", "session_token", "refresh_token", "game_text_token"));

    private static boolean skipped(String key) {
        if (SKIP_KEYS.contains(key)) return true;
        String k = key.toLowerCase(java.util.Locale.ROOT);
        return k.contains("path") || k.contains("uri") || k.contains("token") || k.contains("session")
            || k.endsWith("_id") || k.startsWith("hud_bundle") || k.startsWith("datapack");
    }

    private static final long MAX_FILE_BYTES = 1024L * 1024L;

    /** Writes the backup; returns the number of settings written. */
    static int export(Context ctx, OutputStream out) throws IOException, JSONException {
        JSONObject root = new JSONObject();
        root.put("format", FORMAT);
        root.put("version", BuildConfig.VERSION_NAME);
        JSONObject prefs = new JSONObject();
        int count = 0;
        for (String file : PREF_FILES) {
            JSONObject values = new JSONObject();
            for (Map.Entry<String, ?> e : ctx.getSharedPreferences(file, Context.MODE_PRIVATE).getAll().entrySet()) {
                if (skipped(e.getKey()) || e.getValue() == null) continue;
                JSONObject v = new JSONObject();
                Object o = e.getValue();
                if (o instanceof Boolean) v.put("t", "b");
                else if (o instanceof Integer) v.put("t", "i");
                else if (o instanceof Long) v.put("t", "l");
                else if (o instanceof Float) v.put("t", "f");
                else if (o instanceof String) v.put("t", "s");
                else if (o instanceof Set) {
                    v.put("t", "set");
                    JSONArray a = new JSONArray();
                    for (Object x : (Set<?>) o) a.put(String.valueOf(x));
                    o = a;
                } else continue;
                v.put("v", o instanceof Float ? (double) (Float) o : o);
                values.put(e.getKey(), v);
                count++;
            }
            prefs.put(file, values);
        }
        root.put("prefs", prefs);
        JSONObject files = new JSONObject();
        File[] profiles = new File(ctx.getFilesDir(), "ona_profiles").listFiles((d, n) -> n.endsWith(".json"));
        if (profiles != null) {
            for (File f : profiles) {
                if (f.length() <= MAX_FILE_BYTES) files.put("ona_profiles/" + f.getName(), read(f));
            }
        }
        File layout = new File(ctx.getFilesDir(), TouchControlConfig.SAVED_LAYOUT_FILE);
        if (layout.isFile() && layout.length() <= MAX_FILE_BYTES) files.put(layout.getName(), read(layout));
        root.put("files", files);
        out.write(root.toString(2).getBytes(StandardCharsets.UTF_8));
        return count + files.length();
    }

    /** Applies a backup; returns the number of settings restored. Throws when the file is not a Flux backup. */
    static int restore(Context ctx, InputStream in) throws IOException, JSONException {
        byte[] data = readAll(in, 8L * 1024L * 1024L);
        JSONObject root = new JSONObject(new String(data, StandardCharsets.UTF_8));
        if (!FORMAT.equals(root.optString("format"))) throw new JSONException("not a Flux settings backup");
        int count = 0;
        JSONObject prefs = root.optJSONObject("prefs");
        // Every edit is prepared first and committed only when the whole file read cleanly; a key whose stored type
        // differs from the backup's (another version, a hand edit) is left alone, so no screen reads a wrong type.
        java.util.List<SharedPreferences.Editor> edits = new java.util.ArrayList<>();
        if (prefs != null) {
            for (String file : PREF_FILES) {
                JSONObject values = prefs.optJSONObject(file);
                if (values == null) continue;
                SharedPreferences sp = ctx.getSharedPreferences(file, Context.MODE_PRIVATE);
                Map<String, ?> current = sp.getAll();
                SharedPreferences.Editor ed = sp.edit();
                edits.add(ed);
                for (Iterator<String> it = values.keys(); it.hasNext(); ) {
                    String key = it.next();
                    if (skipped(key)) continue;
                    JSONObject v = values.optJSONObject(key);
                    if (v == null) continue;
                    if (!sameType(current.get(key), v.optString("t"))) continue;
                    switch (v.optString("t")) {
                        case "b": ed.putBoolean(key, v.getBoolean("v")); break;
                        case "i": ed.putInt(key, v.getInt("v")); break;
                        case "l": ed.putLong(key, v.getLong("v")); break;
                        case "f": ed.putFloat(key, (float) v.getDouble("v")); break;
                        case "s": ed.putString(key, v.getString("v")); break;
                        case "set": {
                            Set<String> set = new HashSet<>();
                            JSONArray a = v.getJSONArray("v");
                            for (int i = 0; i < a.length(); i++) set.add(a.getString(i));
                            ed.putStringSet(key, set);
                            break;
                        }
                        default: continue;
                    }
                    count++;
                }
            }
        }
        for (SharedPreferences.Editor ed : edits) ed.commit();
        JSONObject files = root.optJSONObject("files");
        if (files != null) {
            for (Iterator<String> it = files.keys(); it.hasNext(); ) {
                String name = it.next();
                File target = fileFor(ctx, name);
                if (target == null) continue;
                String text = files.optString(name, null);
                if (text == null || text.length() > MAX_FILE_BYTES) continue;
                File dir = target.getParentFile();
                if (dir != null && !dir.isDirectory() && !dir.mkdirs()) continue;
                File tmp = new File(target.getPath() + ".part");
                try (OutputStream o = new FileOutputStream(tmp)) {
                    o.write(text.getBytes(StandardCharsets.UTF_8));
                }
                if (!tmp.renameTo(target)) {
                    target.delete();
                    if (!tmp.renameTo(target)) {
                        tmp.delete();
                        continue;
                    }
                }
                count++;
            }
        }
        return count;
    }

    /** A key this phone has not stored yet takes any type; an existing one only its own. */
    private static boolean sameType(Object cur, String tag) {
        if (cur == null) return true;
        switch (tag) {
            case "b": return cur instanceof Boolean;
            case "i": return cur instanceof Integer;
            case "l": return cur instanceof Long;
            case "f": return cur instanceof Float;
            case "s": return cur instanceof String;
            case "set": return cur instanceof Set;
            default: return false;
        }
    }

    /** Only the two kinds of file a backup carries, with safe names: never a path out of the app's files. */
    private static File fileFor(Context ctx, String name) {
        if (name.equals(TouchControlConfig.SAVED_LAYOUT_FILE)) return new File(ctx.getFilesDir(), name);
        if (name.startsWith("ona_profiles/")) {
            String leaf = name.substring("ona_profiles/".length());
            if (leaf.matches("[A-Za-z0-9_-]{1,64}\\.json")) return new File(new File(ctx.getFilesDir(), "ona_profiles"), leaf);
        }
        return null;
    }

    private static String read(File f) throws IOException {
        try (InputStream in = new FileInputStream(f)) {
            return new String(readAll(in, MAX_FILE_BYTES), StandardCharsets.UTF_8);
        }
    }

    private static byte[] readAll(InputStream in, long max) throws IOException {
        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
        byte[] buf = new byte[1 << 16];
        int n;
        while ((n = in.read(buf)) > 0) {
            b.write(buf, 0, n);
            if (b.size() > max) throw new IOException("file too large");
        }
        return b.toByteArray();
    }
}
