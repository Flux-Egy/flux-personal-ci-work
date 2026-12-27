/*
 * Command & Conquer Generals Zero Hour(tm) - Flux Build (GeneralsX Android port)
 *
 * This program is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 */
package com.generalsx.zerohour;

import android.app.Activity;
import android.app.DownloadManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import com.google.android.material.button.MaterialButton;

import java.io.File;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * GeneralsX @feature Flux Build 27/12/2026 Remote mod catalog screen (read-only Firebase REST)
 * with search, category filters, background DownloadManager downloads and automatic ZIP import.
 */
public class ModCatalogActivity extends Activity implements ModCatalogAdapter.Listener {
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final ExecutorService worker = Executors.newSingleThreadExecutor(
        task -> new Thread(task, "GeneralsX-ModCatalog"));
    private final List<RemoteMod> allMods = new ArrayList<>();
    private final List<RemoteMod> shownMods = new ArrayList<>();
    private final Set<String> installedKeys = new HashSet<>();
    private final Set<String> orphanAttempted = new HashSet<>();
    private final Set<Long> installingIds = new HashSet<>();

    private BroadcastReceiver downloadReceiver;
    private ModCatalogAdapter adapter;
    private RecyclerView listView;
    private EditText search;
    private LinearLayout categoryRow;
    private TextView stateText;
    private ProgressBar loadingBar;
    private MaterialButton retryButton;

    private String query = "";
    private String selectedCategory = "";
    private String loadError;
    private boolean loading;
    private boolean loaded;
    private boolean offlineCache;
    private boolean orphanScanned;
    private boolean destroyed;
    private int lastActiveCount = -1;

    private final Runnable pollRunnable = new Runnable() {
        @Override public void run() {
            if (destroyed) return;
            pollDownloads();
            handler.postDelayed(this, 1000L);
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
        setTitle(R.string.mod_catalog_title);
        buildUi();
        downloadReceiver = ModDownloadReceiver.register(this);
        refreshInstalled();
        loadCatalog(false);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (downloadReceiver == null) downloadReceiver = ModDownloadReceiver.register(this);
        refreshInstalled();
        pollDownloads();
        handler.removeCallbacks(pollRunnable);
        handler.postDelayed(pollRunnable, 1000L);
        ModDownloadReceiver.reconcileAsync(this);
    }

    @Override
    protected void onPause() {
        handler.removeCallbacks(pollRunnable);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        destroyed = true;
        handler.removeCallbacks(pollRunnable);
        ModDownloadReceiver.unregister(this, downloadReceiver);
        if (adapter != null) adapter.shutdown();
        worker.shutdownNow();
        super.onDestroy();
    }

    private void buildUi() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(UiKit.color(this, R.color.gzh_background));
        UiKit.appBar(root,
            getString(SetupActivity.isGeneralsSelected(this)
                ? R.string.mods_overline_generals : R.string.mods_overline_zh),
            getString(R.string.mod_catalog_title),
            getString(R.string.mod_catalog_subtitle),
            R.drawable.ic_gzh_refresh, getString(R.string.mod_catalog_refresh),
            () -> loadCatalog(true));

        LinearLayout controls = new LinearLayout(this);
        controls.setOrientation(LinearLayout.VERTICAL);
        int gutter = getResources().getDimensionPixelSize(R.dimen.gzh_gutter);
        controls.setPadding(gutter, UiKit.dp(this, 4), gutter, UiKit.dp(this, 6));

        search = new EditText(this);
        search.setSingleLine(true);
        search.setHint(R.string.mod_catalog_search_hint);
        search.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int a, int b, int c) { }
            @Override public void onTextChanged(CharSequence s, int a, int b, int c) { }
            @Override public void afterTextChanged(Editable s) {
                String next = s.toString().trim().toLowerCase(Locale.ROOT);
                if (!next.equals(query)) {
                    query = next;
                    applyFilter();
                }
            }
        });
        controls.addView(search, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        HorizontalScrollView scroller = new HorizontalScrollView(this);
        scroller.setHorizontalScrollBarEnabled(false);
        categoryRow = new LinearLayout(this);
        categoryRow.setOrientation(LinearLayout.HORIZONTAL);
        scroller.addView(categoryRow, new HorizontalScrollView.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        controls.addView(scroller, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        loadingBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        loadingBar.setIndeterminate(true);
        loadingBar.setVisibility(View.GONE);
        LinearLayout.LayoutParams loadingParams = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, UiKit.dp(this, 4));
        controls.addView(loadingBar, loadingParams);

        stateText = UiKit.caption(controls, "");
        stateText.setTextColor(UiKit.color(this, R.color.gzh_on_surface_variant));

        retryButton = UiKit.button(controls, UiKit.BTN_TONAL, R.drawable.ic_gzh_refresh,
            getString(R.string.mod_catalog_retry_load), () -> loadCatalog(true));
        retryButton.setVisibility(View.GONE);
        root.addView(controls, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        listView = new RecyclerView(this);
        listView.setLayoutManager(new LinearLayoutManager(this));
        adapter = new ModCatalogAdapter(this, this);
        listView.setAdapter(adapter);
        listView.setClipToPadding(false);
        listView.setPadding(gutter, 0, gutter, getResources().getDimensionPixelSize(R.dimen.gzh_card_gap));
        root.addView(listView, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        setContentView(root);
        InsetUtil.applySafeInsets(root);
    }

    private void loadCatalog(boolean forceRefresh) {
        if (loading) return;
        loading = true;
        loadingBar.setVisibility(View.VISIBLE);
        retryButton.setVisibility(View.GONE);
        if (allMods.isEmpty()) {
            stateText.setText(R.string.mod_catalog_loading);
            stateText.setVisibility(View.VISIBLE);
        }
        final Context app = getApplicationContext();
        worker.execute(() -> {
            try {
                ModCatalogRepository.LoadResult result = ModCatalogRepository.load(app, forceRefresh);
                runOnUiThread(() -> {
                    if (destroyed) return;
                    loading = false;
                    loaded = true;
                    loadingBar.setVisibility(View.GONE);
                    loadError = null;
                    offlineCache = result.fromCache && (result.staleCache || result.error != null);
                    allMods.clear();
                    allMods.addAll(result.mods);
                    rebuildCategories();
                    applyFilter();
                    if (!orphanScanned) {
                        orphanScanned = true;
                        recoverOrphansAsync(new ArrayList<>(allMods));
                    }
                });
            } catch (Exception e) {
                String detail = e.getMessage() == null || e.getMessage().trim().isEmpty()
                    ? getString(R.string.mod_catalog_error_generic) : e.getMessage();
                runOnUiThread(() -> {
                    if (destroyed) return;
                    loading = false;
                    loadingBar.setVisibility(View.GONE);
                    loadError = detail;
                    if (allMods.isEmpty()) {
                        shownMods.clear();
                        adapter.setData(shownMods, installedKeys);
                        offlineCache = false;
                    } else {
                        offlineCache = true;
                    }
                    updateStateText();
                });
            }
        });
    }

    private void refreshInstalled() {
        final Context app = getApplicationContext();
        worker.execute(() -> {
            List<ModManager.Mod> local = ModManager.listMods(app);
            Set<String> keys = new HashSet<>();
            for (ModManager.Mod mod : local) {
                String nameKey = RemoteMod.normalizeInstallKey(mod.name);
                if (!nameKey.isEmpty()) keys.add(nameKey);
                if (mod.dir != null) {
                    String folderKey = RemoteMod.normalizeInstallKey(mod.dir.getName());
                    if (!folderKey.isEmpty()) keys.add(folderKey);
                }
            }
            runOnUiThread(() -> {
                if (destroyed) return;
                installedKeys.clear();
                installedKeys.addAll(keys);
                adapter.setInstalled(installedKeys);
            });
        });
    }

    private void rebuildCategories() {
        Set<String> categories = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
        for (RemoteMod mod : allMods) {
            if (!mod.category.isEmpty()) categories.add(mod.category);
        }
        if (!selectedCategory.isEmpty() && !categories.contains(selectedCategory)) {
            selectedCategory = "";
        }
        categoryRow.removeAllViews();
        addCategoryChip(getString(R.string.mod_catalog_all), "");
        for (String category : categories) addCategoryChip(category, category);
    }

    private void addCategoryChip(String label, String value) {
        boolean selected = value.equals(selectedCategory);
        TextView chip = UiKit.chip(categoryRow, 0, label,
            selected ? R.color.gzh_on_primary : R.color.gzh_on_surface_variant,
            selected ? R.color.gzh_primary : R.color.gzh_surface_container_high);
        LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams) chip.getLayoutParams();
        lp.setMarginEnd(UiKit.dp(this, 6));
        chip.setClickable(true);
        chip.setFocusable(true);
        chip.setOnClickListener(v -> {
            if (!selectedCategory.equals(value)) {
                selectedCategory = value;
                rebuildCategories();
                applyFilter();
            }
        });
    }

    private void applyFilter() {
        List<RemoteMod> next = new ArrayList<>();
        for (RemoteMod mod : allMods) {
            if (!selectedCategory.isEmpty() && !selectedCategory.equals(mod.category)) continue;
            if (!query.isEmpty() && !matches(mod, query)) continue;
            next.add(mod);
        }
        shownMods.clear();
        shownMods.addAll(next);
        adapter.setData(shownMods, installedKeys);
        updateStateText();
    }

    private static boolean matches(RemoteMod mod, String q) {
        return mod.name.toLowerCase(Locale.ROOT).contains(q)
            || mod.creator.toLowerCase(Locale.ROOT).contains(q)
            || mod.category.toLowerCase(Locale.ROOT).contains(q)
            || mod.description.toLowerCase(Locale.ROOT).contains(q);
    }

    private void updateStateText() {
        if (loading) return;
        retryButton.setVisibility(View.GONE);
        if (allMods.isEmpty()) {
            stateText.setVisibility(View.VISIBLE);
            if (loadError != null) {
                stateText.setText(getString(R.string.mod_catalog_error, loadError));
                retryButton.setVisibility(View.VISIBLE);
            } else if (loaded) {
                stateText.setText(R.string.mod_catalog_empty);
            } else {
                stateText.setText(R.string.mod_catalog_loading);
            }
            return;
        }
        stateText.setVisibility(View.VISIBLE);
        if (shownMods.isEmpty()) {
            stateText.setText(R.string.mod_catalog_no_matches);
        } else if (offlineCache) {
            stateText.setText(getString(R.string.mod_catalog_offline_cache, shownMods.size()));
            retryButton.setVisibility(View.VISIBLE);
        } else {
            stateText.setText(getString(R.string.mod_catalog_count, shownMods.size()));
        }
    }

    @Override
    public void onDownload(RemoteMod mod) {
        startDownload(mod);
    }

    @Override
    public void onRetry(RemoteMod mod) {
        startDownload(mod);
    }

    private void startDownload(RemoteMod mod) {
        if (mod == null || !mod.supportedFormat) {
            Toast.makeText(this, R.string.mod_catalog_unsupported, Toast.LENGTH_LONG).show();
            return;
        }
        if (!mod.downloadable) {
            Toast.makeText(this, R.string.mod_catalog_unavailable, Toast.LENGTH_LONG).show();
            return;
        }
        if (ModManager.gameRoot(this) == null) {
            Toast.makeText(this, R.string.mods_no_game_message, Toast.LENGTH_LONG).show();
            return;
        }
        DownloadManager dm = (DownloadManager) getSystemService(DOWNLOAD_SERVICE);
        if (dm == null) {
            Toast.makeText(this, R.string.mod_catalog_download_error, Toast.LENGTH_LONG).show();
            return;
        }
        long oldId = ModDownloadReceiver.forget(this, mod.displayFileName);
        installingIds.remove(oldId);
        if (oldId > 0) {
            try {
                dm.remove(oldId);
            } catch (RuntimeException ignored) {
            }
        }
        try {
            DownloadManager.Request request = new DownloadManager.Request(Uri.parse(mod.downloadUrl));
            request.setTitle(mod.name);
            if (!mod.creator.isEmpty()) request.setDescription(mod.creator);
            request.setMimeType("application/zip");
            request.setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS,
                mod.displayFileName);
            request.setNotificationVisibility(
                DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED);
            request.setAllowedOverMetered(true);
            request.setAllowedOverRoaming(true);
            long id = dm.enqueue(request);
            ModDownloadReceiver.track(this, id, mod);
            Toast.makeText(this, getString(R.string.mod_catalog_download_started, mod.name),
                Toast.LENGTH_SHORT).show();
            pollDownloads();
        } catch (Exception e) {
            Toast.makeText(this, R.string.mod_catalog_download_error, Toast.LENGTH_LONG).show();
        }
    }

    private void pollDownloads() {
        if (destroyed) return;
        List<ModDownloadReceiver.ActiveDownload> active =
            ModDownloadReceiver.activeDownloads(this);
        Set<Long> activeIds = new HashSet<>();
        Map<String, ModCatalogAdapter.DownloadState> states = new HashMap<>();
        for (ModDownloadReceiver.ActiveDownload item : active) {
            activeIds.add(item.downloadId);
            ModDownloadReceiver.Status status =
                ModDownloadReceiver.query(this, item.downloadId);
            if (status.status == DownloadManager.STATUS_SUCCESSFUL) {
                if (installingIds.add(item.downloadId)) {
                    ModDownloadReceiver.importCompletedAsync(this, item);
                }
                states.put(item.fileName,
                    new ModCatalogAdapter.DownloadState(ModCatalogAdapter.DownloadState.INSTALLING, -1));
            } else if (status.status == DownloadManager.STATUS_RUNNING
                    || status.status == DownloadManager.STATUS_PENDING) {
                int progress = -1;
                if (status.total > 0) {
                    long pct = status.bytes * 100L / status.total;
                    progress = (int) Math.max(0L, Math.min(100L, pct));
                }
                states.put(item.fileName, new ModCatalogAdapter.DownloadState(
                    ModCatalogAdapter.DownloadState.ACTIVE, progress));
            } else {
                states.put(item.fileName, new ModCatalogAdapter.DownloadState(
                    ModCatalogAdapter.DownloadState.FAILED, 0));
            }
        }
        installingIds.retainAll(activeIds);
        if (lastActiveCount >= 0 && active.size() < lastActiveCount) {
            refreshInstalled();
        }
        lastActiveCount = active.size();
        adapter.setDownloadStates(states);
    }

    /**
     * GeneralsX @feature Flux Build 27/12/2026 Recover downloads that finished while the app was
     * uninstalled: a matching ZIP in Downloads is imported once so it becomes Installed.
     */
    private void recoverOrphansAsync(List<RemoteMod> mods) {
        if (mods == null || mods.isEmpty()) return;
        final Context app = getApplicationContext();
        worker.execute(() -> {
            if (destroyed || Thread.currentThread().isInterrupted()) return;
            Set<String> activeFiles = new HashSet<>();
            for (ModDownloadReceiver.ActiveDownload active : ModDownloadReceiver.activeDownloads(app)) {
                activeFiles.add(active.fileName);
            }
            List<ModManager.Mod> local = ModManager.listMods(app);
            File downloads = Environment.getExternalStoragePublicDirectory(
                Environment.DIRECTORY_DOWNLOADS);
            File[] files;
            try {
                files = downloads.isDirectory() ? downloads.listFiles() : null;
            } catch (RuntimeException e) {
                files = null;
            }
            if (files == null) return;
            for (RemoteMod mod : mods) {
                if (destroyed || Thread.currentThread().isInterrupted()) return;
                if (!mod.supportedFormat || !mod.downloadable) continue;
                if (RemoteMod.isInstalled(mod, local)) continue;
                if (activeFiles.contains(mod.displayFileName)) continue;
                if (!orphanAttempted.add(mod.installKey())) continue;
                File match = null;
                for (File file : files) {
                    if (file != null && file.isFile()
                            && file.getName().equalsIgnoreCase(mod.displayFileName)) {
                        match = file;
                        break;
                    }
                }
                if (match == null) continue;
                try {
                    ModImportService.importDownloadedFile(app, match);
                    runOnUiThread(() -> {
                        if (destroyed) return;
                        Toast.makeText(this, getString(R.string.mod_catalog_installed_toast, mod.name),
                            Toast.LENGTH_LONG).show();
                        refreshInstalled();
                    });
                } catch (ModImportService.ImportProblem e) {
                    runOnUiThread(() -> {
                        if (!destroyed) Toast.makeText(this, getString(e.messageRes),
                            Toast.LENGTH_LONG).show();
                    });
                } catch (Exception e) {
                    String detail = e.getMessage() == null || e.getMessage().trim().isEmpty()
                        ? e.getClass().getSimpleName() : e.getMessage();
                    runOnUiThread(() -> {
                        if (!destroyed) Toast.makeText(this,
                            getString(R.string.mod_catalog_import_failed, detail),
                            Toast.LENGTH_LONG).show();
                    });
                }
            }
        });
    }
}
