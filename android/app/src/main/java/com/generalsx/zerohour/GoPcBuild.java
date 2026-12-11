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

// GeneralsX @feature Flux Build 11/12/2026 2.0 personal (owner): the private Personal build tests PC rooms on the new
// GeneralsOnline service with the GO team, so it presents the checksum of GO's Windows release (the server refuses
// a join from another build). The checksum is GO's GlobalData::generateExeCRC() of v2026.12: rotate-left-and-add over
// the whole executable, then the version number (1.4); the engine adds the two .scb scripts (GlobalData.cpp,
// pcExeCrcFromDataPack). Sources, first that works:
//   1. GO's own endpoint for builds of other platforms: GET api.generals.online/api/v1/release_build?client=... (the
//      file's checksum; the version is added here) -- not enabled on live as of 11/12/2026;
//   2. the executable of the live release, from GO's CDN (manifest, store, zstd), hashed here.
// Only the Personal package runs this; every other package keeps its own checksum (GoDataUpdater, SetupActivity).
package com.generalsx.zerohour;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;

final class GoPcBuild {
    private GoPcBuild() {}

    static final String PERSONAL_PACKAGE = "com.generalsx.flux.personal";
    private static final String CDN = "https://cdn.generals.online/";
    private static final String API = "https://api.generals.online/api/v1/release_build?client=genonline_zerohour";
    private static final String PC_EXE = "genonline_zerohour.exe";
    private static final int PC_VERSION_NUMBER = (1 << 16) | 4;
    private static final byte[] REVISION_MARKER =
        "MARKER:OfficialLogicCRCRevision".getBytes(java.nio.charset.StandardCharsets.US_ASCII);
    private static final String PREFS = "go_pc_build";
    private static final String KEY_RELEASE = "release";

    static boolean isPersonal(Context ctx) {
        return PERSONAL_PACKAGE.equals(ctx.getPackageName());
    }

    private static long feed(long crc, int b) {
        long rotated = ((crc << 1) | (crc >>> 31)) & 0xFFFFFFFFL;
        return (rotated + (b & 0xFF)) & 0xFFFFFFFFL;
    }

    private static long addVersion(long crc) {
        for (int i = 0; i < 4; i++) crc = feed(crc, PC_VERSION_NUMBER >>> (8 * i));
        return crc;
    }

    /** Makes sure files/update/pc_exe_crc_seed.txt matches GO's live release. Throws when it cannot. */
    static void ensure(Context ctx, String release, GoDataUpdater.Progress progress) throws Exception {
        SharedPreferences p = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        if (release.equals(p.getString(KEY_RELEASE, null)) && DataPackInstaller.hasPcExeCrcSeed(ctx)) return;

        long seed = -1;
        long revision = 0;
        String source;
        try {
            JSONObject r = new JSONObject(new String(GoDataUpdater.fetch(API, 64 * 1024), "UTF-8"));
            long crc = r.optLong("crc", r.optLong("Crc", -1));
            if (crc >= 0) seed = addVersion(crc & 0xFFFFFFFFL);
            source = "GO release_build";
        } catch (Exception e) {
            source = null;
        }
        if (seed < 0) {
            byte[] manifest = GoDataUpdater.fetch(CDN + "v1/releases/zerohour/" + release + "/manifest.json", 1024 * 1024);
            JSONArray files = new JSONObject(new String(manifest, "UTF-8")).getJSONArray("files");
            String sha = null;
            long size = -1;
            for (int i = 0; i < files.length(); i++) {
                JSONObject f = files.getJSONObject(i);
                if (PC_EXE.equals(f.optString("path"))) {
                    sha = f.optString("sha256", "").trim().toLowerCase(java.util.Locale.ROOT);
                    size = f.optLong("size", -1);
                }
            }
            if (sha == null || !sha.matches("[0-9a-f]{64}") || size <= 0) throw new IOException("no " + PC_EXE + " in the " + release + " manifest");
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            HttpURLConnection c = GoDataUpdater.open(CDN + "v1/store/" + sha);
            long crc = 0, done = 0;
            int matched = 0;
            boolean marker = false;
            try (InputStream in = new com.github.luben.zstd.ZstdInputStream(c.getInputStream())) {
                byte[] buf = new byte[1 << 16];
                int n;
                while ((n = in.read(buf)) > 0) {
                    md.update(buf, 0, n);
                    for (int i = 0; i < n; i++) {
                        crc = feed(crc, buf[i]);
                        if (!marker) {
                            if (buf[i] == REVISION_MARKER[matched]) {
                                if (++matched == REVISION_MARKER.length) marker = true;
                            } else {
                                matched = buf[i] == REVISION_MARKER[0] ? 1 : 0;
                            }
                        }
                    }
                    done += n;
                    progress.on(done, size);
                }
            } finally {
                c.disconnect();
            }
            if (done != size || !sha.equals(GoDataUpdater.hex(md.digest()))) throw new IOException(PC_EXE + " check failed");
            seed = addVersion(crc);
            revision = marker ? 1 : 0;
            source = "GO " + release + " " + PC_EXE;
        }
        DataPackInstaller.writePcExeCrcSeed(ctx, seed, revision, release);
        p.edit().putString(KEY_RELEASE, release).apply();
        NetworkTrace.write(ctx, "[go-pc] PC checksum state " + seed + " from " + source);
    }

    /** The release on GO's live channel. */
    static String liveRelease() throws Exception {
        JSONObject channel = new JSONObject(new String(GoDataUpdater.fetch(CDN + "v1/channels/live/zerohour.json", 64 * 1024), "UTF-8"));
        String release = channel.optString("release", "");
        if (!release.matches("[0-9]+(\\.[0-9]+)*")) throw new IOException("bad channel release '" + release + "'");
        return release;
    }
}
