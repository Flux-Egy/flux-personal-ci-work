/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// GeneralsX @feature Flux Build 13/12/2026 2.0 personal: what the GeneralsOnline screen shows, read from the
// files themselves instead of from launcher preferences.
//
// Sign-in. A FLUX_GENONLINE build signs in inside the game (GenOnlineSignIn.cpp, OAuth PKCE at
// login.generals.online) and keeps the refresh token in <filesDir>/genonline/credentials.json
// (GenOnlineAuthInterface::GetCredentialsFilePath, CredentialStore.cpp; plain JSON off Windows/Apple:
// {"tokens": {serverKey: token}, "proxies": {...}}). The old launcher sign-in (playgenerals.online CheckLogin,
// generalsonline_session.txt) feeds GeneralsOnline_AndroidGlue.cpp, which GenOnline/cmake/zerohour-gameengine.cmake
// leaves out of these builds, so it no longer signs the game in. The launcher only says whether a session is saved
// and can forget it; token values are never read into a string that is shown, logged or kept.
//
// Community patch. The version is the file's own SHA-256, not the label the old installer wrote to preferences
// (that label stayed "QFE6A_..." after the file was replaced by 1.0.1 by hand). The hash is cached by size and
// modification time, so a 12 MB file is read once.
package com.generalsx.zerohour;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.util.Iterator;

final class GoLauncherState {
    private GoLauncherState() {}

    private static final String PREFS = "go_launcher_state";
    private static final String KEY_PATCH_SIZE = "patch_size";
    private static final String KEY_PATCH_MTIME = "patch_mtime";
    private static final String KEY_PATCH_SHA = "patch_sha256";

    // ---- sign-in ----------------------------------------------------------------------------------------------

    static File credentialsFile(Context ctx) {
        return new File(new File(ctx.getFilesDir(), "genonline"), "credentials.json");
    }

    /** Whether the game has a GeneralsOnline session saved on this device (a non-empty refresh token). */
    static boolean hasGameSession(Context ctx) {
        JSONObject doc = readCredentials(ctx);
        if (doc == null) {
            return false;
        }
        JSONObject tokens = doc.optJSONObject("tokens");
        if (tokens == null) {
            return false;
        }
        for (Iterator<String> it = tokens.keys(); it.hasNext(); ) {
            Object value = tokens.opt(it.next());
            if (value instanceof String && !((String) value).isEmpty()) {
                return true;
            }
        }
        return false;
    }

    /**
     * Forgets the saved session: empties "tokens" and keeps everything else in the file, written to a temporary
     * file and renamed over the old one, as CredentialStore does. A file that cannot be parsed is left alone.
     * Returns true when no session is saved afterwards.
     */
    static boolean forgetGameSession(Context ctx) {
        File file = credentialsFile(ctx);
        if (!file.isFile()) {
            return true;
        }
        JSONObject doc = readCredentials(ctx);
        if (doc == null) {
            NetworkTrace.write(ctx, "[go-signin] credentials file unreadable, left as it is");
            return false;
        }
        try {
            doc.put("tokens", new JSONObject());
            File tmp = new File(file.getParentFile(), file.getName() + ".tmp");
            try (FileOutputStream out = new FileOutputStream(tmp)) {
                out.write(doc.toString().getBytes("UTF-8"));
                out.getFD().sync();
            }
            tmp.setReadable(false, false);
            tmp.setReadable(true, true);
            tmp.setWritable(false, false);
            tmp.setWritable(true, true);
            if (!tmp.renameTo(file)) {
                tmp.delete();
                NetworkTrace.write(ctx, "[go-signin] could not replace the credentials file");
                return false;
            }
        } catch (Exception e) {
            NetworkTrace.write(ctx, "[go-signin] sign-out failed: " + e.getClass().getSimpleName());
            return false;
        }
        NetworkTrace.write(ctx, "[go-signin] saved session removed");
        return !hasGameSession(ctx);
    }

    private static JSONObject readCredentials(Context ctx) {
        File file = credentialsFile(ctx);
        if (!file.isFile() || file.length() <= 0 || file.length() > 1024 * 1024) {
            return null;
        }
        try (InputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] buf = new byte[8192];
            int n;
            while ((n = in.read(buf)) > 0) {
                bytes.write(buf, 0, n);
            }
            return new JSONObject(bytes.toString("UTF-8"));
        } catch (Exception e) {
            return null;
        }
    }

    // ---- community patch --------------------------------------------------------------------------------------

    /**
     * GeneralsOnline Community Patch 1.0.1 (community_patch.gpk, a plain BIG, 12,828,460 bytes), the file a PC
     * Standard room is hashed with (INI CRC DFA98234 with the GO pack; diary 12/12/2026). The full SHA-256 was not
     * kept in the repository; its first and last digits and the size are, and together they leave no room for an
     * accidental match. Replace with the full hash when it is written down.
     */
    private static final long PATCH_101_SIZE = 12828460L;
    private static final String PATCH_101_SHA_START = "6a02aca9";
    private static final String PATCH_101_SHA_END = "629775";
    static final String PATCH_101 = "1.0.1";

    /** The installed patch's SHA-256 (cached), or null when there is no patch file or it cannot be read. Blocking. */
    static String patchSha256(Context ctx) {
        File file = DataPackInstaller.communityPatchFile();
        if (!file.isFile()) {
            return null;
        }
        SharedPreferences p = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        long size = file.length();
        long mtime = file.lastModified();
        String cached = p.getString(KEY_PATCH_SHA, null);
        if (cached != null && p.getLong(KEY_PATCH_SIZE, -1) == size && p.getLong(KEY_PATCH_MTIME, -1) == mtime) {
            return cached;
        }
        try (InputStream in = new FileInputStream(file)) {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] buf = new byte[1 << 16];
            int n;
            while ((n = in.read(buf)) > 0) {
                md.update(buf, 0, n);
            }
            String sha = GoDataUpdater.hex(md.digest());
            p.edit().putLong(KEY_PATCH_SIZE, size).putLong(KEY_PATCH_MTIME, mtime).putString(KEY_PATCH_SHA, sha).apply();
            return sha;
        } catch (Exception e) {
            NetworkTrace.write(ctx, "[datapack] could not read the community patch: " + e.getClass().getSimpleName());
            return null;
        }
    }

    /** The cached hash only, without reading the file; null when it has not been computed for this file yet. */
    static String patchSha256IfKnown(Context ctx) {
        File file = DataPackInstaller.communityPatchFile();
        if (!file.isFile()) {
            return null;
        }
        SharedPreferences p = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        if (p.getLong(KEY_PATCH_SIZE, -1) != file.length() || p.getLong(KEY_PATCH_MTIME, -1) != file.lastModified()) {
            return null;
        }
        return p.getString(KEY_PATCH_SHA, null);
    }

    /** "1.0.1" for a known patch, or null for any other file (an older or changed patch). */
    static String knownPatchVersion(String sha, long size) {
        if (sha != null && size == PATCH_101_SIZE && sha.startsWith(PATCH_101_SHA_START) && sha.endsWith(PATCH_101_SHA_END)) {
            return PATCH_101;
        }
        return null;
    }

    /** Whether the installed patch is the one PC rooms are hashed with. Blocking (reads the file once). */
    static boolean hasPcRoomPatch(Context ctx) {
        File file = DataPackInstaller.communityPatchFile();
        return file.isFile() && PATCH_101.equals(knownPatchVersion(patchSha256(ctx), file.length()));
    }
}
