/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.net.Uri;

import org.json.JSONObject;

import java.util.List;
import java.util.Locale;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * GeneralsX @feature Flux Build 27/12/2026 Remote mod catalog entry (read-only Firebase REST).
 */
final class RemoteMod {
    private static final Pattern SIZE_PATTERN = Pattern.compile(
        "([0-9]+(?:[.,][0-9]+)?)\\s*([kmgt]?b)", Pattern.CASE_INSENSITIVE);

    final String id;
    final String name;
    final String category;
    final String creator;
    final String description;
    final String downloadUrl;
    final String file;
    final String fileSizeText;
    final long fileSizeBytes;
    final String imageUrl;
    final String date;
    final String uploaderName;
    final String displayFileName;
    final boolean supportedFormat;
    final boolean downloadable;

    private RemoteMod(String id, String name, String category, String creator, String description,
                      String downloadUrl, String file, String fileSizeText, long fileSizeBytes,
                      String imageUrl, String date, String uploaderName, String displayFileName,
                      boolean supportedFormat, boolean downloadable) {
        this.id = id;
        this.name = name;
        this.category = category;
        this.creator = creator;
        this.description = description;
        this.downloadUrl = downloadUrl;
        this.file = file;
        this.fileSizeText = fileSizeText;
        this.fileSizeBytes = fileSizeBytes;
        this.imageUrl = imageUrl;
        this.date = date;
        this.uploaderName = uploaderName;
        this.displayFileName = displayFileName;
        this.supportedFormat = supportedFormat;
        this.downloadable = downloadable;
    }

    static RemoteMod fromJson(String key, JSONObject o) {
        if (o == null) return null;
        String id = key == null ? "" : key.trim();
        if (id.isEmpty()) id = text(o, "id");
        if (id.isEmpty()) return null;

        String name = text(o, "name");
        if (name.isEmpty()) name = id;
        String category = text(o, "category");
        String creator = text(o, "creator");
        if (creator.isEmpty()) creator = text(o, "uploader_name");
        String description = text(o, "description");
        String rawUrl = text(o, "download_url");
        String downloadUrl = isHttpUrl(rawUrl) ? rawUrl : "";
        String file = text(o, "file");
        String sizeText = text(o, "file_size");
        long sizeBytes = parseSize(sizeText);
        String rawImage = text(o, "image_url");
        String imageUrl = isHttpUrl(rawImage) ? rawImage : "";
        String date = text(o, "date");
        String uploader = text(o, "uploader_name");

        String candidate = file;
        if (candidate.isEmpty() || !candidate.contains(".")) {
            String fromUrl = fileNameFromUrl(downloadUrl);
            if (!fromUrl.isEmpty()) candidate = fromUrl;
        }
        if (candidate.isEmpty()) candidate = name + ".zip";
        String displayName = safeFileName(candidate);
        if (displayName.isEmpty()) displayName = "mod-" + Math.abs(id.hashCode()) + ".zip";
        boolean supported = isSupportedArchiveName(displayName);
        boolean canDownload = supported && !downloadUrl.isEmpty();

        return new RemoteMod(id, name, category, creator, description, downloadUrl, file,
            sizeText, sizeBytes, imageUrl, date, uploader, displayName, supported, canDownload);
    }

    JSONObject toJson() {
        JSONObject o = new JSONObject();
        try {
            o.put("id", id);
            o.put("name", name);
            o.put("category", category);
            o.put("creator", creator);
            o.put("description", description);
            o.put("download_url", downloadUrl);
            o.put("file", file);
            o.put("file_size", fileSizeText);
            o.put("image_url", imageUrl);
            o.put("date", date);
            o.put("uploader_name", uploaderName);
        } catch (Exception ignored) {
        }
        return o;
    }

    String installKey() {
        return normalizeInstallKey(displayFileName);
    }

    // GeneralsX @feature Flux Build 27/12/2026 RAR archives are supported alongside ZIP.
    static boolean isSupportedArchiveName(String name) {
        String lower = name == null ? "" : name.trim().toLowerCase(Locale.ROOT);
        return lower.endsWith(".zip") || lower.endsWith(".rar");
    }

    static String normalizeInstallKey(String value) {
        String s = value == null ? "" : value.trim();
        String lower = s.toLowerCase(Locale.ROOT);
        if (lower.endsWith(".zip") || lower.endsWith(".rar")) {
            s = s.substring(0, s.length() - 4);
        }
        s = s.toLowerCase(Locale.ROOT).trim().replaceAll("\\s+", " ");
        return s;
    }

    static boolean isInstalled(RemoteMod mod, List<ModManager.Mod> installed) {
        if (mod == null || installed == null) return false;
        String fileKey = mod.installKey();
        String nameKey = normalizeInstallKey(mod.name);
        for (ModManager.Mod local : installed) {
            String localName = normalizeInstallKey(local.name);
            String folder = normalizeInstallKey(local.dir == null ? "" : local.dir.getName());
            if (localName.equals(fileKey) || folder.equals(fileKey)
                    || localName.equals(nameKey) || folder.equals(nameKey)) {
                return true;
            }
        }
        return false;
    }

    static long parseSize(String raw) {
        if (raw == null) return 0L;
        String s = raw.trim();
        if (s.isEmpty()) return 0L;
        if (s.matches("[0-9]+")) {
            try {
                return Long.parseLong(s);
            } catch (NumberFormatException ignored) {
                return 0L;
            }
        }
        Matcher m = SIZE_PATTERN.matcher(s);
        if (!m.find()) return 0L;
        try {
            double value = Double.parseDouble(m.group(1).replace(',', '.'));
            String unit = m.group(2).toLowerCase(Locale.ROOT);
            int power = unit.startsWith("k") ? 1 : unit.startsWith("m") ? 2
                : unit.startsWith("g") ? 3 : unit.startsWith("t") ? 4 : 0;
            double bytes = value * Math.pow(1024.0, power);
            if (bytes < 0 || bytes > (double) Long.MAX_VALUE) return 0L;
            return (long) bytes;
        } catch (RuntimeException e) {
            return 0L;
        }
    }

    static String safeFileName(String raw) {
        String s = raw == null ? "" : raw.trim();
        int slash = Math.max(s.lastIndexOf('/'), s.lastIndexOf('\\'));
        if (slash >= 0) s = s.substring(slash + 1);
        s = s.replace('\0', '_');
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < s.length() && out.length() < 120; i++) {
            char c = s.charAt(i);
            if (c < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?'
                    || c == '"' || c == '<' || c == '>' || c == '|') {
                out.append('_');
            } else {
                out.append(c);
            }
        }
        String result = out.toString().trim();
        while (result.startsWith(".")) {
            result = "_" + result.substring(1);
        }
        while (result.endsWith(".")) {
            result = result.substring(0, result.length() - 1).trim();
        }
        if ("_".equals(result) || ".".equals(result) || "..".equals(result)) return "";
        return result;
    }

    private static String fileNameFromUrl(String url) {
        if (url == null || url.isEmpty()) return "";
        try {
            String segment = Uri.parse(url).getLastPathSegment();
            return segment == null ? "" : segment;
        } catch (RuntimeException e) {
            return "";
        }
    }

    static boolean isHttpUrl(String url) {
        if (url == null) return false;
        String s = url.trim().toLowerCase(Locale.ROOT);
        return s.startsWith("https://") || s.startsWith("http://");
    }

    private static String text(JSONObject o, String key) {
        Object value = o.opt(key);
        if (value == null || value == JSONObject.NULL) return "";
        return String.valueOf(value).trim();
    }
}
