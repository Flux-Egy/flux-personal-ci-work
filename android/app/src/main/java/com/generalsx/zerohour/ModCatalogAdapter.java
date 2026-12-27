/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.GradientDrawable;
import android.graphics.Typeface;
import android.os.Handler;
import android.os.Looper;
import android.text.TextUtils;
import android.util.LruCache;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import androidx.annotation.NonNull;
import androidx.recyclerview.widget.RecyclerView;

import com.google.android.material.button.MaterialButton;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * GeneralsX @feature Flux Build 27/12/2026 RecyclerView adapter for the remote mod catalog,
 * with a small memory + disk image cache.
 */
final class ModCatalogAdapter extends RecyclerView.Adapter<ModCatalogAdapter.Holder> {
    interface Listener {
        void onDownload(RemoteMod mod);
        void onRetry(RemoteMod mod);
    }

    static final class DownloadState {
        static final int NONE = 0;
        static final int ACTIVE = 1;
        static final int INSTALLING = 2;
        static final int FAILED = 3;

        final int state;
        final int progress;

        DownloadState(int state, int progress) {
            this.state = state;
            this.progress = progress;
        }
    }

    private final Context context;
    private final Listener listener;
    private final ImageCache images;
    private final List<RemoteMod> items = new ArrayList<>();
    private final Map<String, DownloadState> states = new HashMap<>();
    private final Set<String> installedKeys = new HashSet<>();

    ModCatalogAdapter(Context context, Listener listener) {
        this.context = context;
        this.listener = listener;
        this.images = new ImageCache(context);
    }

    void setData(List<RemoteMod> mods, Set<String> installed) {
        items.clear();
        if (mods != null) items.addAll(mods);
        installedKeys.clear();
        if (installed != null) installedKeys.addAll(installed);
        notifyDataSetChanged();
    }

    void setInstalled(Set<String> installed) {
        installedKeys.clear();
        if (installed != null) installedKeys.addAll(installed);
        notifyDataSetChanged();
    }

    void setDownloadStates(Map<String, DownloadState> next) {
        if (sameStates(states, next)) return;
        states.clear();
        if (next != null) {
            for (Map.Entry<String, DownloadState> entry : next.entrySet()) {
                if (entry.getValue() != null) states.put(entry.getKey(), entry.getValue());
            }
        }
        notifyDataSetChanged();
    }

    private static boolean sameStates(Map<String, DownloadState> a,
                                      Map<String, DownloadState> b) {
        if (a == b) return true;
        if (a == null || b == null) return false;
        if (a.size() != b.size()) return false;
        for (Map.Entry<String, DownloadState> entry : a.entrySet()) {
            DownloadState other = b.get(entry.getKey());
            DownloadState mine = entry.getValue();
            if (other == null) return false;
            if (mine == null) continue;
            if (mine.state != other.state || mine.progress != other.progress) return false;
        }
        return true;
    }

    void shutdown() {
        images.shutdown();
    }

    @Override
    public int getItemCount() {
        return items.size();
    }

    @NonNull
    @Override
    public Holder onCreateViewHolder(@NonNull ViewGroup parent, int viewType) {
        Context c = parent.getContext();
        LinearLayout root = new LinearLayout(c);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(c, 14);
        root.setPadding(pad, pad, pad, pad);
        GradientDrawable bg = new GradientDrawable();
        bg.setShape(GradientDrawable.RECTANGLE);
        bg.setCornerRadius(UiKit.dp(c, R.dimen.gzh_radius_card));
        bg.setColor(UiKit.color(c, R.color.gzh_surface_container));
        root.setBackground(bg);
        RecyclerView.LayoutParams lp = new RecyclerView.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = UiKit.dp(c, R.dimen.gzh_card_gap);
        root.setLayoutParams(lp);

        LinearLayout head = new LinearLayout(c);
        head.setOrientation(LinearLayout.HORIZONTAL);
        head.setGravity(Gravity.CENTER_VERTICAL);
        root.addView(head, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        int imageSize = UiKit.dp(c, 82);
        FrameLayout imageBox = new FrameLayout(c);
        GradientDrawable imageBg = new GradientDrawable();
        imageBg.setShape(GradientDrawable.RECTANGLE);
        imageBg.setCornerRadius(UiKit.dp(c, 12));
        imageBg.setColor(UiKit.color(c, R.color.gzh_surface_container_high));
        imageBox.setBackground(imageBg);
        imageBox.setClipToOutline(true);
        ImageView image = new ImageView(c);
        image.setScaleType(ImageView.ScaleType.CENTER_CROP);
        image.setVisibility(View.GONE);
        imageBox.addView(image, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        TextView initials = new TextView(c);
        initials.setGravity(Gravity.CENTER);
        initials.setTypeface(Typeface.DEFAULT_BOLD);
        initials.setTextSize(24f);
        initials.setTextColor(UiKit.color(c, R.color.gzh_primary));
        imageBox.addView(initials, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        head.addView(imageBox, new LinearLayout.LayoutParams(imageSize, imageSize));

        LinearLayout labels = new LinearLayout(c);
        labels.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams labelParams = new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        labelParams.setMarginStart(UiKit.dp(c, 12));
        head.addView(labels, labelParams);

        TextView title = UiKit.body(labels, "");
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setMaxLines(2);
        title.setEllipsize(TextUtils.TruncateAt.END);
        TextView meta = UiKit.caption(labels, "");
        TextView status = UiKit.caption(labels, "");
        status.setTypeface(Typeface.DEFAULT_BOLD);
        status.setVisibility(View.GONE);

        TextView description = UiKit.supporting(root, "");
        description.setMaxLines(3);
        description.setEllipsize(TextUtils.TruncateAt.END);

        ProgressBar progress = new ProgressBar(c, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(100);
        progress.setVisibility(View.GONE);
        LinearLayout.LayoutParams progressParams = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        progressParams.topMargin = UiKit.dp(c, 6);
        root.addView(progress, progressParams);

        MaterialButton button = UiKit.button(root, UiKit.BTN_TONAL, R.drawable.ic_gzh_download,
            c.getString(R.string.mod_catalog_download), () -> { });

        return new Holder(root, image, initials, title, meta, status, description, progress, button);
    }

    @Override
    public void onBindViewHolder(@NonNull Holder holder, int position) {
        RemoteMod mod = items.get(position);
        Context c = holder.itemView.getContext();
        holder.title.setText(mod.name);
        holder.initials.setText(initials(mod.name));
        images.load(mod.imageUrl, holder.image, holder.initials, initials(mod.name));

        List<String> parts = new ArrayList<>();
        if (!mod.creator.isEmpty()) parts.add(mod.creator);
        if (!mod.category.isEmpty()) parts.add(mod.category);
        if (mod.fileSizeBytes > 0) {
            parts.add(humanBytes(mod.fileSizeBytes));
        } else if (!mod.fileSizeText.isEmpty()) {
            parts.add(mod.fileSizeText);
        }
        if (!mod.date.isEmpty()) parts.add(mod.date);
        holder.meta.setText(TextUtils.join("  ·  ", parts));

        if (mod.description.isEmpty()) {
            holder.description.setVisibility(View.GONE);
        } else {
            holder.description.setVisibility(View.VISIBLE);
            holder.description.setText(mod.description);
        }

        boolean installed = installedKeys.contains(mod.installKey())
            || installedKeys.contains(RemoteMod.normalizeInstallKey(mod.name));
        DownloadState state = states.get(mod.displayFileName);
        holder.progress.setIndeterminate(false);
        holder.progress.setVisibility(View.GONE);
        holder.button.setVisibility(View.VISIBLE);
        holder.button.setEnabled(true);

        if (!mod.supportedFormat) {
            setStatus(holder.status, c.getString(R.string.mod_catalog_unsupported),
                R.color.gzh_status_warn);
            setButton(holder.button, c.getString(R.string.mod_catalog_unsupported_button), false,
                R.drawable.ic_gzh_info);
            holder.button.setVisibility(View.GONE);
        } else if (installed) {
            setStatus(holder.status, c.getString(R.string.mod_catalog_installed),
                R.color.gzh_status_ok);
            setButton(holder.button, c.getString(R.string.mod_catalog_installed), false,
                R.drawable.ic_gzh_check);
        } else if (state != null && state.state == DownloadState.ACTIVE) {
            String text = state.progress >= 0
                ? c.getString(R.string.mod_catalog_downloading, state.progress)
                : c.getString(R.string.mod_catalog_download_starting);
            setStatus(holder.status, text, R.color.gzh_primary);
            holder.progress.setVisibility(View.VISIBLE);
            if (state.progress >= 0) {
                holder.progress.setIndeterminate(false);
                holder.progress.setProgress(state.progress);
            } else {
                holder.progress.setIndeterminate(true);
            }
            holder.button.setVisibility(View.GONE);
        } else if (state != null && state.state == DownloadState.INSTALLING) {
            setStatus(holder.status, c.getString(R.string.mod_catalog_installing),
                R.color.gzh_primary);
            holder.progress.setVisibility(View.VISIBLE);
            holder.progress.setIndeterminate(true);
            holder.button.setVisibility(View.GONE);
        } else if (state != null && state.state == DownloadState.FAILED) {
            setStatus(holder.status, c.getString(R.string.mod_catalog_download_failed),
                R.color.gzh_status_error);
            setButton(holder.button, c.getString(R.string.mod_catalog_retry), true,
                R.drawable.ic_gzh_refresh);
            final RemoteMod target = mod;
            holder.button.setOnClickListener(v -> listener.onRetry(target));
        } else if (!mod.downloadable) {
            setStatus(holder.status, c.getString(R.string.mod_catalog_unavailable),
                R.color.gzh_status_warn);
            setButton(holder.button, c.getString(R.string.mod_catalog_unavailable), false,
                R.drawable.ic_gzh_info);
        } else {
            holder.status.setVisibility(View.GONE);
            setButton(holder.button, c.getString(R.string.mod_catalog_download), true,
                R.drawable.ic_gzh_download);
            final RemoteMod target = mod;
            holder.button.setOnClickListener(v -> listener.onDownload(target));
        }
    }

    private static void setStatus(TextView view, String text, int colorRes) {
        view.setText(text);
        view.setTextColor(UiKit.color(view.getContext(), colorRes));
        view.setVisibility(View.VISIBLE);
    }

    private static void setButton(MaterialButton button, String text, boolean enabled, int iconRes) {
        button.setText(text);
        button.setEnabled(enabled);
        button.setIconResource(iconRes);
    }

    private static String humanBytes(long bytes) {
        if (bytes < 1024) return bytes + " B";
        double value = bytes;
        String[] units = { "KB", "MB", "GB", "TB" };
        int unit = -1;
        do {
            value /= 1024.0;
            unit++;
        } while (value >= 1024.0 && unit < units.length - 1);
        return String.format(Locale.US, "%.1f %s", value, units[unit]);
    }

    private static String initials(String name) {
        StringBuilder sb = new StringBuilder();
        for (String word : name.trim().split("[\\s_\\-]+")) {
            if (!word.isEmpty() && sb.length() < 2) {
                sb.appendCodePoint(Character.toUpperCase(word.codePointAt(0)));
            }
        }
        return sb.length() == 0 ? "?" : sb.toString();
    }

    static final class Holder extends RecyclerView.ViewHolder {
        final ImageView image;
        final TextView initials;
        final TextView title;
        final TextView meta;
        final TextView status;
        final TextView description;
        final ProgressBar progress;
        final MaterialButton button;

        Holder(View itemView, ImageView image, TextView initials, TextView title, TextView meta,
               TextView status, TextView description, ProgressBar progress, MaterialButton button) {
            super(itemView);
            this.image = image;
            this.initials = initials;
            this.title = title;
            this.meta = meta;
            this.status = status;
            this.description = description;
            this.progress = progress;
            this.button = button;
        }
    }

    private static final class ImageCache {
        private static final int MAX_IMAGE_BYTES = 4 * 1024 * 1024;
        private static final int DISK_SIZE_LIMIT = 320;

        private final Context app;
        private final LruCache<String, Bitmap> memory;
        private final ExecutorService executor;
        private final Handler main;
        private final File dir;

        ImageCache(Context ctx) {
            app = ctx.getApplicationContext();
            memory = new LruCache<String, Bitmap>(8 * 1024) {
                @Override protected int sizeOf(String key, Bitmap value) {
                    return Math.max(1, value.getByteCount() / 1024);
                }
            };
            executor = Executors.newFixedThreadPool(3, task -> {
                Thread t = new Thread(task, "GeneralsX-ModImage");
                t.setDaemon(true);
                return t;
            });
            main = new Handler(Looper.getMainLooper());
            dir = new File(app.getCacheDir(), "mod_catalog_images");
        }

        void shutdown() {
            executor.shutdownNow();
        }

        void load(final String url, final ImageView image, final TextView initials,
                  final String fallback) {
            image.setTag(url);
            initials.setText(fallback);
            image.setVisibility(View.GONE);
            initials.setVisibility(View.VISIBLE);
            if (url == null || url.isEmpty() || !RemoteMod.isHttpUrl(url)) {
                image.setImageDrawable(null);
                return;
            }
            Bitmap cached = memory.get(url);
            if (cached != null) {
                show(url, image, initials, cached);
                return;
            }
            executor.execute(() -> {
                Bitmap bitmap = loadFromDisk(url);
                if (bitmap == null) bitmap = fetchAndStore(url);
                if (bitmap != null) memory.put(url, bitmap);
                final Bitmap shown = bitmap;
                if (shown == null) return;
                main.post(() -> {
                    if (url.equals(image.getTag())) show(url, image, initials, shown);
                });
            });
        }

        private void show(String url, ImageView image, TextView initials, Bitmap bitmap) {
            if (!url.equals(image.getTag())) return;
            image.setImageBitmap(bitmap);
            image.setVisibility(View.VISIBLE);
            initials.setVisibility(View.GONE);
        }

        private Bitmap loadFromDisk(String url) {
            File file = new File(dir, key(url));
            return file.isFile() ? decodeFile(file) : null;
        }

        private Bitmap fetchAndStore(String url) {
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL(url).openConnection();
                c.setConnectTimeout(10000);
                c.setReadTimeout(15000);
                c.setUseCaches(false);
                c.setRequestProperty("Accept", "image/*");
                if (c.getResponseCode() != HttpURLConnection.HTTP_OK) return null;
                byte[] data;
                try (InputStream in = c.getInputStream()) {
                    ByteArrayOutputStream out = new ByteArrayOutputStream();
                    byte[] buf = new byte[16384];
                    int n;
                    while ((n = in.read(buf)) != -1) {
                        if (out.size() + n > MAX_IMAGE_BYTES) return null;
                        out.write(buf, 0, n);
                    }
                    data = out.toByteArray();
                }
                Bitmap bitmap = decodeBytes(data);
                if (bitmap != null && (dir.isDirectory() || dir.mkdirs())) {
                    File tmp = new File(dir, key(url) + ".tmp");
                    File target = new File(dir, key(url));
                    try (FileOutputStream out = new FileOutputStream(tmp)) {
                        out.write(data);
                        out.flush();
                    }
                    if (!tmp.renameTo(target)) {
                        if (target.exists()) target.delete();
                        if (!tmp.renameTo(target)) tmp.delete();
                    }
                }
                return bitmap;
            } catch (Exception ignored) {
                return null;
            } finally {
                if (c != null) c.disconnect();
            }
        }

        private static Bitmap decodeFile(File file) {
            BitmapFactory.Options bounds = new BitmapFactory.Options();
            bounds.inJustDecodeBounds = true;
            BitmapFactory.decodeFile(file.getAbsolutePath(), bounds);
            if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null;
            BitmapFactory.Options opts = new BitmapFactory.Options();
            opts.inSampleSize = sampleSize(bounds.outWidth, bounds.outHeight);
            return BitmapFactory.decodeFile(file.getAbsolutePath(), opts);
        }

        private static Bitmap decodeBytes(byte[] data) {
            BitmapFactory.Options bounds = new BitmapFactory.Options();
            bounds.inJustDecodeBounds = true;
            BitmapFactory.decodeByteArray(data, 0, data.length, bounds);
            if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null;
            BitmapFactory.Options opts = new BitmapFactory.Options();
            opts.inSampleSize = sampleSize(bounds.outWidth, bounds.outHeight);
            return BitmapFactory.decodeByteArray(data, 0, data.length, opts);
        }

        private static int sampleSize(int width, int height) {
            int sample = 1;
            while (Math.min(width, height) / (sample * 2) >= DISK_SIZE_LIMIT) {
                sample *= 2;
            }
            return sample;
        }

        private static String key(String url) {
            try {
                MessageDigest md = MessageDigest.getInstance("SHA-1");
                byte[] digest = md.digest(url.getBytes(java.nio.charset.StandardCharsets.UTF_8));
                StringBuilder sb = new StringBuilder();
                for (byte b : digest) sb.append(String.format(Locale.ROOT, "%02x", b));
                return sb.toString();
            } catch (Exception e) {
                return Integer.toHexString(url.hashCode());
            }
        }
    }
}
