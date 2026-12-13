/*
**	Command & Conquer Generals Zero Hour(tm) -- Flux Android port
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @feature Flux Build 11/12/2026 2.0 beta (owner): before the game starts, the launcher checks the
// GeneralsOnline live channel and, when GO has published a newer data pack than the one this APK carries, downloads
// it with a progress dialog, so the phone keeps the PC clients' data (and INI checksum) without a new APK.
//
// The PC release layout (cdn.generals.online, read 11/12/2026):
//   v1/channels/live/zerohour.json          {"release": "2026.12.2", "manifest_sha256": "...", "sequence": n}
//   v1/releases/zerohour/<release>/manifest.json   files[] {path, sha256, size}
//   v1/store/<sha256>                        the file, zstd-compressed; the hash is of the uncompressed bytes
// The pack is data/genonline_zerohour@<release>.gpk, a plain BIG; it replaces GenOnline/genonline_zerohour.big
// (StdBIGFileSystem mounts every .big there). Every step is verified; any failure keeps the pack the game has.
package com.generalsx.zerohour;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.widget.LinearLayout;
import android.widget.TextView;

import com.google.android.material.dialog.MaterialAlertDialogBuilder;
import com.google.android.material.progressindicator.LinearProgressIndicator;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;

final class GoDataUpdater {
    private GoDataUpdater() {}

    /** The GO release whose client code and pack this APK carries (GenOnline/cmake: FLUX_GENONLINE_RELEASE_TAG). */
    static final String BUILTIN_RELEASE = "2026.12.2";
    private static final String CDN = "https://cdn.generals.online/";
    private static final String CHANNEL_URL = CDN + "v1/channels/live/zerohour.json";
    private static final String PREFS = "go_data_pack";
    private static final String KEY_RELEASE = "release";
    private static final String KEY_SHA = "sha256";
    // GeneralsX @feature Flux Build 13/12/2026 The release GO's live channel had at the last check, for the
    // launcher's "up to date" / "newer pack" line (GeneralsOnlineActivity) and the home screen's Updates card.
    private static final String KEY_LIVE_SEEN = "live_seen";
    private static final String PACK_NAME = "genonline_zerohour.big";
    private static final long MAX_PACK = 256L * 1024 * 1024;

    static File packFile(Context ctx) {
        File root = ctx.getExternalFilesDir(null);
        return new File(new File(root, "GenOnline"), PACK_NAME);
    }

    /** The release of a pack downloaded earlier that is newer than the APK's, or null (the APK's pack is used). */
    static String downloadedRelease(Context ctx) {
        SharedPreferences p = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        String r = p.getString(KEY_RELEASE, null);
        if (r == null || compare(r, BUILTIN_RELEASE) <= 0 || !packFile(ctx).isFile()) return null;
        return r;
    }

    /** The GO release the game uses now: a newer downloaded pack, or the one this APK carries. */
    static String currentRelease(Context ctx) {
        String have = downloadedRelease(ctx);
        return have != null ? have : BUILTIN_RELEASE;
    }

    /** The release GO's live channel had at the last check, or null if it was never reached. */
    static String liveSeen(Context ctx) {
        return ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY_LIVE_SEEN, null);
    }

    /** The live release seen at the last check when it is newer than the pack in use, else null. */
    static String newerLiveSeen(Context ctx) {
        String live = liveSeen(ctx);
        return live != null && compare(live, currentRelease(ctx)) > 0 ? live : null;
    }

    /** Reads GO's live channel (a few bytes, no download) and remembers its release. Blocking; throws when unreachable. */
    static String checkLive(Context ctx) throws Exception {
        return readChannel(ctx).optString("release", "");
    }

    private static JSONObject readChannel(Context ctx) throws Exception {
        JSONObject channel = new JSONObject(new String(fetch(CHANNEL_URL, 64 * 1024), "UTF-8"));
        String release = channel.optString("release", "");
        if (!release.matches("[0-9]+(\\.[0-9]+)*")) throw new IOException("bad channel release '" + release + "'");
        ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putString(KEY_LIVE_SEEN, release).apply();
        return channel;
    }

    /** Whether the asset copy must leave GenOnline/genonline_zerohour.big alone (a newer GO pack is installed). */
    static boolean keepDownloadedPack(Context ctx, String relPath) {
        return relPath != null && relPath.equals("GenOnline/" + PACK_NAME) && downloadedRelease(ctx) != null;
    }

    static int compare(String a, String b) {
        String[] x = a.split("[.\\-]"), y = b.split("[.\\-]");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            int u = i < x.length ? parse(x[i]) : 0, v = i < y.length ? parse(y[i]) : 0;
            if (u != v) return u < v ? -1 : 1;
        }
        return 0;
    }

    private static int parse(String s) {
        try { return Integer.parseInt(s); } catch (NumberFormatException e) { return 0; }
    }

    /** Checks GO, updates the pack when needed (with a dialog), then runs next on the UI thread -- always. */
    static void ensureCurrent(Activity a, Runnable next) {
        final Context app = a.getApplicationContext();
        LinearLayout box = new LinearLayout(a);
        box.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(a, 22);
        box.setPadding(pad, UiKit.dp(a, 8), pad, UiKit.dp(a, 4));
        final TextView label = new TextView(a);
        label.setText(R.string.go_update_checking);
        label.setTextColor(UiKit.color(a, R.color.gzh_on_surface_variant));
        box.addView(label);
        final LinearProgressIndicator bar = new LinearProgressIndicator(a);
        bar.setIndeterminate(true);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = UiKit.dp(a, 12);
        box.addView(bar, lp);
        final androidx.appcompat.app.AlertDialog[] dialog = new androidx.appcompat.app.AlertDialog[1];
        // The dialog appears only if the check takes a moment, so a quick "already current" never flashes one.
        final Runnable show = () -> {
            if (!a.isFinishing() && dialog[0] == null) {
                dialog[0] = new MaterialAlertDialogBuilder(a).setTitle(R.string.go_update_title).setView(box).setCancelable(false).show();
            }
        };
        label.postDelayed(show, 600);
        new Thread(() -> {
            String result = null;
            try {
                result = update(app, (done, total) -> a.runOnUiThread(() -> {
                    show.run();
                    label.setText(app.getString(R.string.go_update_progress, (int) (done * 100 / Math.max(1, total))));
                    bar.setIndeterminate(false);
                    bar.setProgressCompat((int) (done * 100 / Math.max(1, total)), true);
                }));
            } catch (Exception e) {
                NetworkTrace.write(app, "[go-data] update failed: " + e);
                final String why = e.getMessage() != null ? e.getMessage() : e.getClass().getSimpleName();
                a.runOnUiThread(() -> android.widget.Toast.makeText(a, app.getString(R.string.go_update_failed, why), android.widget.Toast.LENGTH_LONG).show());
            }
            // GeneralsX @feature Flux Build 11/12/2026 2.0 personal: the private Personal build also keeps the checksum of GO's
            // Windows release for PC rooms (GoPcBuild); a failure leaves it on its own checksum.
            if (GoPcBuild.isPersonal(app)) {
                try {
                    GoPcBuild.ensure(app, GoPcBuild.liveRelease(), (done, total) -> a.runOnUiThread(() -> {
                        show.run();
                        label.setText(app.getString(R.string.go_update_progress, (int) (done * 100 / Math.max(1, total))));
                        bar.setIndeterminate(false);
                        bar.setProgressCompat((int) (done * 100 / Math.max(1, total)), true);
                    }));
                } catch (Exception e) {
                    NetworkTrace.write(app, "[go-pc] PC checksum not updated: " + e);
                }
            }
            final String updated = result;
            a.runOnUiThread(() -> {
                label.removeCallbacks(show);
                if (dialog[0] != null) dialog[0].dismiss();
                if (updated != null) {
                    android.widget.Toast.makeText(a, app.getString(R.string.go_update_done, updated), android.widget.Toast.LENGTH_SHORT).show();
                }
                next.run();
            });
        }, "gx-go-data").start();
    }

    interface Progress { void on(long done, long total); }

    /** Returns the release installed now, or null when nothing changed. Throws on a failed download. */
    static String update(Context ctx, Progress progress) throws Exception {
        JSONObject channel = readChannel(ctx);
        String release = channel.optString("release", "");
        String manifestSha = channel.optString("manifest_sha256", "").trim().toLowerCase(java.util.Locale.ROOT);
        String current = currentRelease(ctx);
        NetworkTrace.write(ctx, "[go-data] live " + release + ", this phone " + current);
        if (compare(release, current) <= 0) return null;

        byte[] manifestBytes = fetch(CDN + "v1/releases/zerohour/" + release + "/manifest.json", 1024 * 1024);
        if (!manifestSha.isEmpty() && !manifestSha.equals(hex(MessageDigest.getInstance("SHA-256").digest(manifestBytes)))) {
            throw new IOException("manifest hash differs from the channel");
        }
        JSONArray files = new JSONObject(new String(manifestBytes, "UTF-8")).getJSONArray("files");
        String wanted = "data/genonline_zerohour@" + release + ".gpk";
        String sha = null;
        long size = -1;
        for (int i = 0; i < files.length(); i++) {
            JSONObject f = files.getJSONObject(i);
            if (wanted.equals(f.optString("path"))) {
                sha = f.optString("sha256", "").trim().toLowerCase(java.util.Locale.ROOT);
                size = f.optLong("size", -1);
            }
        }
        if (sha == null || !sha.matches("[0-9a-f]{64}") || size <= 0 || size > MAX_PACK) throw new IOException("no pack in the " + release + " manifest");

        File out = packFile(ctx);
        File dir = out.getParentFile();
        if (dir != null && !dir.isDirectory() && !dir.mkdirs()) throw new IOException("cannot create " + dir);
        File tmp = new File(dir, PACK_NAME + ".part");
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        HttpURLConnection c = open(CDN + "v1/store/" + sha);
        long written = 0;
        try (InputStream raw = c.getInputStream();
             InputStream in = new com.github.luben.zstd.ZstdInputStream(raw);
             OutputStream o = new FileOutputStream(tmp)) {
            byte[] buf = new byte[1 << 16];
            int n;
            long lastReport = 0;
            while ((n = in.read(buf)) > 0) {
                written += n;
                if (written > size) throw new IOException("pack larger than the manifest says");
                md.update(buf, 0, n);
                o.write(buf, 0, n);
                if (written - lastReport > 256 * 1024 || written == size) {
                    lastReport = written;
                    progress.on(written, size);
                }
            }
        } finally {
            c.disconnect();
        }
        if (written != size || !sha.equals(hex(md.digest()))) {
            tmp.delete();
            throw new IOException("pack check failed");
        }
        if (out.exists() && !out.delete()) { tmp.delete(); throw new IOException("cannot replace " + out); }
        if (!tmp.renameTo(out)) { tmp.delete(); throw new IOException("cannot write " + out); }
        ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putString(KEY_RELEASE, release).putString(KEY_SHA, sha).apply();
        NetworkTrace.write(ctx, "[go-data] installed GO pack " + release + " (" + size + " bytes)");
        return release;
    }

    static HttpURLConnection open(String url) throws IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        c.setConnectTimeout(8000);
        c.setReadTimeout(20000);
        c.setRequestProperty("User-Agent", "Flux-Android");
        if (c.getResponseCode() != 200) {
            int code = c.getResponseCode();
            c.disconnect();
            throw new IOException("HTTP " + code + " for " + url.substring(CDN.length()));
        }
        return c;
    }

    static byte[] fetch(String url, int limit) throws IOException {
        HttpURLConnection c = open(url);
        try (InputStream in = c.getInputStream()) {
            ByteArrayOutputStream b = new ByteArrayOutputStream();
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0) {
                b.write(buf, 0, n);
                if (b.size() > limit) throw new IOException("reply too large");
            }
            return b.toByteArray();
        } finally {
            c.disconnect();
        }
    }

    static String hex(byte[] d) {
        StringBuilder s = new StringBuilder();
        for (byte x : d) s.append(String.format("%02x", x & 0xff));
        return s.toString();
    }
}
