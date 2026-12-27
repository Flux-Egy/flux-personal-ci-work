/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.content.Context;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;

/**
 * GeneralsX @feature Flux Build 27/12/2026 Read-only remote mod catalog (Firebase Realtime
 * Database REST, GET only) with a 30-minute on-disk cache.
 */
final class ModCatalogRepository {
    private static final String ENDPOINT =
        "https://ks-general-mods-default-rtdb.asia-southeast1.firebasedatabase.app/mods.json";
    private static final String CACHE_NAME = "mod_catalog_cache.json";
    private static final long CACHE_TTL_MS = 30L * 60L * 1000L;
    private static final int CONNECT_TIMEOUT_MS = 15000;
    private static final int READ_TIMEOUT_MS = 20000;
    private static final int MAX_RESPONSE_BYTES = 12 * 1024 * 1024;

    static final class LoadResult {
        final List<RemoteMod> mods;
        final boolean fromCache;
        final boolean staleCache;
        final long savedAt;
        final String error;

        LoadResult(List<RemoteMod> mods, boolean fromCache, boolean staleCache,
                   long savedAt, String error) {
            this.mods = mods;
            this.fromCache = fromCache;
            this.staleCache = staleCache;
            this.savedAt = savedAt;
            this.error = error;
        }
    }

    private static final class CacheData {
        final List<RemoteMod> mods;
        final long savedAt;

        CacheData(List<RemoteMod> mods, long savedAt) {
            this.mods = mods;
            this.savedAt = savedAt;
        }
    }

    private ModCatalogRepository() {}

    static LoadResult load(Context ctx, boolean forceRefresh) throws IOException {
        CacheData cache = readCache(ctx);
        long now = System.currentTimeMillis();
        if (!forceRefresh && cache != null && now - cache.savedAt >= 0
                && now - cache.savedAt < CACHE_TTL_MS) {
            return new LoadResult(cache.mods, true, false, cache.savedAt, null);
        }
        try {
            List<RemoteMod> fresh = fetch();
            writeCache(ctx, fresh, now);
            return new LoadResult(fresh, false, false, now, null);
        } catch (IOException e) {
            if (cache != null) {
                return new LoadResult(cache.mods, true, true, cache.savedAt, e.getMessage());
            }
            throw e;
        }
    }

    static List<RemoteMod> cachedMods(Context ctx) {
        CacheData cache = readCache(ctx);
        return cache == null ? Collections.emptyList() : cache.mods;
    }

    private static List<RemoteMod> fetch() throws IOException {
        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(ENDPOINT).openConnection();
            connection.setRequestMethod("GET");
            connection.setConnectTimeout(CONNECT_TIMEOUT_MS);
            connection.setReadTimeout(READ_TIMEOUT_MS);
            connection.setUseCaches(false);
            connection.setRequestProperty("Accept", "application/json");
            int code = connection.getResponseCode();
            if (code != HttpURLConnection.HTTP_OK) {
                throw new IOException("Catalog server returned HTTP " + code);
            }
            String body;
            try (InputStream in = connection.getInputStream()) {
                body = readAll(in, MAX_RESPONSE_BYTES);
            }
            if (body.trim().isEmpty() || "null".equals(body.trim())) {
                return new ArrayList<>();
            }
            JSONObject root;
            try {
                root = new JSONObject(body);
            } catch (Exception e) {
                throw new IOException("Catalog response was not valid JSON");
            }
            List<RemoteMod> result = new ArrayList<>();
            java.util.Iterator<String> keys = root.keys();
            while (keys.hasNext()) {
                String key = keys.next();
                JSONObject item = root.optJSONObject(key);
                if (item == null) continue;
                RemoteMod mod = RemoteMod.fromJson(key, item);
                if (mod != null) result.add(mod);
            }
            Collections.sort(result, new Comparator<RemoteMod>() {
                @Override public int compare(RemoteMod a, RemoteMod b) {
                    return a.name.toLowerCase(Locale.ROOT)
                        .compareTo(b.name.toLowerCase(Locale.ROOT));
                }
            });
            return result;
        } catch (IOException e) {
            throw e;
        } catch (RuntimeException e) {
            throw new IOException("Could not load the mod catalog");
        } finally {
            if (connection != null) connection.disconnect();
        }
    }

    private static String readAll(InputStream in, int limit) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[16384];
        int n;
        while ((n = in.read(buffer)) != -1) {
            if (out.size() + n > limit) {
                throw new IOException("Catalog response is too large");
            }
            out.write(buffer, 0, n);
        }
        return new String(out.toByteArray(), StandardCharsets.UTF_8);
    }

    private static File cacheFile(Context ctx) {
        return new File(ctx.getFilesDir(), CACHE_NAME);
    }

    private static CacheData readCache(Context ctx) {
        File file = cacheFile(ctx);
        if (!file.isFile() || file.length() <= 0 || file.length() > MAX_RESPONSE_BYTES) {
            return null;
        }
        try (FileInputStream in = new FileInputStream(file)) {
            String raw = readAll(in, MAX_RESPONSE_BYTES);
            JSONObject root = new JSONObject(raw);
            long savedAt = root.optLong("savedAt", 0L);
            JSONArray items = root.optJSONArray("mods");
            if (items == null) return null;
            List<RemoteMod> mods = new ArrayList<>();
            for (int i = 0; i < items.length(); i++) {
                JSONObject item = items.optJSONObject(i);
                if (item == null) continue;
                RemoteMod mod = RemoteMod.fromJson(item.optString("id", ""), item);
                if (mod != null) mods.add(mod);
            }
            return new CacheData(mods, savedAt);
        } catch (Exception e) {
            return null;
        }
    }

    private static void writeCache(Context ctx, List<RemoteMod> mods, long savedAt) {
        JSONObject root = new JSONObject();
        JSONArray array = new JSONArray();
        try {
            root.put("savedAt", savedAt);
            for (RemoteMod mod : mods) {
                array.put(mod.toJson());
            }
            root.put("mods", array);
        } catch (Exception e) {
            return;
        }
        File target = cacheFile(ctx);
        File parent = target.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs()) return;
        File tmp = new File(parent, target.getName() + ".tmp");
        byte[] bytes = root.toString().getBytes(StandardCharsets.UTF_8);
        try (FileOutputStream out = new FileOutputStream(tmp)) {
            out.write(bytes);
            out.flush();
        } catch (IOException e) {
            tmp.delete();
            return;
        }
        if (!tmp.renameTo(target)) {
            if (target.exists() && !target.delete()) {
                tmp.delete();
                return;
            }
            if (!tmp.renameTo(target)) tmp.delete();
        }
    }
}
