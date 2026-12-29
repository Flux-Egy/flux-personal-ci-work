package com.generalsx.zerohour;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Outline;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextUtils;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewOutlineProvider;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import org.json.JSONObject;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * In-app Flux Mods catalog browser backed by the public Firebase RTDB REST endpoints
 * (zero Firebase SDK bloat). Displays mod thumbnails, sizes, live download counts,
 * category filters, search, detail sheets, and streams downloads straight into
 * ModImportService (ZIP / RAR / RAR5 / 7z / BIG) for automatic installation.
 */
public class FluxModsActivity extends Activity {
    private static final String RTDB_BASE = "https://ks-general-mods-default-rtdb.asia-southeast1.firebasedatabase.app";
    private static final String URL_MODS = RTDB_BASE + "/mods.json";
    private static final String URL_DOWNLOADS = RTDB_BASE + "/mod_downloads.json";

    private static final int FILTER_ALL = 0;
    private static final int FILTER_ZH = 1;
    private static final int FILTER_GEN = 2;
    private static final int FILTER_INSTALLED = 3;
    private static final int REQ_POST_NOTIF = 4201;

    private static final class ModItem {
        String key;
        String name;
        String category;
        String creator;
        String uploader;
        String description;
        String imageUrl;
        String fileSize;
        String updatedAt;
        String downloadUrl;
        String fileName;
        long downloads;
        boolean installed;
    }

    private final ExecutorService worker = Executors.newFixedThreadPool(3);
    private final List<ModItem> allMods = new ArrayList<>();
    private final Map<String, Long> downloadCounts = new HashMap<>();
    private final Map<String, TextView> badgeViews = new HashMap<>();
    private LinearLayout listHost;
    private LinearLayout activeBanner;
    private TextView activeBannerText;
    private ProgressBar activeBannerBar;
    private TextView statusText;
    private ProgressBar loadingBar;
    private String searchQuery = "";
    private int activeFilter = FILTER_ALL;
    private boolean sortByPopular = true;
    private boolean destroyed = false;
    private AlertDialog activeDialog = null;

    private final FluxModsDownloadService.Listener dlListener = state -> {
        if (destroyed) return;
        updateActiveBanner();
        TextView badge = badgeViews.get(state.key);
        if (badge != null) {
            ModItem item = findByKey(state.key);
            if (state.status == FluxModsDownloadService.STATUS_DONE) {
                if (item != null) item.installed = true;
                markInstalled();
                renderList();
                Toast.makeText(this, state.message, Toast.LENGTH_LONG).show();
                return;
            }
            if (state.status == FluxModsDownloadService.STATUS_ERROR) {
                Toast.makeText(this, state.message, Toast.LENGTH_LONG).show();
            } else if (state.status == FluxModsDownloadService.STATUS_HTML_REDIRECT) {
                Toast.makeText(this, state.message, Toast.LENGTH_LONG).show();
                openInBrowser(state.url);
            }
            if (item != null) {
                styleBadge(badge, item, state);
            }
        } else if (state.status == FluxModsDownloadService.STATUS_DONE) {
            markInstalled();
            renderList();
            Toast.makeText(this, state.message, Toast.LENGTH_LONG).show();
        }
    };

    @Override
    protected void attachBaseContext(Context newBase) {
        super.attachBaseContext(LocaleHelper.wrap(newBase));
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        ThemeHelper.apply(this);
        super.onCreate(savedInstanceState);
        ThemeHelper.applyBars(this);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(UiKit.color(this, R.color.gzh_background));

        UiKit.appBarWithLeading(root, null,
            getString(R.string.flux_mods_title),
            getString(R.string.flux_mods_subtitle),
            R.drawable.ic_gzh_back, getString(android.R.string.cancel), this::finish,
            R.drawable.ic_gzh_refresh, getString(R.string.flux_mods_refresh), this::fetchCatalog);

        LinearLayout controls = new LinearLayout(this);
        controls.setOrientation(LinearLayout.VERTICAL);
        int padH = UiKit.dp(this, 14);
        controls.setPadding(padH, UiKit.dp(this, 8), padH, UiKit.dp(this, 6));

        EditText search = new EditText(this);
        search.setHint(R.string.flux_mods_search_hint);
        search.setSingleLine(true);
        search.setTextColor(0xFFECEFF1);
        search.setHintTextColor(0xFF78909C);
        search.setPadding(UiKit.dp(this, 14), UiKit.dp(this, 10), UiKit.dp(this, 14), UiKit.dp(this, 10));
        GradientDrawable searchBg = new GradientDrawable();
        searchBg.setColor(0xFF0F1923);
        searchBg.setCornerRadius(UiKit.dp(this, 14));
        searchBg.setStroke(2, 0x4400E5FF);
        search.setBackground(searchBg);
        search.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            @Override public void onTextChanged(CharSequence s, int a, int b, int c) {}
            @Override public void afterTextChanged(Editable s) {
                searchQuery = s == null ? "" : s.toString().trim().toLowerCase(Locale.ROOT);
                renderList();
            }
        });
        controls.addView(search, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        HorizontalScrollView filterScroll = new HorizontalScrollView(this);
        filterScroll.setHorizontalScrollBarEnabled(false);
        LinearLayout filterRow = new LinearLayout(this);
        filterRow.setOrientation(LinearLayout.HORIZONTAL);
        filterRow.setPadding(0, UiKit.dp(this, 8), 0, 0);
        String[] labels = {
            getString(R.string.flux_mods_filter_all),
            "Zero Hour",
            "Generals",
            getString(R.string.flux_mods_filter_installed)
        };
        for (int i = 0; i < labels.length; i++) {
            final int idx = i;
            filterRow.addView(makeChip(labels[i], activeFilter == idx, () -> {
                activeFilter = idx;
                rebuildFilters(filterRow, labels);
                renderList();
            }));
        }
        filterRow.addView(makeChip(sortByPopular ? getString(R.string.flux_mods_sort_popular) : getString(R.string.flux_mods_sort_name),
            false, () -> {
                sortByPopular = !sortByPopular;
                rebuildFilters(filterRow, labels);
                renderList();
            }));
        filterScroll.addView(filterRow);
        controls.addView(filterScroll);

        loadingBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        loadingBar.setIndeterminate(true);
        controls.addView(loadingBar, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, UiKit.dp(this, 4)));

        statusText = new TextView(this);
        statusText.setTextColor(0xFF90A4AE);
        statusText.setTextSize(12f);
        statusText.setPadding(0, UiKit.dp(this, 4), 0, 0);
        controls.addView(statusText);

        activeBanner = new LinearLayout(this);
        activeBanner.setOrientation(LinearLayout.VERTICAL);
        activeBanner.setVisibility(View.GONE);
        int bp = UiKit.dp(this, 10);
        activeBanner.setPadding(bp, bp, bp, bp);
        GradientDrawable abBg = new GradientDrawable();
        abBg.setColor(0xFF0B2532);
        abBg.setCornerRadius(UiKit.dp(this, 12));
        abBg.setStroke(2, 0xFF00E5FF);
        activeBanner.setBackground(abBg);
        LinearLayout abTop = new LinearLayout(this);
        abTop.setOrientation(LinearLayout.HORIZONTAL);
        abTop.setGravity(Gravity.CENTER_VERTICAL);
        activeBannerText = new TextView(this);
        activeBannerText.setTextColor(0xFFECEFF1);
        activeBannerText.setTextSize(11.5f);
        activeBannerText.setMaxLines(2);
        activeBannerText.setEllipsize(TextUtils.TruncateAt.END);
        abTop.addView(activeBannerText, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        TextView abCancel = new TextView(this);
        abCancel.setText(android.R.string.cancel);
        abCancel.setTextColor(0xFFFF8A80);
        abCancel.setTextSize(11.5f);
        abCancel.setTypeface(null, Typeface.BOLD);
        abCancel.setPadding(UiKit.dp(this, 10), UiKit.dp(this, 4), UiKit.dp(this, 4), UiKit.dp(this, 4));
        abCancel.setOnClickListener(v -> FluxModsDownloadService.cancelAll(this));
        abTop.addView(abCancel);
        activeBanner.addView(abTop);
        activeBannerBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        activeBannerBar.setMax(100);
        LinearLayout.LayoutParams abBarLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        abBarLp.topMargin = UiKit.dp(this, 6);
        activeBanner.addView(activeBannerBar, abBarLp);
        LinearLayout.LayoutParams abLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        abLp.topMargin = UiKit.dp(this, 6);
        controls.addView(activeBanner, abLp);

        root.addView(controls);

        ScrollView scroll = new ScrollView(this);
        listHost = new LinearLayout(this);
        listHost.setOrientation(LinearLayout.VERTICAL);
        listHost.setPadding(padH, UiKit.dp(this, 4), padH, UiKit.dp(this, 24));
        scroll.addView(listHost);
        root.addView(scroll, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        setContentView(root);
        InsetUtil.applySafeInsets(root);
        fetchCatalog();
    }

    private void rebuildFilters(LinearLayout row, String[] labels) {
        row.removeAllViews();
        for (int i = 0; i < labels.length; i++) {
            final int idx = i;
            row.addView(makeChip(labels[i], activeFilter == idx, () -> {
                activeFilter = idx;
                rebuildFilters(row, labels);
                renderList();
            }));
        }
        row.addView(makeChip(sortByPopular ? getString(R.string.flux_mods_sort_popular) : getString(R.string.flux_mods_sort_name),
            false, () -> {
                sortByPopular = !sortByPopular;
                rebuildFilters(row, labels);
                renderList();
            }));
    }

    private TextView makeChip(String text, boolean selected, Runnable onClick) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextSize(12f);
        tv.setTypeface(null, Typeface.BOLD);
        tv.setSingleLine(true);
        tv.setTextColor(selected ? 0xFF06151C : 0xFF00E5FF);
        int ph = UiKit.dp(this, 12), pv = UiKit.dp(this, 6);
        tv.setPadding(ph, pv, ph, pv);
        GradientDrawable gd = new GradientDrawable();
        gd.setCornerRadius(UiKit.dp(this, 16));
        gd.setColor(selected ? 0xFF00E5FF : 0xFF0B2532);
        gd.setStroke(2, 0xFF00B4D8);
        tv.setBackground(gd);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.setMarginEnd(UiKit.dp(this, 8));
        tv.setLayoutParams(lp);
        tv.setOnClickListener(v -> onClick.run());
        return tv;
    }

    @Override
    protected void onResume() {
        super.onResume();
        FluxModsDownloadService.addListener(dlListener);
        updateActiveBanner();
        if (!allMods.isEmpty()) {
            markInstalled();
            renderList();
        }
    }

    @Override
    protected void onPause() {
        FluxModsDownloadService.removeListener(dlListener);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        destroyed = true;
        FluxModsDownloadService.removeListener(dlListener);
        if (activeDialog != null && activeDialog.isShowing()) {
            activeDialog.dismiss();
        }
        worker.shutdownNow();
        super.onDestroy();
    }

    private ModItem findByKey(String key) {
        if (key == null) return null;
        for (ModItem item : allMods) {
            if (key.equals(item.key)) return item;
        }
        return null;
    }

    private void updateActiveBanner() {
        if (activeBanner == null) return;
        FluxModsDownloadService.State s = FluxModsDownloadService.getActiveState();
        if (s == null) {
            activeBanner.setVisibility(View.GONE);
            return;
        }
        activeBanner.setVisibility(View.VISIBLE);
        int count = FluxModsDownloadService.getActiveCount();
        String label = s.name + " — " + s.message;
        if (count > 1) {
            label = label + " (+" + (count - 1) + ")";
        }
        activeBannerText.setText(label);
        if (s.status == FluxModsDownloadService.STATUS_DOWNLOADING && s.pct >= 0) {
            activeBannerBar.setIndeterminate(false);
            activeBannerBar.setProgress(s.pct);
        } else {
            activeBannerBar.setIndeterminate(true);
        }
    }

    private void fetchCatalog() {
        loadingBar.setVisibility(View.VISIBLE);
        statusText.setText(R.string.flux_mods_loading);
        worker.execute(() -> {
            try {
                String dlJson = httpGetString(URL_DOWNLOADS);
                Map<String, Long> parsedDls = new HashMap<>();
                if (dlJson != null && dlJson.trim().startsWith("{")) {
                    JSONObject dlObj = new JSONObject(dlJson);
                    Iterator<String> it = dlObj.keys();
                    while (it.hasNext()) {
                        String k = it.next();
                        parsedDls.put(k, dlObj.optLong(k, 0L));
                    }
                }

                String modsJson = httpGetString(URL_MODS);
                if (modsJson == null || !modsJson.trim().startsWith("{")) {
                    throw new IOException("Empty catalog response");
                }
                JSONObject root = new JSONObject(modsJson);
                List<String> sortedKeys = new ArrayList<>();
                Iterator<String> keys = root.keys();
                while (keys.hasNext()) sortedKeys.add(keys.next());
                Collections.sort(sortedKeys);
                List<ModItem> parsed = new ArrayList<>();
                int idx = 0;
                for (String k : sortedKeys) {
                    JSONObject o = root.optJSONObject(k);
                    if (o == null) continue;
                    String status = o.optString("status", "");
                    if ("hidden".equalsIgnoreCase(status) || "deleted".equalsIgnoreCase(status)) continue;
                    ModItem item = new ModItem();
                    item.key = k;
                    item.name = optFirst(o, "Unnamed Mod", "name");
                    item.category = optFirst(o,
                        item.name.toLowerCase(Locale.ROOT).contains("zero hour") ? "Zero Hour Mod" : "Generals Mod",
                        "category");
                    item.creator = optFirst(o, "Unknown", "creator", "author");
                    item.uploader = optFirst(o, "KoSaw", "uploader_name");
                    item.description = optFirst(o, "", "description");
                    item.imageUrl = optFirst(o, "", "image_url", "image");
                    item.fileSize = optFirst(o, "N/A", "file_size", "size");
                    item.updatedAt = optFirst(o, "-", "updated_at", "date");
                    item.downloadUrl = optFirst(o, "", "download_url", "url");
                    item.fileName = optFirst(o, "", "file_name", "file");
                    Long byKey = parsedDls.get(k);
                    Long byIdx = parsedDls.get("mod_" + idx);
                    item.downloads = byKey != null ? byKey : (byIdx != null ? byIdx : 0L);
                    parsed.add(item);
                    idx++;
                }

                runOnUiThread(() -> {
                    if (destroyed) return;
                    downloadCounts.clear();
                    downloadCounts.putAll(parsedDls);
                    allMods.clear();
                    allMods.addAll(parsed);
                    markInstalled();
                    loadingBar.setVisibility(View.GONE);
                    renderList();
                });
            } catch (Exception e) {
                runOnUiThread(() -> {
                    if (destroyed) return;
                    loadingBar.setVisibility(View.GONE);
                    statusText.setText(getString(R.string.flux_mods_error, e.getMessage() == null ? "network" : e.getMessage()));
                });
            }
        });
    }

    private void markInstalled() {
        List<ModManager.Mod> localMods = ModManager.listMods(this);
        StringBuilder flat = new StringBuilder();
        for (ModManager.Mod m : localMods) {
            flat.append(cleanKey(m.name)).append('|').append(cleanKey(m.dir.getName())).append('|');
        }
        String all = flat.toString();
        for (ModItem item : allMods) {
            String key = cleanKey(item.name);
            String prefix = key.length() > 8 ? key.substring(0, 8) : key;
            item.installed = !prefix.isEmpty() && all.contains(prefix);
        }
    }

    private static String cleanKey(String raw) {
        if (raw == null) return "";
        return raw.replaceAll("(?i)\\bmod\\b", "").toLowerCase(Locale.ROOT).replaceAll("[^a-z0-9]", "");
    }

    private void renderList() {
        listHost.removeAllViews();
        badgeViews.clear();
        List<ModItem> shown = new ArrayList<>();
        for (ModItem item : allMods) {
            String catL = item.category.toLowerCase(Locale.ROOT);
            if (activeFilter == FILTER_ZH && !catL.contains("zero")) continue;
            if (activeFilter == FILTER_GEN && catL.contains("zero")) continue;
            if (activeFilter == FILTER_INSTALLED && !item.installed) continue;
            if (!searchQuery.isEmpty()
                    && !item.name.toLowerCase(Locale.ROOT).contains(searchQuery)
                    && !item.creator.toLowerCase(Locale.ROOT).contains(searchQuery)
                    && !item.description.toLowerCase(Locale.ROOT).contains(searchQuery)) {
                continue;
            }
            shown.add(item);
        }
        Collections.sort(shown, (a, b) -> {
            if (sortByPopular) {
                int c = Long.compare(b.downloads, a.downloads);
                if (c != 0) return c;
            }
            return a.name.compareToIgnoreCase(b.name);
        });
        statusText.setText(getString(R.string.flux_mods_count, shown.size(), allMods.size()));
        for (int i = 0; i < shown.size(); i++) {
            listHost.addView(buildModCard(i + 1, shown.get(i)));
        }
    }

    private View buildModCard(int num, ModItem item) {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.HORIZONTAL);
        card.setGravity(Gravity.CENTER_VERTICAL);
        int pad = UiKit.dp(this, 12);
        card.setPadding(pad, pad, pad, pad);

        GradientDrawable cardBg = new GradientDrawable();
        cardBg.setColor(0xFF0F1923);
        cardBg.setCornerRadius(UiKit.dp(this, 16));
        cardBg.setStroke(2, item.installed ? 0xFF10B981 : 0x6600E5FF);
        card.setBackground(cardBg);

        LinearLayout.LayoutParams cardLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        cardLp.bottomMargin = UiKit.dp(this, 10);
        card.setLayoutParams(cardLp);

        int thumbPx = UiKit.dp(this, 68);
        ImageView thumb = new ImageView(this);
        thumb.setScaleType(ImageView.ScaleType.CENTER_CROP);
        thumb.setBackgroundColor(0xFF131E2B);
        thumb.setOutlineProvider(new ViewOutlineProvider() {
            @Override public void getOutline(View view, Outline outline) {
                outline.setRoundRect(0, 0, view.getWidth(), view.getHeight(), UiKit.dp(FluxModsActivity.this, 12));
            }
        });
        thumb.setClipToOutline(true);
        card.addView(thumb, new LinearLayout.LayoutParams(thumbPx, thumbPx));
        loadThumbnail(thumb, item.imageUrl);

        LinearLayout info = new LinearLayout(this);
        info.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams infoLp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        infoLp.setMarginStart(UiKit.dp(this, 12));
        infoLp.setMarginEnd(UiKit.dp(this, 10));
        info.setLayoutParams(infoLp);

        TextView title = new TextView(this);
        title.setText(num + ". " + item.name);
        title.setTextColor(0xFFECEFF1);
        title.setTextSize(14f);
        title.setTypeface(null, Typeface.BOLD);
        title.setMaxLines(2);
        title.setEllipsize(TextUtils.TruncateAt.END);
        info.addView(title);

        String dlFmt = item.downloads >= 1000
            ? String.format(Locale.US, "%.1fK", item.downloads / 1000.0)
            : String.valueOf(item.downloads);
        TextView meta = new TextView(this);
        meta.setText(item.category + "  •  " + item.fileSize + "  •  \uD83D\uDCE5 " + dlFmt);
        meta.setTextColor(0xFF00E5FF);
        meta.setTextSize(11.5f);
        meta.setPadding(0, UiKit.dp(this, 3), 0, UiKit.dp(this, 3));
        info.addView(meta);

        TextView sub = new TextView(this);
        sub.setText("\uD83D\uDD52 " + item.updatedAt + "  •  " + item.creator);
        sub.setTextColor(0xFF78909C);
        sub.setTextSize(10.5f);
        sub.setMaxLines(1);
        sub.setEllipsize(TextUtils.TruncateAt.END);
        info.addView(sub);

        card.addView(info);

        TextView badge = new TextView(this);
        badge.setTextSize(10f);
        badge.setTypeface(null, Typeface.BOLD);
        badge.setSingleLine(true);
        badge.setPadding(UiKit.dp(this, 10), UiKit.dp(this, 6), UiKit.dp(this, 10), UiKit.dp(this, 6));
        FluxModsDownloadService.State st = FluxModsDownloadService.getState(item.key);
        styleBadge(badge, item, st);
        badgeViews.put(item.key, badge);
        card.addView(badge);

        card.setOnClickListener(v -> showDetail(item));
        return card;
    }

    private void styleBadge(TextView badge, ModItem item, FluxModsDownloadService.State st) {
        GradientDrawable badgeBg = new GradientDrawable();
        badgeBg.setCornerRadius(UiKit.dp(this, 12));
        if (st != null && st.isActive()) {
            String txt;
            if (st.status == FluxModsDownloadService.STATUS_QUEUED) {
                txt = getString(R.string.flux_mods_badge_queued);
            } else if (st.status == FluxModsDownloadService.STATUS_INSTALLING) {
                txt = getString(R.string.flux_mods_badge_installing);
            } else {
                txt = st.pct >= 0 ? (st.pct + "%") : "...";
            }
            badge.setText(txt);
            badge.setTextColor(0xFFFFD54F);
            badgeBg.setColor(0xFF2B220B);
            badgeBg.setStroke(2, 0xFFFFB300);
        } else if (item.installed) {
            badge.setText(R.string.flux_mods_badge_installed);
            badge.setTextColor(0xFF10B981);
            badgeBg.setColor(0xFF0B2920);
            badgeBg.setStroke(2, 0xFF10B981);
        } else {
            badge.setText(R.string.flux_mods_badge_download);
            badge.setTextColor(0xFF00E5FF);
            badgeBg.setColor(0xFF0B2532);
            badgeBg.setStroke(2, 0xFF00B4D8);
        }
        badge.setBackground(badgeBg);
    }

    private void showDetail(ModItem item) {
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(this, 16);
        body.setPadding(pad, UiKit.dp(this, 8), pad, pad);

        if (!item.imageUrl.isEmpty()) {
            ImageView banner = new ImageView(this);
            banner.setScaleType(ImageView.ScaleType.CENTER_CROP);
            banner.setBackgroundColor(0xFF131E2B);
            banner.setOutlineProvider(new ViewOutlineProvider() {
                @Override public void getOutline(View view, Outline outline) {
                    outline.setRoundRect(0, 0, view.getWidth(), view.getHeight(), UiKit.dp(FluxModsActivity.this, 14));
                }
            });
            banner.setClipToOutline(true);
            LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, UiKit.dp(this, 170));
            bp.bottomMargin = UiKit.dp(this, 10);
            body.addView(banner, bp);
            loadThumbnail(banner, item.imageUrl);
        }

        String dlFmt = item.downloads >= 1000
            ? String.format(Locale.US, "%.1fK", item.downloads / 1000.0)
            : String.valueOf(item.downloads);
        TextView stats = new TextView(this);
        stats.setText(item.category + "  •  " + item.fileSize + "  •  \uD83D\uDCE5 " + dlFmt
            + "\n" + item.creator + "  •  " + item.updatedAt);
        stats.setTextColor(0xFF00E5FF);
        stats.setTextSize(12.5f);
        stats.setPadding(0, 0, 0, UiKit.dp(this, 8));
        body.addView(stats);

        if (!item.description.isEmpty()) {
            TextView desc = new TextView(this);
            desc.setText(item.description);
            desc.setTextColor(0xFFCFD8DC);
            desc.setTextSize(13f);
            desc.setTextIsSelectable(true);
            body.addView(desc);
        }

        ScrollView sc = new ScrollView(this);
        sc.addView(body);

        AlertDialog.Builder b = new AlertDialog.Builder(this)
            .setTitle(item.name)
            .setView(sc)
            .setNegativeButton(android.R.string.cancel, null);
        if (!item.downloadUrl.isEmpty()) {
            FluxModsDownloadService.State st = FluxModsDownloadService.getState(item.key);
            if (st != null && st.isActive()) {
                b.setPositiveButton(R.string.flux_mods_cancel_download,
                    (d, w) -> FluxModsDownloadService.cancelOne(this, item.key));
            } else {
                b.setPositiveButton(R.string.flux_mods_download_install,
                    (d, w) -> startDownloadAndInstall(item));
            }
            b.setNeutralButton(R.string.flux_mods_open_browser, (d, w) -> openInBrowser(item.downloadUrl));
        }
        activeDialog = b.show();
    }

    private void openInBrowser(String url) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (Exception e) {
            Toast.makeText(this, e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    private void startDownloadAndInstall(ModItem item) {
        if (ModManager.gameRoot(this) == null) {
            Toast.makeText(this, R.string.mods_no_game_message, Toast.LENGTH_LONG).show();
            return;
        }
        if (Build.VERSION.SDK_INT >= 33
                && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] { Manifest.permission.POST_NOTIFICATIONS }, REQ_POST_NOTIF);
        }
        FluxModsDownloadService.enqueue(this, item.key, item.name, item.downloadUrl, item.fileName);
        Toast.makeText(this, getString(R.string.flux_mods_bg_started, item.name), Toast.LENGTH_SHORT).show();
        updateActiveBanner();
    }

    private static HttpURLConnection openWithRedirects(String urlStr, int maxRedirects) throws IOException {
        return FluxModsDownloadService.openWithRedirects(urlStr, maxRedirects);
    }

    private void loadThumbnail(ImageView target, String url) {
        target.setTag(url);
        if (url == null || url.isEmpty()) {
            target.setImageResource(android.R.drawable.ic_menu_gallery);
            return;
        }
        File cache = new File(getCacheDir(), "fluxmods_img_" + Math.abs(url.hashCode()) + ".png");
        if (cache.isFile() && cache.length() > 100) {
            Bitmap bmp = BitmapFactory.decodeFile(cache.getAbsolutePath());
            if (bmp != null) {
                target.setImageBitmap(bmp);
                return;
            }
        }
        target.setImageResource(android.R.drawable.ic_menu_gallery);
        worker.execute(() -> {
            try {
                HttpURLConnection conn = openWithRedirects(url, 4);
                Bitmap bmp;
                try (InputStream in = conn.getInputStream()) {
                    bmp = BitmapFactory.decodeStream(in);
                } finally {
                    conn.disconnect();
                }
                if (bmp != null) {
                    try (FileOutputStream fos = new FileOutputStream(cache)) {
                        bmp.compress(Bitmap.CompressFormat.PNG, 90, fos);
                    }
                    runOnUiThread(() -> {
                        if (!destroyed && url.equals(target.getTag())) {
                            target.setImageBitmap(bmp);
                        }
                    });
                }
            } catch (Exception ignored) {}
        });
    }

    private static String httpGetString(String urlStr) throws IOException {
        HttpURLConnection conn = openWithRedirects(urlStr, 4);
        try (InputStream in = new BufferedInputStream(conn.getInputStream());
             ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            byte[] buf = new byte[16 * 1024];
            int n;
            while ((n = in.read(buf)) >= 0) {
                out.write(buf, 0, n);
            }
            return out.toString(StandardCharsets.UTF_8.name());
        } finally {
            conn.disconnect();
        }
    }

    private static String optFirst(JSONObject obj, String fallback, String... keys) {
        for (String k : keys) {
            if (obj.has(k) && !obj.isNull(k)) {
                String v = String.valueOf(obj.opt(k)).trim();
                if (!v.isEmpty() && !"null".equalsIgnoreCase(v)) return v;
            }
        }
        return fallback;
    }
}
