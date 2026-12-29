package com.generalsx.zerohour;

import android.util.Base64;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;
import java.util.zip.CRC32;
import java.util.zip.Deflater;
import java.util.zip.Inflater;

/**
 * Computes a deterministic, shareable per-file fingerprint for a mod folder or active mod set
 * so two players running the same mod online can immediately identify any missing, extra,
 * or modified file (including peeking inside differing .big archive tables).
 */
final class ModFingerprint {
    static final String PREFIX = "FLUXMOD-FP1|";
    private static final int MAX_FILES = 2000;
    private static final int MAX_BIG_INNER_ENTRIES = 50000;
    private static final int MAX_BIG_DIFF_SHOW = 25;
    private static final int MAX_INNER_NAME_BYTES = 512;

    static final class FileEntry {
        final String relPath;
        final long size;
        final long crc32;

        FileEntry(String relPath, long size, long crc32) {
            this.relPath = relPath;
            this.size = size;
            this.crc32 = crc32;
        }
    }

    static final class Report {
        final String label;
        final String shortHash;
        final long totalBytes;
        final Map<String, FileEntry> files; // keyed by lower-case relPath

        Report(String label, String shortHash, long totalBytes, Map<String, FileEntry> files) {
            this.label = label;
            this.shortHash = shortHash;
            this.totalBytes = totalBytes;
            this.files = files;
        }
    }

    static final class Diff {
        final boolean identical;
        final String mineHash;
        final String friendHash;
        final String friendLabel;
        final List<String> missingOnMine = new ArrayList<>();
        final List<String> extraOnMine = new ArrayList<>();
        final List<String> different = new ArrayList<>();

        Diff(boolean identical, String mineHash, String friendHash, String friendLabel) {
            this.identical = identical;
            this.mineHash = mineHash;
            this.friendHash = friendHash;
            this.friendLabel = friendLabel;
        }
    }

    private ModFingerprint() {}

    static Report computeSingle(File modDir) throws IOException {
        return computeSet(modDir.getName(), Collections.singletonList(modDir));
    }

    static Report computeSet(String label, List<File> modDirs) throws IOException {
        TreeMap<String, FileEntry> files = new TreeMap<>();
        long totalBytes = 0;
        for (File dir : modDirs) {
            if (dir == null || !dir.isDirectory()) continue;
            String prefix = modDirs.size() > 1 ? (dir.getName() + "/") : "";
            collect(dir, dir, prefix, files);
        }
        MessageDigest sha = sha256();
        for (FileEntry e : files.values()) {
            totalBytes += e.size;
            sha.update((e.relPath.toLowerCase(Locale.ROOT) + "|" + e.size + "|" + Long.toHexString(e.crc32) + "\n")
                .getBytes(StandardCharsets.UTF_8));
        }
        byte[] digest = sha.digest();
        String shortHash = String.format(Locale.US, "%02X%02X-%02X%02X",
            digest[0] & 0xFF, digest[1] & 0xFF, digest[2] & 0xFF, digest[3] & 0xFF);
        return new Report(label, shortHash, totalBytes, files);
    }

    private static void collect(File root, File cur, String prefix, Map<String, FileEntry> out) throws IOException {
        if (out.size() >= MAX_FILES) return;
        File[] children = cur.listFiles();
        if (children == null) return;
        for (File f : children) {
            if (out.size() >= MAX_FILES) return;
            String name = f.getName();
            if (name.startsWith(".")) continue;
            if (f.isDirectory()) {
                collect(root, f, prefix, out);
            } else if (f.isFile()) {
                String rel = prefix + root.toPath().relativize(f.toPath()).toString().replace('\\', '/');
                long size = f.length();
                long crc = crc32OfFile(f);
                out.put(rel.toLowerCase(Locale.ROOT), new FileEntry(rel, size, crc));
            }
        }
    }

    private static long crc32OfFile(File f) throws IOException {
        CRC32 crc = new CRC32();
        byte[] buf = new byte[64 * 1024];
        try (FileInputStream in = new FileInputStream(f)) {
            int n;
            while ((n = in.read(buf)) >= 0) {
                if (n > 0) crc.update(buf, 0, n);
            }
        }
        return crc.getValue();
    }

    static String encode(Report r) {
        StringBuilder body = new StringBuilder();
        body.append(r.label.replace('|', '_')).append('\n');
        body.append(r.shortHash).append('\n');
        body.append(r.totalBytes).append('\n');
        for (FileEntry e : r.files.values()) {
            body.append(e.relPath.replace('\n', ' '))
                .append('\t').append(e.size)
                .append('\t').append(Long.toHexString(e.crc32))
                .append('\n');
        }
        byte[] raw = body.toString().getBytes(StandardCharsets.UTF_8);
        Deflater def = new Deflater(Deflater.BEST_COMPRESSION);
        def.setInput(raw);
        def.finish();
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[4096];
        while (!def.finished()) {
            int n = def.deflate(buf);
            out.write(buf, 0, n);
        }
        def.end();
        String b64 = Base64.encodeToString(out.toByteArray(), Base64.NO_WRAP);
        return PREFIX + r.shortHash + "|" + r.files.size() + "|" + b64;
    }

    static Report decode(String pasted) throws IOException {
        if (pasted == null) throw new IOException("Empty report");
        int start = pasted.indexOf(PREFIX);
        if (start < 0) throw new IOException("Missing FLUXMOD-FP1 header");
        String trimmed = pasted.substring(start).trim();
        int sp = trimmed.indexOf(' ');
        int nl = trimmed.indexOf('\n');
        int end = trimmed.length();
        if (sp >= 0 && sp < end) end = sp;
        if (nl >= 0 && nl < end) end = nl;
        trimmed = trimmed.substring(0, end);
        String[] parts = trimmed.split("\\|", 4);
        if (parts.length < 4) throw new IOException("Invalid fingerprint format");
        byte[] compressed = Base64.decode(parts[3], Base64.DEFAULT);
        Inflater inf = new Inflater();
        inf.setInput(compressed);
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[4096];
        try {
            while (!inf.finished() && out.size() < 4 * 1024 * 1024) {
                int n = inf.inflate(buf);
                if (n == 0 && inf.needsInput()) break;
                out.write(buf, 0, n);
            }
        } catch (Exception e) {
            throw new IOException("Corrupt fingerprint payload", e);
        } finally {
            inf.end();
        }
        String[] lines = out.toString(StandardCharsets.UTF_8.name()).split("\n");
        if (lines.length < 3) throw new IOException("Truncated fingerprint");
        String label = lines[0];
        String shortHash = lines[1];
        long totalBytes = Long.parseLong(lines[2]);
        TreeMap<String, FileEntry> map = new TreeMap<>();
        for (int i = 3; i < lines.length; i++) {
            String ln = lines[i];
            if (ln.isEmpty()) continue;
            String[] cols = ln.split("\t");
            if (cols.length < 3) continue;
            long sz = Long.parseLong(cols[1]);
            long crc = Long.parseLong(cols[2], 16);
            map.put(cols[0].toLowerCase(Locale.ROOT), new FileEntry(cols[0], sz, crc));
        }
        return new Report(label, shortHash, totalBytes, map);
    }

    static Diff compare(Report mine, Report friend) {
        boolean same = mine.shortHash.equalsIgnoreCase(friend.shortHash)
            && mine.files.size() == friend.files.size();
        Diff diff = new Diff(same, mine.shortHash, friend.shortHash, friend.label);
        for (Map.Entry<String, FileEntry> e : friend.files.entrySet()) {
            FileEntry local = mine.files.get(e.getKey());
            if (local == null) {
                diff.missingOnMine.add(e.getValue().relPath + " (" + humanBytes(e.getValue().size) + ")");
            } else if (local.size != e.getValue().size || local.crc32 != e.getValue().crc32) {
                diff.different.add(local.relPath
                    + "\n   • You: " + humanBytes(local.size) + " [" + String.format(Locale.US, "%08X", local.crc32) + "]"
                    + "\n   • Friend: " + humanBytes(e.getValue().size) + " [" + String.format(Locale.US, "%08X", e.getValue().crc32) + "]");
            }
        }
        for (Map.Entry<String, FileEntry> e : mine.files.entrySet()) {
            if (!friend.files.containsKey(e.getKey())) {
                diff.extraOnMine.add(e.getValue().relPath + " (" + humanBytes(e.getValue().size) + ")");
            }
        }
        if (!diff.missingOnMine.isEmpty() || !diff.extraOnMine.isEmpty() || !diff.different.isEmpty()) {
            Diff mismatch = new Diff(false, mine.shortHash, friend.shortHash, friend.label);
            mismatch.missingOnMine.addAll(diff.missingOnMine);
            mismatch.extraOnMine.addAll(diff.extraOnMine);
            mismatch.different.addAll(diff.different);
            return mismatch;
        }
        return diff;
    }

    /** Optional fast internal entry list of a .big archive (name -> size) for debugging. */
    static Map<String, Long> readBigTableSizes(File big) {
        TreeMap<String, Long> out = new TreeMap<>();
        if (big == null || !big.isFile() || big.length() < 16) return out;
        try (RandomAccessFile in = new RandomAccessFile(big, "r")) {
            int magic = in.readInt();
            if (magic != 0x42494746 && magic != 0x42494734) return out;
            in.readInt();
            int count = in.readInt();
            int headerSize = in.readInt();
            if (count < 0 || count > MAX_BIG_INNER_ENTRIES || headerSize < 16 || headerSize > big.length()) return out;
            long pos = 16;
            byte[] nameBuf = new byte[MAX_INNER_NAME_BYTES];
            for (int i = 0; i < count; i++) {
                if (pos + 9 > headerSize) break;
                in.readInt(); // offset
                long size = Integer.toUnsignedLong(in.readInt());
                pos += 8;
                int len = 0;
                int b;
                while ((b = in.read()) > 0 && len < MAX_INNER_NAME_BYTES && ++pos <= headerSize) {
                    nameBuf[len++] = (byte) b;
                }
                if (b == 0) pos++;
                String name = new String(nameBuf, 0, len, StandardCharsets.ISO_8859_1);
                if (!name.isEmpty() && out.size() < MAX_BIG_DIFF_SHOW * 400) {
                    out.put(name.toLowerCase(Locale.ROOT), size);
                }
            }
        } catch (IOException ignored) {}
        return out;
    }

    private static MessageDigest sha256() {
        try {
            return MessageDigest.getInstance("SHA-256");
        } catch (Exception e) {
            throw new IllegalStateException(e);
        }
    }

    static String humanBytes(long bytes) {
        if (bytes < 1024) return bytes + " B";
        if (bytes < 1024 * 1024) return String.format(Locale.US, "%.1f KB", bytes / 1024.0);
        if (bytes < 1024L * 1024 * 1024) return String.format(Locale.US, "%.1f MB", bytes / (1024.0 * 1024.0));
        return String.format(Locale.US, "%.2f GB", bytes / (1024.0 * 1024.0 * 1024.0));
    }
}
