/*
**  Command & Conquer Generals Zero Hour(tm)
**  Copyright 2025 Electronic Arts Inc.
**
**  This program is free software: you can redistribute it and/or modify
**  it under the terms of the GNU General Public License as published by
**  the Free Software Foundation, either version 3 of the License, or
**  (at your option) any later version.
*/

package com.generalsx.zerohour;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextUtils;
import android.text.TextWatcher;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import androidx.appcompat.widget.SwitchCompat;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;
import com.google.android.material.button.MaterialButton;
import com.google.android.material.card.MaterialCardView;

import java.io.File;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * GeneralsX @feature Android port 18/10/2026 The Mods screen (PLAN-027): the mods of the game
 * picked on Home, each a folder under mods/, with an on/off switch, an order (top wins), the
 * mod's picture, kind and game, and what it does with the other mods switched on -- red (will not
 * start together), amber (changes the same game rules), grey (replaces the same art). A page per
 * mod (screenshots, readme, file groups, file check, share, delete), filters, a search, the old
 * '!' archives with a button to move one into mods/, and import of a folder, a .big, a .zip or a
 * shared mod set. The game is started from Home as always; the engine gets the list at launch
 * (ModManager.writeActiveList). The importer and the file check come from the GeneralsX fork by
 * realkot, used with permission.
 */
public class ModManagerActivity extends Activity {
    private static final int REQUEST_IMPORT_FOLDER = 2101;
    private static final int REQUEST_IMPORT_FILE = 2102;

    private final ExecutorService worker = Executors.newSingleThreadExecutor(
        task -> new Thread(task, "GeneralsX-Mods"));
    private final Map<String, Long> sizes = new HashMap<>();
    private final Map<String, ModAnalysis.Info> infos = new HashMap<>();
    private List<ModAnalysis.Problem> problems = new ArrayList<>();
    private boolean analyzed;
    private int analysisGeneration;
    private RecyclerView recyclerView;
    private ModAdapter modAdapter;
    private List<ModManager.Mod> mods = new ArrayList<>();
    private boolean busy;
    private boolean onlyEnabled;
    private String query = "";
    private AlertDialog importProgress;
    private ModImportService.CancellationSignal importCancellation;
    private Thread importThread;

    @Override
    protected void attachBaseContext(Context newBase) {
        super.attachBaseContext(LocaleHelper.wrap(newBase));
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        ThemeHelper.apply(this);
        super.onCreate(savedInstanceState);
        ThemeHelper.applyBars(this);
        setTitle(R.string.mods_title);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(UiKit.color(this, R.color.gzh_background));
        UiKit.appBar(root, getString(SetupActivity.isGeneralsSelected(this)
                ? R.string.mods_overline_generals : R.string.mods_overline_zh),
            getString(R.string.mods_title), R.drawable.ic_gzh_download,
            getString(R.string.mods_import_title), this::showImportChoices);

        android.widget.FrameLayout contentWrapper = new android.widget.FrameLayout(this);
        root.addView(contentWrapper, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        recyclerView = new RecyclerView(this);
        recyclerView.setLayoutManager(new LinearLayoutManager(this));
        recyclerView.setClipToPadding(false);
        int gutter = UiKit.dim(this, R.dimen.gzh_gutter);
        recyclerView.setPadding(gutter, UiKit.dp(this, 4), gutter, UiKit.dp(this, 16));

        int screenWidth = getResources().getDisplayMetrics().widthPixels;
        int maxWidth = UiKit.dp(this, 760);
        boolean isLandscape = getResources().getConfiguration().orientation == android.content.res.Configuration.ORIENTATION_LANDSCAPE;
        int targetWidth = (screenWidth > maxWidth && isLandscape) ? maxWidth : ViewGroup.LayoutParams.MATCH_PARENT;

        android.widget.FrameLayout.LayoutParams rlp = new android.widget.FrameLayout.LayoutParams(
            targetWidth, ViewGroup.LayoutParams.MATCH_PARENT);
        rlp.gravity = Gravity.CENTER_HORIZONTAL;
        contentWrapper.addView(recyclerView, rlp);

        modAdapter = new ModAdapter();
        recyclerView.setAdapter(modAdapter);

        setContentView(root);
        InsetUtil.applySafeInsets(root);

        // a28 zipped mods into the cache to share them; such a zip can be hundreds of MB.
        File[] stale = getCacheDir().listFiles((d, name) -> name.endsWith(".zip"));
        if (stale != null) {
            for (File f : stale) {
                f.delete();
            }
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (importThread == null) {
            refresh();
        }
    }

    @Override
    protected void onDestroy() {
        if (importCancellation != null) {
            importCancellation.cancel();
        }
        if (importThread != null) {
            importThread.interrupt();
        }
        if (importProgress != null) {
            importProgress.dismiss();
        }
        worker.shutdownNow();
        super.onDestroy();
    }

    // -------------------------------------------------------------- analysis

    private void refresh() {
        mods = ModManager.listMods(this);
        if (modAdapter != null) {
            modAdapter.notifyDataSetChanged();
        }
        analyze(true);
    }

    /** Sizes, kinds, games and problems, off the UI thread; the file tables are cached. */
    private void analyze(boolean measure) {
        final int generation = ++analysisGeneration;
        final List<ModManager.Mod> snapshot = new ArrayList<>(mods);
        worker.execute(() -> {
            Map<String, Long> measured = new HashMap<>();
            Map<String, ModAnalysis.Info> found = new HashMap<>();
            Map<String, Map<String, String>> inis = new HashMap<>();
            for (ModManager.Mod mod : snapshot) {
                if (Thread.currentThread().isInterrupted()) {
                    return;
                }
                String key = mod.dir.getAbsolutePath();
                try {
                    // A mod laid out as loose files gets them packed for the engine (ModPacker).
                    ModPacker.ensurePacked(mod.dir);
                } catch (java.io.IOException e) {
                    android.util.Log.w("ModManager", "could not pack the loose files of " + mod.dir, e);
                }
                if (measure) {
                    measured.put(key, ModLibraryInfo.measure(mod.dir));
                }
                found.put(key, ModAnalysis.analyze(this, mod, mod.ini));
                inis.put(key, mod.ini);
            }
            List<ModAnalysis.Problem> next = ModAnalysis.problems(this, snapshot, found, inis);
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed() || generation != analysisGeneration) {
                    return;
                }
                sizes.putAll(measured);
                infos.clear();
                infos.putAll(found);
                problems = next;
                analyzed = true;
                if (modAdapter != null) {
                    modAdapter.notifyDataSetChanged();
                }
            });
        });
    }

    private void changed() {
        ModManager.saveOrder(this, mods);
        if (modAdapter != null) {
            modAdapter.notifyDataSetChanged();
        }
        analyze(false);
    }

    private void render() {
        if (modAdapter != null) {
            modAdapter.notifyDataSetChanged();
        }
    }

    // ------------------------------------------------------------------ Adapter

    private class ModAdapter extends RecyclerView.Adapter<RecyclerView.ViewHolder> {
        static final int TYPE_HEADER = 0;
        static final int TYPE_ITEM = 1;

        @Override
        public int getItemViewType(int position) {
            return position == 0 ? TYPE_HEADER : TYPE_ITEM;
        }

        @Override
        public int getItemCount() {
            return 1 + mods.size();
        }

        @Override
        public RecyclerView.ViewHolder onCreateViewHolder(ViewGroup parent, int viewType) {
            android.widget.FrameLayout frame = new android.widget.FrameLayout(parent.getContext());
            frame.setLayoutParams(new RecyclerView.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
            if (viewType == TYPE_HEADER) {
                return new HeaderViewHolder(frame);
            } else {
                return new ModViewHolder(frame);
            }
        }

        @Override
        public void onBindViewHolder(RecyclerView.ViewHolder holder, int position) {
            if (holder instanceof HeaderViewHolder) {
                ((HeaderViewHolder) holder).bind();
            } else if (holder instanceof ModViewHolder) {
                ((ModViewHolder) holder).bind(mods.get(position - 1), position - 1);
            }
        }
    }

    private class HeaderViewHolder extends RecyclerView.ViewHolder {
        private final android.widget.FrameLayout container;

        HeaderViewHolder(android.widget.FrameLayout v) {
            super(v);
            this.container = v;
        }

        void bind() {
            container.removeAllViews();
            Context ctx = container.getContext();
            LinearLayout outer = new LinearLayout(ctx);
            outer.setOrientation(LinearLayout.VERTICAL);

            if (ModManager.gameRoot(ctx) == null) {
                LinearLayout card = UiKit.card(outer);
                UiKit.sectionHeader(card, R.drawable.ic_gzh_folder, getString(R.string.mods_no_game_title), false);
                UiKit.supporting(card, getString(R.string.mods_no_game_message));
                container.addView(outer);
                return;
            }

            LinearLayout card = UiKit.card(outer);
            UiKit.sectionHeader(card, R.drawable.ic_gzh_sliders, getString(R.string.mods_order_title), false);

            String activeMod = ModManager.getActiveMod(ctx);
            boolean hasActive = activeMod != null && !activeMod.trim().isEmpty();

            TextView activeStatus = new TextView(ctx);
            activeStatus.setText(hasActive ? ("ACTIVE MOD: " + activeMod) : "ACTIVE MOD: None (Retail Zero Hour)");
            activeStatus.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
            activeStatus.setTypeface(Typeface.DEFAULT_BOLD);
            activeStatus.setTextColor(UiKit.color(ctx, hasActive ? R.color.gzh_primary : R.color.gzh_on_surface_variant));
            LinearLayout.LayoutParams asLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            asLp.topMargin = UiKit.dp(ctx, 4);
            card.addView(activeStatus, asLp);

            UiKit.caption(card, "Active mod archives mount with highest priority over retail .big files and patches.");

            if (hasActive) {
                UiKit.button(card, UiKit.BTN_TONAL, R.drawable.ic_gzh_refresh,
                    getString(R.string.mods_btn_deactivate), () -> {
                        ModManager.setActiveMod(ctx, null);
                        refresh();
                        Toast.makeText(ctx, "Active mod cleared. Retail data restored.", Toast.LENGTH_SHORT).show();
                    });
            }

            UiKit.button(card, UiKit.BTN_PRIMARY, R.drawable.ic_gzh_download,
                getString(R.string.mods_import_title), ModManagerActivity.this::showImportChoices);

            if (mods.isEmpty()) {
                UiKit.divider(card);
                UiKit.supporting(card, getString(R.string.mods_library_empty));
            }

            // Legacy ! archives if any
            List<String> legacy = ModManager.legacyArchives(ctx);
            if (!legacy.isEmpty()) {
                UiKit.divider(card);
                TextView legTitle = UiKit.body(card, getString(R.string.mods_legacy_title));
                legTitle.setTypeface(Typeface.DEFAULT_BOLD);
                UiKit.caption(card, getString(R.string.mods_legacy_help));
                for (String name : legacy) {
                    UiKit.button(card, UiKit.BTN_TONAL, R.drawable.ic_gzh_folder,
                        getString(R.string.mods_legacy_move) + ": " + name, () -> moveLegacy(name));
                }
            }

            container.addView(outer);
        }
    }

    private class ModViewHolder extends RecyclerView.ViewHolder {
        private final android.widget.FrameLayout container;

        ModViewHolder(android.widget.FrameLayout v) {
            super(v);
            this.container = v;
        }

        void bind(ModManager.Mod mod, int index) {
            container.removeAllViews();
            Context ctx = container.getContext();
            final ModAnalysis.Info info = infos.get(mod.dir.getAbsolutePath());

            MaterialCardView card = new MaterialCardView(ctx);
            card.setRadius(UiKit.dp(ctx, 16));
            card.setCardElevation(UiKit.dp(ctx, 2));
            card.setCardBackgroundColor(UiKit.color(ctx, R.color.gzh_surface_container));
            card.setStrokeWidth(UiKit.dp(ctx, mod.enabled ? 2 : 1));
            card.setStrokeColor(mod.enabled
                ? UiKit.color(ctx, R.color.gzh_primary)
                : UiKit.withAlpha(UiKit.color(ctx, R.color.gzh_outline), 0x88));

            LinearLayout body = new LinearLayout(ctx);
            body.setOrientation(LinearLayout.VERTICAL);
            int pad = UiKit.dim(ctx, R.dimen.gzh_card_padding);
            body.setPadding(pad, pad, pad, pad);
            card.addView(body);

            // Header row: Picture + Title/Meta + Badge
            LinearLayout head = new LinearLayout(ctx);
            head.setOrientation(LinearLayout.HORIZONTAL);
            head.setGravity(Gravity.CENTER_VERTICAL);
            body.addView(head, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

            head.addView(picture(mod, 52));

            LinearLayout labels = new LinearLayout(ctx);
            labels.setOrientation(LinearLayout.VERTICAL);
            LinearLayout.LayoutParams labelParams = new LinearLayout.LayoutParams(0,
                LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            labelParams.setMarginStart(UiKit.dp(ctx, 12));
            labelParams.setMarginEnd(UiKit.dp(ctx, 8));
            head.addView(labels, labelParams);

            TextView name = UiKit.body(labels, mod.name);
            name.setTypeface(Typeface.DEFAULT_BOLD);
            name.setMaxLines(2);
            name.setEllipsize(TextUtils.TruncateAt.END);
            UiKit.caption(labels, meta(mod, info));

            // Status Badge
            TextView badge = new TextView(ctx);
            badge.setText(mod.enabled ? getString(R.string.mods_active_badge) : getString(R.string.mods_inactive_badge));
            badge.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
            badge.setTypeface(Typeface.DEFAULT_BOLD);
            badge.setLetterSpacing(0.08f);
            int badgeBgColor = mod.enabled ? 0xFF2E7D32 : UiKit.color(ctx, R.color.gzh_surface_container_high);
            int badgeTextColor = mod.enabled ? 0xFFFFFFFF : UiKit.color(ctx, R.color.gzh_on_surface_faint);
            badge.setTextColor(badgeTextColor);
            GradientDrawable badgeBg = new GradientDrawable();
            badgeBg.setColor(badgeBgColor);
            badgeBg.setCornerRadius(UiKit.dp(ctx, 12));
            badge.setBackground(badgeBg);
            badge.setPadding(UiKit.dp(ctx, 10), UiKit.dp(ctx, 4), UiKit.dp(ctx, 10), UiKit.dp(ctx, 4));
            head.addView(badge);

            addProblemChips(body, mod, 4);

            if (forOtherGame(info)) {
                UiKit.button(body, UiKit.BTN_TONAL, R.drawable.ic_gzh_folder, moveLabel(),
                    () -> moveToOtherGame(mod)).setEnabled(!busy);
            }

            if (!mod.description.isEmpty()) {
                TextView desc = UiKit.supporting(body, mod.description);
                desc.setMaxLines(3);
                desc.setEllipsize(TextUtils.TruncateAt.END);
            }

            // Action Buttons Row: [ACTIVATE/DEACTIVATE] and [DELETE] and [INFO]
            LinearLayout btnRow = new LinearLayout(ctx);
            btnRow.setOrientation(LinearLayout.HORIZONTAL);
            btnRow.setGravity(Gravity.CENTER_VERTICAL);
            LinearLayout.LayoutParams btnRowLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            btnRowLp.topMargin = UiKit.dp(ctx, 10);
            body.addView(btnRow, btnRowLp);

            // Primary Activate/Deactivate Button
            MaterialButton actionBtn = new MaterialButton(ctx);
            actionBtn.setText(mod.enabled ? getString(R.string.mods_btn_deactivate) : getString(R.string.mods_btn_activate));
            actionBtn.setAllCaps(false);
            actionBtn.setTypeface(Typeface.DEFAULT_BOLD);
            actionBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
            actionBtn.setCornerRadius(UiKit.dp(ctx, 20));
            if (mod.enabled) {
                actionBtn.setBackgroundTintList(UiKit.tint(ctx, R.color.gzh_surface_container_highest));
                actionBtn.setTextColor(UiKit.color(ctx, R.color.gzh_on_surface));
            } else {
                actionBtn.setBackgroundTintList(android.content.res.ColorStateList.valueOf(UiKit.color(ctx, R.color.gzh_gold)));
                actionBtn.setTextColor(android.content.res.ColorStateList.valueOf(UiKit.color(ctx, R.color.gzh_primary_dark)));
            }
            actionBtn.setOnClickListener(v -> {
                if (mod.enabled) {
                    ModManager.setActiveMod(ctx, null);
                    refresh();
                    Toast.makeText(ctx, "Mod deactivated", Toast.LENGTH_SHORT).show();
                } else {
                    ModManager.setActiveMod(ctx, mod.dir.getName());
                    refresh();
                    Toast.makeText(ctx, "Activated: " + mod.name, Toast.LENGTH_SHORT).show();
                }
            });
            LinearLayout.LayoutParams aLp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.2f);
            aLp.setMarginEnd(UiKit.dp(ctx, 8));
            btnRow.addView(actionBtn, aLp);

            // Delete Button
            MaterialButton delBtn = new MaterialButton(ctx);
            delBtn.setText(getString(R.string.mods_btn_delete));
            delBtn.setAllCaps(false);
            delBtn.setTypeface(Typeface.DEFAULT_BOLD);
            delBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
            delBtn.setCornerRadius(UiKit.dp(ctx, 20));
            delBtn.setBackgroundTintList(UiKit.tint(ctx, R.color.gzh_tertiary_container));
            delBtn.setTextColor(UiKit.color(ctx, R.color.gzh_on_tertiary_container));
            delBtn.setOnClickListener(v -> confirmDelete(mod));
            LinearLayout.LayoutParams dLp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
            dLp.setMarginEnd(UiKit.dp(ctx, 8));
            btnRow.addView(delBtn, dLp);

            // Info Button
            MaterialButton infoBtn = new MaterialButton(ctx, null, com.google.android.material.R.attr.materialButtonOutlinedStyle);
            infoBtn.setText("Info");
            infoBtn.setAllCaps(false);
            infoBtn.setTypeface(Typeface.DEFAULT_BOLD);
            infoBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f);
            infoBtn.setCornerRadius(UiKit.dp(ctx, 20));
            infoBtn.setTextColor(UiKit.color(ctx, R.color.gzh_primary));
            infoBtn.setStrokeColor(android.content.res.ColorStateList.valueOf(UiKit.color(ctx, R.color.gzh_primary)));
            infoBtn.setOnClickListener(v -> showPage(mod));
            LinearLayout.LayoutParams iLp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 0.8f);
            btnRow.addView(infoBtn, iLp);

            android.widget.FrameLayout.LayoutParams cardLp = new android.widget.FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            cardLp.topMargin = UiKit.dp(ctx, 4);
            cardLp.bottomMargin = UiKit.dp(ctx, 4);
            container.addView(card, cardLp);
        }
    }

    private void addProblemChips(LinearLayout parent, ModManager.Mod mod, int maxLines) {
        for (ModAnalysis.Problem p : problems) {
            if (p.mod == mod) {
                int color = p.level == ModAnalysis.LEVEL_RED ? R.color.gzh_status_error
                    : p.level == ModAnalysis.LEVEL_AMBER ? R.color.gzh_status_warn : R.color.gzh_on_surface_variant;
                UiKit.chip(parent, R.drawable.ic_gzh_info, p.text, color, R.color.gzh_surface_container_high)
                    .setMaxLines(maxLines);
            }
        }
    }

    private boolean hasProblem(ModManager.Mod mod) {
        for (ModAnalysis.Problem p : problems) {
            if (p.mod == mod && p.level > ModAnalysis.LEVEL_GREY) {
                return true;
            }
        }
        return false;
    }

    private String meta(ModManager.Mod mod, ModAnalysis.Info info) {
        List<String> parts = new ArrayList<>();
        if (info != null) {
            parts.add(getString(kindLabel(info.kind)));
            if (info.game != ModAnalysis.GAME_UNKNOWN) {
                parts.add(getString(info.game == ModAnalysis.GAME_ZH ? R.string.mods_game_zh
                    : info.game == ModAnalysis.GAME_GENERALS ? R.string.mods_game_generals : R.string.mods_game_both));
            }
        }
        if (!mod.version.isEmpty()) {
            parts.add(mod.version);
        }
        if (!mod.author.isEmpty()) {
            parts.add(mod.author);
        }
        Long bytes = sizes.get(mod.dir.getAbsolutePath());
        if (bytes != null && bytes >= 0) {
            parts.add(humanBytes(bytes));
        }
        parts.add(getString(mod.enabled ? R.string.mods_state_on : R.string.mods_state_off));
        return TextUtils.join("  ·  ", parts);
    }

    private static int kindLabel(int kind) {
        switch (kind) {
            case ModAnalysis.KIND_TOTAL: return R.string.mods_kind_total;
            case ModAnalysis.KIND_GAMEPLAY: return R.string.mods_kind_gameplay;
            case ModAnalysis.KIND_MAPS: return R.string.mods_kind_maps;
            case ModAnalysis.KIND_LANGUAGE: return R.string.mods_kind_language;
            default: return R.string.mods_kind_cosmetic;
        }
    }

    /** The mod's own picture (mod.ini Image=, cover/preview/logo/icon), else its initials. */
    private View picture(ModManager.Mod mod, int sizeDp) {
        int size = UiKit.dp(this, sizeDp);
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(UiKit.dp(this, 12));
        bg.setColor(UiKit.color(this, R.color.gzh_surface_container_high));
        Bitmap bitmap = mod.picture == null ? null : decode(mod.picture, size);
        if (bitmap != null) {
            ImageView image = new ImageView(this);
            image.setImageBitmap(bitmap);
            image.setScaleType(ImageView.ScaleType.CENTER_CROP);
            image.setBackground(bg);
            image.setClipToOutline(true);
            image.setLayoutParams(new LinearLayout.LayoutParams(size, size));
            return image;
        }
        TextView initials = new TextView(this);
        initials.setText(initials(mod.name));
        initials.setGravity(Gravity.CENTER);
        initials.setTypeface(Typeface.DEFAULT_BOLD);
        initials.setTextSize(sizeDp / 3f);
        initials.setTextColor(UiKit.color(this, R.color.gzh_primary));
        initials.setBackground(bg);
        initials.setLayoutParams(new LinearLayout.LayoutParams(size, size));
        return initials;
    }

    private static Bitmap decode(File file, int size) {
        BitmapFactory.Options bounds = new BitmapFactory.Options();
        bounds.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(file.getAbsolutePath(), bounds);
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) {
            return null;
        }
        BitmapFactory.Options options = new BitmapFactory.Options();
        options.inSampleSize = 1;
        while (Math.min(bounds.outWidth, bounds.outHeight) / (options.inSampleSize * 2) >= size) {
            options.inSampleSize *= 2;
        }
        return BitmapFactory.decodeFile(file.getAbsolutePath(), options);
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

    private void move(int index, int delta) {
        int target = index + delta;
        if (busy || target < 0 || target >= mods.size()) {
            return;
        }
        ModManager.Mod mod = mods.remove(index);
        mods.add(target, mod);
        changed();
    }

    // ------------------------------------------------------------- old way

    private void moveLegacy(String archive) {
        File moved = ModManager.moveLegacyArchive(this, archive);
        if (moved == null) {
            Toast.makeText(this, getString(R.string.mods_legacy_move_failed, archive), Toast.LENGTH_LONG).show();
            return;
        }
        // It loaded every time before: keep it switched on, below the mods already chosen.
        mods = ModManager.listMods(this);
        for (ModManager.Mod mod : mods) {
            if (mod.dir.getAbsolutePath().equals(moved.getAbsolutePath())) {
                mod.enabled = true;
            }
        }
        Toast.makeText(this, getString(R.string.mods_legacy_moved, archive), Toast.LENGTH_LONG).show();
        changed();
    }

    // --------------------------------------------------------------- page

    private void showPage(ModManager.Mod mod) {
        ModAnalysis.Info info = infos.get(mod.dir.getAbsolutePath());
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(this, 20);
        body.setPadding(pad, UiKit.dp(this, 8), pad, 0);

        body.addView(picture(mod, 120));
        List<File> shots = ModManager.screenshots(mod.dir);
        if (!shots.isEmpty()) {
            HorizontalScrollView scroller = new HorizontalScrollView(this);
            LinearLayout strip = new LinearLayout(this);
            strip.setOrientation(LinearLayout.HORIZONTAL);
            scroller.addView(strip);
            int h = UiKit.dp(this, 120);
            for (File shot : shots) {
                Bitmap bitmap = decode(shot, h);
                if (bitmap == null) {
                    continue;
                }
                ImageView image = new ImageView(this);
                image.setImageBitmap(bitmap);
                image.setAdjustViewBounds(true);
                LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, h);
                lp.setMarginEnd(UiKit.dp(this, 8));
                strip.addView(image, lp);
            }
            LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            sp.topMargin = UiKit.dp(this, 12);
            body.addView(scroller, sp);
        }
        UiKit.caption(body, meta(mod, info));
        if (!mod.description.isEmpty()) {
            TextView description = UiKit.supporting(body, mod.description);
            description.setTextIsSelectable(true);
        }
        if (info != null) {
            UiKit.supporting(body, getString(R.string.mods_page_files, info.iniFiles, info.mapFiles,
                info.artFiles, info.windowFiles, info.textFiles));
        }
        addProblemChips(body, mod, 6);
        TextView report = UiKit.supporting(body, "");
        UiKit.button(body, UiKit.BTN_TONAL, R.drawable.ic_gzh_check, getString(R.string.mods_page_check),
            () -> {
                report.setText(R.string.mods_health_scanning);
                worker.execute(() -> {
                    ModHealthCheck.Result r = ModHealthCheck.scan(mod.dir);
                    runOnUiThread(() -> report.setText(healthText(r)));
                });
            });
        UiKit.button(body, UiKit.BTN_TONAL, R.drawable.ic_gzh_folder, moveLabel(),
            () -> moveToOtherGame(mod));
        UiKit.button(body, UiKit.BTN_TONAL, R.drawable.ic_gzh_share, getString(R.string.mods_export),
            () -> shareText(modLine(1, mod)));

        android.widget.ScrollView scroll = new android.widget.ScrollView(this);
        scroll.addView(body);
        new AlertDialog.Builder(this)
            .setTitle(mod.name)
            .setView(scroll)
            .setPositiveButton(android.R.string.ok, null)
            .setNeutralButton(R.string.mods_delete_button, (d, w) -> confirmDelete(mod))
            .show();
    }

    private String healthText(ModHealthCheck.Result report) {
        StringBuilder summary = new StringBuilder();
        if (report.invalidArchives > 0 || report.unreadable > 0 || report.symlinks > 0) {
            summary.append(getString(R.string.mods_health_warning));
        } else if (report.truncated || report.cancelled) {
            summary.append(getString(R.string.mods_health_incomplete));
        } else if (report.archives == 0) {
            summary.append(getString(R.string.mods_health_no_big));
        } else {
            summary.append(getString(R.string.mods_health_structural_ok));
        }
        summary.append("\n\n").append(getString(R.string.mods_health_big_count, report.archives));
        summary.append("\n").append(getString(R.string.mods_health_valid_count, report.validArchives));
        summary.append("\n").append(getString(R.string.mods_health_invalid_count, report.invalidArchives));
        summary.append("\n").append(getString(R.string.mods_health_entry_count, report.archivedEntries));
        summary.append("\n").append(getString(R.string.mods_health_loose_count, report.looseFiles));
        summary.append("\n").append(getString(R.string.mods_health_nested_count, report.nestedArchives));
        summary.append("\n").append(getString(R.string.mods_health_data_folder,
            getString(report.dataFolder ? R.string.mods_health_present : R.string.mods_health_absent)));
        summary.append("\n").append(getString(R.string.mods_health_window_folder,
            getString(report.windowFolder ? R.string.mods_health_present : R.string.mods_health_absent)));
        if (report.symlinks > 0 || report.unreadable > 0) {
            summary.append("\n").append(getString(R.string.mods_health_fs_issues, report.symlinks, report.unreadable));
        }
        if (report.nestedArchives > 0) {
            summary.append("\n\n").append(getString(R.string.mods_health_nested_warning));
        }
        if (!report.issues().isEmpty()) {
            summary.append("\n\n").append(getString(R.string.mods_health_invalid_files));
            for (String path : report.issues()) {
                summary.append("\n• ").append(path);
            }
        }
        summary.append("\n\n").append(getString(R.string.mods_health_disclaimer));
        return summary.toString();
    }

    private void confirmDelete(ModManager.Mod mod) {
        if (busy) {
            return;
        }
        new AlertDialog.Builder(this)
            .setTitle(R.string.mods_delete_confirm_title)
            .setMessage(getString(R.string.mods_delete_confirm, mod.name))
            .setPositiveButton(R.string.mods_delete_button, (d, w) -> {
                busy = true;
                render();
                worker.execute(() -> {
                    boolean deleted = ModManager.deleteMod(this, mod.dir);
                    runOnUiThread(() -> {
                        if (isFinishing() || isDestroyed()) {
                            return;
                        }
                        busy = false;
                        Toast.makeText(this, getString(deleted ? R.string.mods_delete_success
                            : R.string.mods_delete_failed, mod.name), Toast.LENGTH_LONG).show();
                        refresh();
                    });
                });
            })
            .setNegativeButton(android.R.string.cancel, null)
            .show();
    }

    // ------------------------------------------------------------- sharing

    // GeneralsX @feature Android port 18/10/2026 What to share is the list, not the files (owner: zip
    // copies of 500 MB mods took ages with no progress, and mods are their authors' to hand out).
    // Players in a LAN game need the same mods in the same order: the list says which, in which
    // version, with a fingerprint of each mod's archives (paths and sizes) to compare, and the
    // download link from mod.ini (Url = ...) when the mod has one.
    private void shareList() {
        StringBuilder text = new StringBuilder(getString(R.string.mods_share_header,
            SetupActivity.isGeneralsSelected(this) ? "Generals" : "Zero Hour"));
        int n = 0;
        for (ModManager.Mod mod : mods) {
            if (mod.enabled) {
                text.append("\n").append(modLine(++n, mod));
            }
        }
        shareText(text.toString());
    }

    private String modLine(int number, ModManager.Mod mod) {
        StringBuilder line = new StringBuilder();
        line.append(number).append(". ").append(mod.name);
        if (!mod.version.isEmpty()) {
            line.append(" ").append(mod.version);
        }
        Long bytes = sizes.get(mod.dir.getAbsolutePath());
        if (bytes != null && bytes >= 0) {
            line.append(" — ").append(humanBytes(bytes));
        }
        line.append(" — ").append(ModAnalysis.fingerprint(mod.dir));
        String url = mod.ini.get("url");
        if (url != null && (url.startsWith("https://") || url.startsWith("http://"))) {
            line.append("\n   ").append(getString(R.string.mods_share_link, url));
        }
        return line.toString();
    }

    private void shareText(String text) {
        Intent share = new Intent(Intent.ACTION_SEND);
        share.setType("text/plain");
        share.putExtra(Intent.EXTRA_TEXT, text);
        startActivity(Intent.createChooser(share, getString(R.string.mods_export)));
    }

    // ------------------------------------------------------------------ import

    private void showImportChoices() {
        if (busy) {
            return;
        }
        if (ModManager.gameRoot(this) == null) {
            Toast.makeText(this, R.string.mods_no_game_message, Toast.LENGTH_LONG).show();
            return;
        }
        new AlertDialog.Builder(this).setTitle(R.string.mods_import_title)
            .setItems(new CharSequence[] { getString(R.string.mods_import_folder),
                getString(R.string.mods_import_file) }, (dialog, which) -> {
                    if (which == 0) {
                        pick(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), REQUEST_IMPORT_FOLDER);
                    } else {
                        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                        intent.addCategory(Intent.CATEGORY_OPENABLE);
                        intent.setType("*/*");
                        pick(intent, REQUEST_IMPORT_FILE);
                    }
                })
            .setNegativeButton(android.R.string.cancel, null)
            .show();
    }

    private void pick(Intent intent, int request) {
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        try {
            startActivityForResult(intent, request);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, R.string.mods_import_picker_missing, Toast.LENGTH_LONG).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if ((requestCode != REQUEST_IMPORT_FOLDER && requestCode != REQUEST_IMPORT_FILE)
                || resultCode != RESULT_OK || data == null || data.getData() == null) {
            return;
        }
        beginImport(data.getData(), requestCode == REQUEST_IMPORT_FOLDER);
    }

    private void beginImport(Uri uri, boolean folder) {
        busy = true;
        render();
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        int pad = UiKit.dp(this, 20);
        body.setPadding(pad, UiKit.dp(this, 8), pad, 0);
        ProgressBar spinner = new ProgressBar(this);
        spinner.setIndeterminate(true);
        body.addView(spinner);
        TextView message = UiKit.supporting(body, getString(R.string.mods_import_working_message));
        importProgress = new AlertDialog.Builder(this)
            .setTitle(R.string.mods_import_working_title)
            .setView(body)
            .setNegativeButton(R.string.mods_import_cancel_action, null)
            .setCancelable(false)
            .show();
        importCancellation = new ModImportService.CancellationSignal();
        importProgress.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(v -> {
            importCancellation.cancel();
            if (importThread != null) {
                importThread.interrupt();
            }
            message.setText(R.string.mods_import_cancelling);
            v.setEnabled(false);
        });
        final ModImportService.CancellationSignal cancellation = importCancellation;
        importThread = new Thread(() -> {
            try {
                ModImportService.Result result = folder
                    ? ModImportService.importTree(this, uri, cancellation)
                    : ModImportService.importDocument(this, uri, cancellation);
                runOnUiThread(() -> finishImport(result, null));
            } catch (ModImportService.ImportCancelledException e) {
                runOnUiThread(() -> finishImport(null, getString(R.string.mods_import_cancelled)));
            } catch (ModImportService.ImportProblem e) {
                runOnUiThread(() -> finishImport(null, getString(e.messageRes)));
            } catch (Exception e) {
                String detail = e.getMessage() == null || e.getMessage().trim().isEmpty()
                    ? e.getClass().getSimpleName() : e.getMessage();
                runOnUiThread(() -> finishImport(null, getString(R.string.mods_import_failed_message, detail)));
            }
        }, "GeneralsX-ModImport");
        importThread.start();
    }

    private void finishImport(ModImportService.Result result, String failure) {
        if (isFinishing() || isDestroyed()) {
            return;
        }
        busy = false;
        importThread = null;
        importCancellation = null;
        if (importProgress != null) {
            importProgress.dismiss();
            importProgress = null;
        }
        refresh();
        if (result == null) {
            new AlertDialog.Builder(this)
                .setTitle(R.string.mods_import_failed_title)
                .setMessage(failure)
                .setPositiveButton(android.R.string.ok, null)
                .show();
            return;
        }
        checkImportedGame(result.installed);
        new AlertDialog.Builder(this)
            .setTitle(R.string.mods_import_done_title)
            .setMessage(getString(R.string.mods_import_done_message, result.installed.getName(),
                result.bigCount, result.fileCount, humanBytes(result.bytes)))
            .setPositiveButton(R.string.mods_import_activate, (d, w) -> enableOnTop(result.installed))
            .setNegativeButton(R.string.mods_import_later, null)
            .show();
    }

    // GeneralsX @feature Android port 18/10/2026 A mod in the wrong game (imported while the other one
    // was picked on Home) moves to the other game's mods folder from its card or its page; right after
    // an import, a mod whose files say it is for the other game offers that move straight away.
    private boolean forOtherGame(ModAnalysis.Info info) {
        if (info == null) {
            return false;
        }
        boolean generals = SetupActivity.isGeneralsSelected(this);
        return (generals && info.game == ModAnalysis.GAME_ZH) || (!generals && info.game == ModAnalysis.GAME_GENERALS);
    }

    private String moveLabel() {
        return getString(SetupActivity.GAME_GENERALS.equals(ModManager.otherGame(this))
            ? R.string.mods_move_to_generals : R.string.mods_move_to_zh);
    }

    private String otherGameName() {
        return SetupActivity.GAME_GENERALS.equals(ModManager.otherGame(this)) ? "Generals" : "Zero Hour";
    }

    private void moveToOtherGame(ModManager.Mod mod) {
        if (busy) {
            return;
        }
        if (ModManager.modsRootFor(this, ModManager.otherGame(this)) == null) {
            Toast.makeText(this, getString(R.string.mods_move_no_folder, otherGameName()), Toast.LENGTH_LONG).show();
            return;
        }
        busy = true;
        render();
        final String game = ModManager.otherGame(this);
        worker.execute(() -> {
            File moved = ModManager.moveToGame(this, mod, game);
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed()) {
                    return;
                }
                busy = false;
                Toast.makeText(this, moved != null
                    ? getString(R.string.mods_moved_to, mod.name, otherGameName())
                    : getString(R.string.mods_move_failed, mod.name), Toast.LENGTH_LONG).show();
                refresh();
            });
        });
    }

    private void checkImportedGame(File installed) {
        worker.execute(() -> {
            ModManager.Mod found = null;
            for (ModManager.Mod mod : ModManager.listMods(this)) {
                if (mod.dir.getAbsolutePath().equals(installed.getAbsolutePath())) {
                    found = mod;
                }
            }
            if (found == null) {
                return;
            }
            final ModManager.Mod mod = found;
            final ModAnalysis.Info info = ModAnalysis.analyze(this, mod, mod.ini);
            runOnUiThread(() -> {
                if (isFinishing() || isDestroyed() || !forOtherGame(info)
                        || ModManager.modsRootFor(this, ModManager.otherGame(this)) == null) {
                    return;
                }
                new AlertDialog.Builder(this)
                    .setTitle(moveLabel())
                    .setMessage(getString(R.string.mods_import_other_game, mod.name, otherGameName()))
                    .setPositiveButton(moveLabel(), (d, w) -> moveToOtherGame(mod))
                    .setNegativeButton(android.R.string.cancel, null)
                    .show();
            });
        });
    }

    /** "Turn on now" after an import: the new mod switched on, at the top of the list. */
    private void enableOnTop(File dir) {
        ModManager.setActiveMod(this, dir.getName());
        for (int i = 0; i < mods.size(); i++) {
            ModManager.Mod mod = mods.get(i);
            if (mod.dir.getAbsolutePath().equals(dir.getAbsolutePath())) {
                mods.remove(i);
                mod.enabled = true;
                ModManager.noteEnabled(this, mod);
                mods.add(0, mod);
                changed();
                return;
            }
        }
    }

    private static String humanBytes(long bytes) {
        if (bytes < 1024) {
            return bytes + " B";
        }
        double value = bytes;
        String[] units = { "KB", "MB", "GB", "TB" };
        int unit = -1;
        do {
            value /= 1024.0;
            unit++;
        } while (value >= 1024.0 && unit < units.length - 1);
        return String.format(Locale.US, "%.1f %s", value, units[unit]);
    }
}
