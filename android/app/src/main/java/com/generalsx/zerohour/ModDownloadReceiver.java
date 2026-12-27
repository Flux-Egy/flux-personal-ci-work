/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.app.DownloadManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.widget.Toast;

import org.json.JSONObject;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Set;

/**
 * GeneralsX @feature Flux Build 27/12/2026 Background mod downloads: tracks DownloadManager ids
 * in SharedPreferences, imports finished ZIPs into Mods and keeps state across app restarts.
 */
public class ModDownloadReceiver extends BroadcastReceiver {
    private static final String PREFS = "mod_catalog_downloads";
    private static final String KEY_ACTIVE = "mod_catalog_active_downloads";
    private static final String KEY_ID_PREFIX = "mod_catalog_dl_";
    private static final Object LOCK = new Object();
    private static final Set<Long> PROCESSING = Collections.synchronizedSet(new HashSet<>());

    static final int STATUS_MISSING = -1;

    static final class Status {
        int status = STATUS_MISSING;
        long bytes = 0L;
        long total = -1L;
        int reason = 0;
        String localUri = "";
    }

    static final class ActiveDownload {
        final long downloadId;
        final String fileName;
        final String modId;
        final String modName;
        final String url;
        final long startedAt;

        ActiveDownload(long downloadId, String fileName, String modId, String modName,
                       String url, long startedAt) {
            this.downloadId = downloadId;
            this.fileName = fileName;
            this.modId = modId;
            this.modName = modName;
            this.url = url;
            this.startedAt = startedAt;
        }

        JSONObject toJson() {
            JSONObject o = new JSONObject();
            try {
                o.put("fileName", fileName);
                o.put("downloadId", downloadId);
                o.put("modId", modId);
                o.put("modName", modName);
                o.put("url", url);
                o.put("startedAt", startedAt);
            } catch (Exception ignored) {
            }
            return o;
        }

        static ActiveDownload fromJson(String raw) {
            try {
                JSONObject o = new JSONObject(raw);
                String fileName = o.optString("fileName", "");
                long id = o.optLong("downloadId", -1L);
                if (fileName.isEmpty() || id <= 0) return null;
                return new ActiveDownload(id, fileName, o.optString("modId", ""),
                    o.optString("modName", ""), o.optString("url", ""),
                    o.optLong("startedAt", 0L));
            } catch (Exception e) {
                return null;
            }
        }
    }

    static BroadcastReceiver register(Context ctx) {
        ModDownloadReceiver receiver = new ModDownloadReceiver();
        IntentFilter filter = new IntentFilter(DownloadManager.ACTION_DOWNLOAD_COMPLETE);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            ctx.registerReceiver(receiver, filter, Context.RECEIVER_EXPORTED);
        } else {
            ctx.registerReceiver(receiver, filter);
        }
        return receiver;
    }

    static void unregister(Context ctx, BroadcastReceiver receiver) {
        if (ctx == null || receiver == null) return;
        try {
            ctx.unregisterReceiver(receiver);
        } catch (IllegalArgumentException ignored) {
        }
    }

    static void track(Context ctx, long downloadId, RemoteMod mod) {
        if (ctx == null || mod == null || downloadId <= 0) return;
        ActiveDownload active = new ActiveDownload(downloadId, mod.displayFileName, mod.id,
            mod.name, mod.downloadUrl, System.currentTimeMillis());
        synchronized (LOCK) {
            SharedPreferences prefs = prefs(ctx);
            Set<String> stored = new HashSet<>(prefs.getStringSet(KEY_ACTIVE, Collections.emptySet()));
            Iterator<String> it = stored.iterator();
            while (it.hasNext()) {
                ActiveDownload old = ActiveDownload.fromJson(it.next());
                if (old == null || old.fileName.equals(active.fileName)) it.remove();
            }
            stored.add(active.toJson().toString());
            prefs.edit().putStringSet(KEY_ACTIVE, stored)
                .putLong(KEY_ID_PREFIX + active.fileName, downloadId).commit();
        }
    }

    static List<ActiveDownload> activeDownloads(Context ctx) {
        List<ActiveDownload> result = new ArrayList<>();
        if (ctx == null) return result;
        synchronized (LOCK) {
            Set<String> stored = prefs(ctx).getStringSet(KEY_ACTIVE, Collections.emptySet());
            for (String raw : stored) {
                ActiveDownload active = ActiveDownload.fromJson(raw);
                if (active != null) result.add(active);
            }
        }
        return result;
    }

    static ActiveDownload findByFileName(Context ctx, String fileName) {
        if (fileName == null) return null;
        for (ActiveDownload active : activeDownloads(ctx)) {
            if (fileName.equals(active.fileName)) return active;
        }
        return null;
    }

    static ActiveDownload findByDownloadId(Context ctx, long downloadId) {
        for (ActiveDownload active : activeDownloads(ctx)) {
            if (active.downloadId == downloadId) return active;
        }
        return null;
    }

    static long forget(Context ctx, String fileName) {
        if (ctx == null || fileName == null) return -1L;
        synchronized (LOCK) {
            SharedPreferences prefs = prefs(ctx);
            long oldId = prefs.getLong(KEY_ID_PREFIX + fileName, -1L);
            Set<String> stored = new HashSet<>(prefs.getStringSet(KEY_ACTIVE, Collections.emptySet()));
            Iterator<String> it = stored.iterator();
            while (it.hasNext()) {
                ActiveDownload old = ActiveDownload.fromJson(it.next());
                if (old == null || fileName.equals(old.fileName)) {
                    if (old != null) oldId = old.downloadId;
                    it.remove();
                }
            }
            prefs.edit().putStringSet(KEY_ACTIVE, stored)
                .remove(KEY_ID_PREFIX + fileName).commit();
            return oldId;
        }
    }

    private static void removeDownload(Context ctx, ActiveDownload active) {
        if (ctx == null || active == null) return;
        synchronized (LOCK) {
            SharedPreferences prefs = prefs(ctx);
            Set<String> stored = new HashSet<>(prefs.getStringSet(KEY_ACTIVE, Collections.emptySet()));
            Iterator<String> it = stored.iterator();
            while (it.hasNext()) {
                ActiveDownload old = ActiveDownload.fromJson(it.next());
                if (old == null || old.downloadId == active.downloadId
                        || active.fileName.equals(old.fileName)) {
                    it.remove();
                }
            }
            prefs.edit().putStringSet(KEY_ACTIVE, stored)
                .remove(KEY_ID_PREFIX + active.fileName).commit();
        }
    }

    private static SharedPreferences prefs(Context ctx) {
        return ctx.getApplicationContext().getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    static Status query(Context ctx, long downloadId) {
        Status status = new Status();
        if (ctx == null || downloadId <= 0) return status;
        DownloadManager dm = (DownloadManager) ctx.getApplicationContext()
            .getSystemService(Context.DOWNLOAD_SERVICE);
        if (dm == null) return status;
        return query(dm, downloadId);
    }

    static Status query(DownloadManager dm, long downloadId) {
        Status status = new Status();
        if (dm == null || downloadId <= 0) return status;
        DownloadManager.Query q = new DownloadManager.Query().setFilterById(downloadId);
        try (Cursor c = dm.query(q)) {
            if (c != null && c.moveToFirst()) {
                int statusCol = c.getColumnIndex(DownloadManager.COLUMN_STATUS);
                int bytesCol = c.getColumnIndex(DownloadManager.COLUMN_BYTES_DOWNLOADED_SO_FAR);
                int totalCol = c.getColumnIndex(DownloadManager.COLUMN_TOTAL_SIZE_BYTES);
                int reasonCol = c.getColumnIndex(DownloadManager.COLUMN_REASON);
                int localCol = c.getColumnIndex(DownloadManager.COLUMN_LOCAL_URI);
                if (statusCol >= 0) status.status = c.getInt(statusCol);
                if (bytesCol >= 0) status.bytes = Math.max(0L, c.getLong(bytesCol));
                if (totalCol >= 0) status.total = c.getLong(totalCol);
                if (reasonCol >= 0) status.reason = c.getInt(reasonCol);
                if (localCol >= 0) {
                    String local = c.getString(localCol);
                    if (local != null) status.localUri = local;
                }
            }
        } catch (RuntimeException ignored) {
        }
        return status;
    }

    @Override
    public void onReceive(Context context, Intent intent) {
        if (intent == null || !DownloadManager.ACTION_DOWNLOAD_COMPLETE.equals(intent.getAction())) {
            return;
        }
        long id = intent.getLongExtra(DownloadManager.EXTRA_DOWNLOAD_ID, -1L);
        if (id <= 0) return;
        final Context app = context.getApplicationContext();
        final ActiveDownload active = findByDownloadId(app, id);
        if (active == null) return;
        final PendingResult pending = goAsync();
        new Thread(() -> {
            try {
                handleDownload(app, active);
            } finally {
                pending.finish();
            }
        }, "GeneralsX-ModDownload").start();
    }

    private static void handleDownload(Context app, ActiveDownload active) {
        Status status = query(app, active.downloadId);
        if (status.status == DownloadManager.STATUS_SUCCESSFUL) {
            importCompleted(app, active);
        }
    }

    static void reconcileAsync(Context ctx) {
        if (ctx == null) return;
        final Context app = ctx.getApplicationContext();
        new Thread(() -> reconcile(app), "GeneralsX-ModReconcile").start();
    }

    static void importCompletedAsync(Context ctx, ActiveDownload active) {
        if (ctx == null || active == null) return;
        final Context app = ctx.getApplicationContext();
        new Thread(() -> importCompleted(app, active), "GeneralsX-ModImport").start();
    }

    static void reconcile(Context app) {
        DownloadManager dm = (DownloadManager) app.getSystemService(Context.DOWNLOAD_SERVICE);
        if (dm == null) return;
        for (ActiveDownload active : activeDownloads(app)) {
            Status status = query(dm, active.downloadId);
            if (status.status == DownloadManager.STATUS_SUCCESSFUL) {
                importCompleted(app, active);
            }
        }
    }

    private static void importCompleted(Context app, ActiveDownload active) {
        if (!PROCESSING.add(active.downloadId)) return;
        try {
            DownloadManager dm = (DownloadManager) app.getSystemService(Context.DOWNLOAD_SERVICE);
            File downloaded = resolveDownloadedFile(app, dm, active);
            if (downloaded == null) {
                removeDownload(app, active);
                postToast(app, app.getString(R.string.mod_catalog_import_failed,
                    active.fileName));
                return;
            }
            try {
                ModImportService.Result result = ModImportService.importDownloadedFile(app, downloaded);
                removeDownload(app, active);
                String label = active.modName == null || active.modName.trim().isEmpty()
                    ? result.installed.getName() : active.modName;
                postToast(app, app.getString(R.string.mod_catalog_installed_toast, label));
            } catch (ModImportService.ImportProblem e) {
                removeDownload(app, active);
                postToast(app, app.getString(e.messageRes));
            } catch (Exception e) {
                removeDownload(app, active);
                String detail = e.getMessage() == null || e.getMessage().trim().isEmpty()
                    ? e.getClass().getSimpleName() : e.getMessage();
                postToast(app, app.getString(R.string.mod_catalog_import_failed, detail));
            }
            deleteCacheCopy(app, downloaded);
        } finally {
            PROCESSING.remove(active.downloadId);
        }
    }

    private static File resolveDownloadedFile(Context app, DownloadManager dm,
                                              ActiveDownload active) {
        Status status = query(dm, active.downloadId);
        if (!status.localUri.isEmpty()) {
            try {
                Uri uri = Uri.parse(status.localUri);
                String scheme = uri.getScheme();
                if (scheme == null || "file".equalsIgnoreCase(scheme)) {
                    File file = uri.getPath() == null ? null : new File(uri.getPath());
                    if (file != null && file.isFile()) return file;
                } else if ("content".equalsIgnoreCase(scheme)) {
                    File copy = new File(app.getCacheDir(),
                        "mod_dl_" + active.downloadId + "_" + active.fileName);
                    try (InputStream in = app.getContentResolver().openInputStream(uri);
                         FileOutputStream out = new FileOutputStream(copy)) {
                        if (in == null) return null;
                        byte[] buf = new byte[65536];
                        int n;
                        while ((n = in.read(buf)) != -1) out.write(buf, 0, n);
                        out.flush();
                    } catch (Exception e) {
                        copy.delete();
                    }
                    if (copy.isFile()) return copy;
                }
            } catch (RuntimeException ignored) {
            }
        }
        File fallback = new File(
            Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS),
            active.fileName);
        return fallback.isFile() ? fallback : null;
    }

    private static void deleteCacheCopy(Context app, File file) {
        if (file == null) return;
        try {
            String cachePath = app.getCacheDir().getCanonicalPath();
            String filePath = file.getCanonicalPath();
            if (filePath.startsWith(cachePath + File.separator)) file.delete();
        } catch (IOException ignored) {
        }
    }

    private static void postToast(Context app, String message) {
        Handler main = new Handler(Looper.getMainLooper());
        main.post(() -> Toast.makeText(app, message, Toast.LENGTH_LONG).show());
    }
}
