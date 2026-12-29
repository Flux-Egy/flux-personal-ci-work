package com.generalsx.zerohour;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;

import androidx.core.app.NotificationCompat;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLDecoder;
import java.nio.charset.StandardCharsets;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.CopyOnWriteArraySet;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Foreground download + auto-install service for Flux Mods.
 * Keeps downloading and installing even if the user leaves FluxModsActivity
 * or switches apps, with a live progress notification and Cancel action.
 */
public class FluxModsDownloadService extends Service {
    public static final String ACTION_ENQUEUE = "com.generalsx.zerohour.action.FLUX_MOD_ENQUEUE";
    public static final String ACTION_CANCEL_ALL = "com.generalsx.zerohour.action.FLUX_MOD_CANCEL_ALL";
    public static final String ACTION_CANCEL_ONE = "com.generalsx.zerohour.action.FLUX_MOD_CANCEL_ONE";

    private static final String EXTRA_KEY = "key";
    private static final String EXTRA_NAME = "name";
    private static final String EXTRA_URL = "url";
    private static final String EXTRA_FILENAME = "fileName";

    private static final String CH_PROGRESS = "flux_mods_downloads";
    private static final String CH_DONE = "flux_mods_downloads_done";
    private static final int NOTIF_PROGRESS_ID = 42010;
    private static final int NOTIF_DONE_BASE = 42100;

    public static final int STATUS_QUEUED = 0;
    public static final int STATUS_DOWNLOADING = 1;
    public static final int STATUS_INSTALLING = 2;
    public static final int STATUS_DONE = 3;
    public static final int STATUS_ERROR = 4;
    public static final int STATUS_CANCELLED = 5;
    public static final int STATUS_HTML_REDIRECT = 6;

    public static final class State {
        public final String key;
        public final String name;
        public final String url;
        public final int status;
        public final int pct;
        public final long got;
        public final long total;
        public final String message;

        State(String key, String name, String url, int status, int pct, long got, long total, String message) {
            this.key = key;
            this.name = name;
            this.url = url;
            this.status = status;
            this.pct = pct;
            this.got = got;
            this.total = total;
            this.message = message;
        }

        public boolean isActive() {
            return status == STATUS_QUEUED || status == STATUS_DOWNLOADING || status == STATUS_INSTALLING;
        }
    }

    public interface Listener {
        void onStateChanged(State state);
    }

    private static final class Job {
        final String key;
        final String name;
        final String url;
        final String fileName;
        final AtomicBoolean cancelled = new AtomicBoolean(false);
        volatile ModImportService.CancellationSignal importCancel;

        Job(String key, String name, String url, String fileName) {
            this.key = key;
            this.name = name;
            this.url = url;
            this.fileName = fileName;
        }
    }

    private static final Map<String, State> STATES = Collections.synchronizedMap(new LinkedHashMap<>());
    private static final Map<String, Job> JOBS = Collections.synchronizedMap(new LinkedHashMap<>());
    private static final CopyOnWriteArraySet<Listener> LISTENERS = new CopyOnWriteArraySet<>();
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static int doneSeq = 0;

    private ExecutorService executor;
    private NotificationManager nm;
    private PowerManager.WakeLock wakeLock;
    private volatile int pendingCount = 0;
    private volatile Job currentJob = null;

    public static void addListener(Listener l) {
        if (l != null) LISTENERS.add(l);
    }

    public static void removeListener(Listener l) {
        if (l != null) LISTENERS.remove(l);
    }

    public static State getState(String key) {
        return key == null ? null : STATES.get(key);
    }

    public static State getActiveState() {
        synchronized (STATES) {
            for (State s : STATES.values()) {
                if (s.status == STATUS_DOWNLOADING || s.status == STATUS_INSTALLING) return s;
            }
            for (State s : STATES.values()) {
                if (s.status == STATUS_QUEUED) return s;
            }
        }
        return null;
    }

    public static int getActiveCount() {
        int n = 0;
        synchronized (STATES) {
            for (State s : STATES.values()) {
                if (s.isActive()) n++;
            }
        }
        return n;
    }

    public static void enqueue(Context ctx, String key, String name, String url, String fileName) {
        Intent i = new Intent(ctx, FluxModsDownloadService.class);
        i.setAction(ACTION_ENQUEUE);
        i.putExtra(EXTRA_KEY, key);
        i.putExtra(EXTRA_NAME, name);
        i.putExtra(EXTRA_URL, url);
        i.putExtra(EXTRA_FILENAME, fileName);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            ctx.startForegroundService(i);
        } else {
            ctx.startService(i);
        }
    }

    public static void cancelOne(Context ctx, String key) {
        Job j = JOBS.get(key);
        if (j != null) {
            j.cancelled.set(true);
            ModImportService.CancellationSignal ic = j.importCancel;
            if (ic != null) ic.cancel();
        }
        Intent i = new Intent(ctx, FluxModsDownloadService.class);
        i.setAction(ACTION_CANCEL_ONE);
        i.putExtra(EXTRA_KEY, key);
        ctx.startService(i);
    }

    public static void cancelAll(Context ctx) {
        synchronized (JOBS) {
            for (Job j : JOBS.values()) {
                j.cancelled.set(true);
                ModImportService.CancellationSignal ic = j.importCancel;
                if (ic != null) ic.cancel();
            }
        }
        Intent i = new Intent(ctx, FluxModsDownloadService.class);
        i.setAction(ACTION_CANCEL_ALL);
        ctx.startService(i);
    }

    private static void emit(State s) {
        STATES.put(s.key, s);
        MAIN.post(() -> {
            for (Listener l : LISTENERS) {
                try {
                    l.onStateChanged(s);
                } catch (Throwable ignored) {}
            }
        });
    }

    @Override
    public void onCreate() {
        super.onCreate();
        nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        ensureChannels();
        executor = Executors.newSingleThreadExecutor(r -> new Thread(r, "GeneralsX-FluxModsDL"));
        PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
        if (pm != null) {
            wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "GeneralsX:FluxModsDownload");
            wakeLock.setReferenceCounted(false);
        }
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        String action = intent == null ? null : intent.getAction();
        if (ACTION_CANCEL_ALL.equals(action)) {
            synchronized (JOBS) {
                for (Job j : JOBS.values()) {
                    j.cancelled.set(true);
                    if (j.importCancel != null) j.importCancel.cancel();
                }
            }
            if (pendingCount <= 0) {
                stopForegroundCompat();
                stopSelf();
            }
            return START_NOT_STICKY;
        }
        if (ACTION_CANCEL_ONE.equals(action)) {
            String key = intent.getStringExtra(EXTRA_KEY);
            Job j = key == null ? null : JOBS.get(key);
            if (j != null) {
                j.cancelled.set(true);
                if (j.importCancel != null) j.importCancel.cancel();
            }
            return START_NOT_STICKY;
        }
        if (!ACTION_ENQUEUE.equals(action)) {
            if (pendingCount <= 0) {
                stopSelf();
            }
            return START_NOT_STICKY;
        }

        String key = intent.getStringExtra(EXTRA_KEY);
        String name = intent.getStringExtra(EXTRA_NAME);
        String url = intent.getStringExtra(EXTRA_URL);
        String fileName = intent.getStringExtra(EXTRA_FILENAME);
        if (key == null || key.isEmpty() || url == null || url.isEmpty()) {
            if (pendingCount <= 0) stopSelf();
            return START_NOT_STICKY;
        }
        if (name == null || name.isEmpty()) name = key;

        // Always enter foreground immediately to satisfy Android O+/14+ startForegroundService contract.
        startForegroundCompat(buildProgressNotification(name, getString(R.string.flux_mods_queued), -1, true));

        Job existing = JOBS.get(key);
        if (existing != null && !existing.cancelled.get()) {
            return START_NOT_STICKY;
        }

        Job job = new Job(key, name, url, fileName == null ? "" : fileName);
        JOBS.put(key, job);
        synchronized (this) {
            pendingCount++;
        }
        emit(new State(job.key, job.name, job.url, STATUS_QUEUED, -1, 0L, 0L,
            getString(R.string.flux_mods_queued)));
        if (wakeLock != null && !wakeLock.isHeld()) {
            wakeLock.acquire(45 * 60 * 1000L);
        }

        executor.execute(() -> runJob(job));
        return START_NOT_STICKY;
    }

    private void runJob(Job job) {
        currentJob = job;
        File tmp = null;
        try {
            if (job.cancelled.get()) {
                finishCancelled(job);
                return;
            }
            if (ModManager.gameRoot(this) == null) {
                finishError(job, getString(R.string.mods_no_game_message));
                return;
            }

            emit(new State(job.key, job.name, job.url, STATUS_DOWNLOADING, -1, 0L, 0L,
                getString(R.string.flux_mods_downloading)));
            updateProgressNotification(job.name, getString(R.string.flux_mods_downloading), -1, true);

            HttpURLConnection conn = openWithRedirects(job.url, 8);
            String ct = String.valueOf(conn.getContentType()).toLowerCase(Locale.ROOT);
            if (ct.contains("text/html")) {
                conn.disconnect();
                emit(new State(job.key, job.name, job.url, STATUS_HTML_REDIRECT, -1, 0L, 0L,
                    getString(R.string.flux_mods_html_redirect)));
                postHtmlNotification(job);
                return;
            }

            String resolvedName = pickFileName(job.name, job.fileName,
                conn.getHeaderField("Content-Disposition"), conn.getURL().toString());
            long total = conn.getContentLengthLong();
            File dlDir = new File(getCacheDir(), "fluxmods_dl");
            if (!dlDir.isDirectory()) dlDir.mkdirs();
            tmp = new File(dlDir, "dl_" + System.currentTimeMillis() + "_"
                + resolvedName.replaceAll("[^A-Za-z0-9._-]", "_"));

            byte[] buf = new byte[64 * 1024];
            long got = 0L;
            long lastUi = 0L;
            long lastNotif = 0L;
            try (InputStream in = new BufferedInputStream(conn.getInputStream());
                 BufferedOutputStream out = new BufferedOutputStream(new FileOutputStream(tmp))) {
                int n;
                while ((n = in.read(buf)) >= 0) {
                    if (job.cancelled.get()) {
                        throw new CancelledException();
                    }
                    if (n == 0) continue;
                    out.write(buf, 0, n);
                    got += n;
                    long now = System.currentTimeMillis();
                    int pct = total > 0 ? (int) Math.min(100, (got * 100L) / total) : -1;
                    if (now - lastUi >= 200L) {
                        lastUi = now;
                        String text = pct >= 0
                            ? getString(R.string.flux_mods_downloading_pct, pct,
                                ModFingerprint.humanBytes(got), ModFingerprint.humanBytes(total))
                            : getString(R.string.flux_mods_downloading_bytes, ModFingerprint.humanBytes(got));
                        emit(new State(job.key, job.name, job.url, STATUS_DOWNLOADING, pct, got, total, text));
                    }
                    if (now - lastNotif >= 450L) {
                        lastNotif = now;
                        String text = pct >= 0
                            ? getString(R.string.flux_mods_downloading_pct, pct,
                                ModFingerprint.humanBytes(got), ModFingerprint.humanBytes(total))
                            : getString(R.string.flux_mods_downloading_bytes, ModFingerprint.humanBytes(got));
                        updateProgressNotification(job.name, text, pct, pct < 0);
                    }
                }
            } finally {
                conn.disconnect();
            }

            if (job.cancelled.get()) {
                throw new CancelledException();
            }

            emit(new State(job.key, job.name, job.url, STATUS_INSTALLING, 100, got, total,
                getString(R.string.flux_mods_installing)));
            updateProgressNotification(job.name, getString(R.string.flux_mods_installing), 100, true);

            ModImportService.CancellationSignal cancel = new ModImportService.CancellationSignal();
            job.importCancel = cancel;
            ModImportService.Result res = ModImportService.importLocalFile(this, tmp, resolvedName, cancel);
            String installedName = res.installed == null ? job.name : res.installed.getName();
            String okMsg = getString(R.string.flux_mods_installed_ok, installedName);
            emit(new State(job.key, job.name, job.url, STATUS_DONE, 100, got, total, okMsg));
            postDoneNotification(job.name, okMsg, true);
        } catch (CancelledException | ModImportService.ImportCancelledException ce) {
            finishCancelled(job);
        } catch (Exception e) {
            if (job.cancelled.get()) {
                finishCancelled(job);
            } else {
                String err = (e instanceof ModImportService.ImportProblem)
                    ? getString(((ModImportService.ImportProblem) e).messageRes)
                    : (e.getMessage() == null ? "Download failed" : e.getMessage());
                finishError(job, err);
            }
        } finally {
            if (tmp != null && tmp.exists()) {
                //noinspection ResultOfMethodCallIgnored
                tmp.delete();
            }
            JOBS.remove(job.key);
            currentJob = null;
            int left;
            synchronized (this) {
                pendingCount = Math.max(0, pendingCount - 1);
                left = pendingCount;
            }
            if (left == 0) {
                if (wakeLock != null && wakeLock.isHeld()) {
                    try { wakeLock.release(); } catch (Throwable ignored) {}
                }
                MAIN.post(() -> {
                    synchronized (FluxModsDownloadService.this) {
                        if (pendingCount == 0) {
                            stopForegroundCompat();
                            stopSelf();
                        }
                    }
                });
            }
        }
    }

    private void finishCancelled(Job job) {
        emit(new State(job.key, job.name, job.url, STATUS_CANCELLED, 0, 0L, 0L,
            getString(R.string.flux_mods_cancelled)));
    }

    private void finishError(Job job, String err) {
        emit(new State(job.key, job.name, job.url, STATUS_ERROR, 0, 0L, 0L, err));
        postDoneNotification(job.name, err, false);
    }

    private void startForegroundCompat(Notification notif) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            startForeground(NOTIF_PROGRESS_ID, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIF_PROGRESS_ID, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
        } else {
            startForeground(NOTIF_PROGRESS_ID, notif);
        }
    }

    private void stopForegroundCompat() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.N) {
            stopForeground(STOP_FOREGROUND_REMOVE);
        } else {
            stopForeground(true);
        }
    }

    private void ensureChannels() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O || nm == null) return;
        NotificationChannel prog = new NotificationChannel(
            CH_PROGRESS, getString(R.string.flux_mods_dl_channel), NotificationManager.IMPORTANCE_LOW);
        prog.setShowBadge(false);
        nm.createNotificationChannel(prog);

        NotificationChannel done = new NotificationChannel(
            CH_DONE, getString(R.string.flux_mods_done_channel), NotificationManager.IMPORTANCE_DEFAULT);
        nm.createNotificationChannel(done);
    }

    private Notification buildProgressNotification(String title, String text, int pct, boolean indeterminate) {
        Intent openIntent = new Intent(this, FluxModsActivity.class);
        openIntent.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        int piFlags = PendingIntent.FLAG_UPDATE_CURRENT
            | (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M ? PendingIntent.FLAG_IMMUTABLE : 0);
        PendingIntent openPi = PendingIntent.getActivity(this, 100, openIntent, piFlags);

        Intent cancelIntent = new Intent(this, FluxModsDownloadService.class);
        cancelIntent.setAction(ACTION_CANCEL_ALL);
        PendingIntent cancelPi = PendingIntent.getService(this, 101, cancelIntent, piFlags);

        int queuedExtra = Math.max(0, pendingCount - 1);
        String sub = queuedExtra > 0 ? getString(R.string.flux_mods_queue_more, queuedExtra) : null;

        NotificationCompat.Builder b = new NotificationCompat.Builder(this, CH_PROGRESS)
            .setSmallIcon(android.R.drawable.stat_sys_download)
            .setContentTitle(title)
            .setContentText(text)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .setContentIntent(openPi)
            .setProgress(100, Math.max(0, pct), indeterminate)
            .addAction(android.R.drawable.ic_menu_close_clear_cancel, getString(android.R.string.cancel), cancelPi);
        if (sub != null) b.setSubText(sub);
        return b.build();
    }

    private void updateProgressNotification(String title, String text, int pct, boolean indeterminate) {
        if (nm == null) return;
        try {
            nm.notify(NOTIF_PROGRESS_ID, buildProgressNotification(title, text, pct, indeterminate));
        } catch (SecurityException ignored) {}
    }

    private void postDoneNotification(String title, String text, boolean ok) {
        if (nm == null) return;
        Intent openIntent = new Intent(this, ok ? ModManagerActivity.class : FluxModsActivity.class);
        openIntent.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        int piFlags = PendingIntent.FLAG_UPDATE_CURRENT
            | (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M ? PendingIntent.FLAG_IMMUTABLE : 0);
        PendingIntent pi = PendingIntent.getActivity(this, 200 + (doneSeq & 63), openIntent, piFlags);
        Notification n = new NotificationCompat.Builder(this, CH_DONE)
            .setSmallIcon(ok ? android.R.drawable.stat_sys_download_done : android.R.drawable.stat_notify_error)
            .setContentTitle(title)
            .setContentText(text)
            .setAutoCancel(true)
            .setContentIntent(pi)
            .build();
        try {
            nm.notify(NOTIF_DONE_BASE + ((doneSeq++) % 20), n);
        } catch (SecurityException ignored) {}
    }

    private void postHtmlNotification(Job job) {
        if (nm == null) return;
        Intent browser = new Intent(Intent.ACTION_VIEW, Uri.parse(job.url));
        int piFlags = PendingIntent.FLAG_UPDATE_CURRENT
            | (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M ? PendingIntent.FLAG_IMMUTABLE : 0);
        PendingIntent pi = PendingIntent.getActivity(this, 300 + (doneSeq & 63), browser, piFlags);
        Notification n = new NotificationCompat.Builder(this, CH_DONE)
            .setSmallIcon(android.R.drawable.stat_sys_download_done)
            .setContentTitle(job.name)
            .setContentText(getString(R.string.flux_mods_html_redirect))
            .setAutoCancel(true)
            .setContentIntent(pi)
            .build();
        try {
            nm.notify(NOTIF_DONE_BASE + ((doneSeq++) % 20), n);
        } catch (SecurityException ignored) {}
    }

    static HttpURLConnection openWithRedirects(String urlStr, int maxRedirects) throws IOException {
        String current = urlStr;
        for (int i = 0; i <= maxRedirects; i++) {
            HttpURLConnection conn = (HttpURLConnection) new URL(current).openConnection();
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(20000);
            conn.setReadTimeout(45000);
            conn.setRequestProperty("User-Agent", "Mozilla/5.0 (Android) FluxBuild/2.0");
            int code = conn.getResponseCode();
            if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                String loc = conn.getHeaderField("Location");
                conn.disconnect();
                if (loc == null || loc.isEmpty()) throw new IOException("Redirect without Location");
                current = new URL(new URL(current), loc).toString();
                continue;
            }
            if (code < 200 || code >= 300) {
                conn.disconnect();
                throw new IOException("HTTP " + code);
            }
            return conn;
        }
        throw new IOException("Too many redirects");
    }

    private static String pickFileName(String modName, String listedFileName,
                                       String contentDisposition, String finalUrl) {
        if (contentDisposition != null) {
            int idx = contentDisposition.toLowerCase(Locale.ROOT).indexOf("filename=");
            if (idx >= 0) {
                String raw = contentDisposition.substring(idx + 9).trim().replace("\"", "");
                int semi = raw.indexOf(';');
                if (semi >= 0) raw = raw.substring(0, semi).trim();
                if (!raw.isEmpty()) return raw;
            }
        }
        if (listedFileName != null && !listedFileName.isEmpty() && listedFileName.contains(".")) {
            return listedFileName;
        }
        try {
            String path = new URL(finalUrl).getPath();
            String last = path.substring(path.lastIndexOf('/') + 1);
            last = URLDecoder.decode(last, StandardCharsets.UTF_8.name());
            if (!last.isEmpty() && last.contains(".")) return last;
        } catch (Exception ignored) {}
        String safe = modName.replaceAll("[^A-Za-z0-9._-]", "_");
        return safe.isEmpty() ? "mod.zip" : (safe + ".zip");
    }

    @Override
    public void onDestroy() {
        if (executor != null) executor.shutdownNow();
        if (wakeLock != null && wakeLock.isHeld()) {
            try { wakeLock.release(); } catch (Throwable ignored) {}
        }
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private static final class CancelledException extends IOException {
        CancelledException() { super("Cancelled"); }
    }
}
