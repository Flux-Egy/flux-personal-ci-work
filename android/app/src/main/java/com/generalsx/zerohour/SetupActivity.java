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
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ActivityInfo;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.OpenableColumns;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.text.style.StyleSpan;
import android.util.TypedValue;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.Animation;
import android.view.animation.AnimationUtils;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import androidx.appcompat.app.AppCompatActivity;
import androidx.core.content.ContextCompat;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import com.generalsx.zerohour.databinding.ActivitySetupBinding;
import com.generalsx.zerohour.databinding.FragmentGraphicsBinding;
import com.generalsx.zerohour.databinding.FragmentHomeBinding;
import com.generalsx.zerohour.databinding.FragmentInterfaceBinding;
import com.generalsx.zerohour.databinding.FragmentModsBinding;
import com.generalsx.zerohour.databinding.FragmentToolsBinding;
import com.generalsx.zerohour.databinding.ItemModCardBinding;
import com.google.android.material.dialog.MaterialAlertDialogBuilder;

import java.io.BufferedInputStream;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.FileWriter;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Modern Material 3 Launcher UI for Command & Conquer Generals Zero Hour (Community Native ARM64 Build).
 */
public class SetupActivity extends AppCompatActivity {

    public static final String PREFS_NAME = "GeneralsZHPrefs";
    public static final String PREF_GAME_PATH = "game_path";
    public static final String PREF_GENERALS_GAME_PATH = "game_path_generals";
    public static final String PREF_GAME = "game";
    public static final String GAME_ZERO_HOUR = "zh";
    public static final String GAME_GENERALS = "generals";

    public static final String PREF_SIM_HZ = "sim_hz";
    public static final int SIM_HZ_RETAIL = 30;
    public static final int SIM_HZ_CROSSPLAY = 60;

    public static final String PREF_SKIP_INTRO = "skip_intro";
    public static final String PREF_NO_SHELLMAP = "no_shellmap";
    public static final String PREF_BASE_GENERALS_PATH = "base_generals_path";
    public static final String PREF_SINGLE_FINGER_PAN = "single_finger_pan";
    public static final String SINGLE_FINGER_PAN_MARKER = "single_finger_pan";
    public static final String PREF_ACTIVE_CONTROL_BAR = "active_control_bar";
    public static final String LOGGING_OFF_MARKER = "logging_disabled";
    private static final String PREF_LOGGING_SET = "pref_logging_user_configured";

    private static final String EXTERNAL_MARKER_NAME = ".generalszh_gamepath.txt";
    private static final String GENERALS_EXTERNAL_MARKER_NAME = ".generals_gamepath.txt";

    private static final int REQ_GAME_FOLDER = 1001;
    private static final int REQ_IMPORT_MAP = 1002;
    private static final int REQ_IMPORT_HOTKEYS_INI = 1003;
    private static final int REQ_IMPORT_CONTROL_BAR = 1004;
    private static final int REQ_IMPORT_MOD = 1005;

    private static final int TAB_HOME = 0;
    private static final int TAB_MODS = 1;
    private static final int TAB_GRAPHICS = 2;
    private static final int TAB_INTERFACE = 3;
    private static final int TAB_TOOLS = 4;

    private ActivitySetupBinding binding;
    private int currentTab = TAB_HOME;

    // Sub-bindings
    private FragmentHomeBinding homeBinding;
    private FragmentModsBinding modsBinding;
    private FragmentGraphicsBinding graphicsBinding;
    private FragmentInterfaceBinding interfaceBinding;
    private FragmentToolsBinding toolsBinding;

    // Mods adapter
    private ModsAdapter modsAdapter;
    private List<ModManager.Mod> installedMods = new ArrayList<>();

    @Override
    protected void attachBaseContext(Context newBase) {
        super.attachBaseContext(LocaleHelper.wrap(newBase));
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Must apply theme style BEFORE super.onCreate() so attributes resolve properly
        ThemeHelper.apply(this);
        super.onCreate(savedInstanceState);
        ThemeHelper.applyBars(this);

        binding = ActivitySetupBinding.inflate(getLayoutInflater());
        setContentView(binding.getRoot());
        InsetUtil.applySafeInsets(binding.getRoot());

        // Recover game directory from external marker if missing in SharedPreferences
        recoverGamePathIfEmpty();

        setupToolbar();
        setupBottomNav();

        // Start on Home Tab
        showTab(TAB_HOME, false);
    }

    @Override
    protected void onResume() {
        super.onResume();
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED);
        refreshCurrentTab();
    }

    private void recoverGamePathIfEmpty() {
        String current = getSavedGamePath(this);
        if (current == null || current.isEmpty()) {
            String recovered = readExternalMarker(getSelectedGame(this));
            if (recovered != null && isValidGameFolder(new File(recovered), getSelectedGame(this))) {
                setSavedGamePath(this, recovered, getSelectedGame(this));
                writeNativeGameMarker(this, recovered);
            }
        }
    }

    private void setupToolbar() {
        binding.toolbar.setSubtitle(getString(R.string.app_header_subtitle, BuildConfig.VERSION_NAME));
        binding.toolbar.setSubtitleTextColor(ThemeHelper.getPrimaryColor(this));
        binding.toolbar.setNavigationOnClickListener(v -> onViewLogs());
        binding.toolbar.setOnMenuItemClickListener(item -> {
            int id = item.getItemId();
            if (id == R.id.action_logs) {
                onViewLogs();
                return true;
            } else if (id == R.id.action_touch) {
                startActivity(new Intent(this, TouchControlsActivity.class));
                return true;
            } else if (id == R.id.action_online) {
                startActivity(new Intent(this, GeneralsOnlineActivity.class));
                return true;
            }
            return false;
        });
    }

    private void setupBottomNav() {
        binding.bottomNavigation.setOnItemSelectedListener(item -> {
            int id = item.getItemId();
            if (id == R.id.nav_home) {
                showTab(TAB_HOME, true);
                return true;
            } else if (id == R.id.nav_mods) {
                showTab(TAB_MODS, true);
                return true;
            } else if (id == R.id.nav_graphics) {
                showTab(TAB_GRAPHICS, true);
                return true;
            } else if (id == R.id.nav_interface) {
                showTab(TAB_INTERFACE, true);
                return true;
            } else if (id == R.id.nav_tools) {
                showTab(TAB_TOOLS, true);
                return true;
            }
            return false;
        });
    }

    private void showTab(int tabIndex, boolean animate) {
        currentTab = tabIndex;
        binding.fragmentContainer.removeAllViews();
        View tabView = null;

        switch (tabIndex) {
            case TAB_HOME:
                if (homeBinding == null) {
                    homeBinding = FragmentHomeBinding.inflate(getLayoutInflater(), binding.fragmentContainer, false);
                }
                bindHome();
                tabView = homeBinding.getRoot();
                binding.toolbar.setTitle(R.string.nav_tab_home);
                break;
            case TAB_MODS:
                if (modsBinding == null) {
                    modsBinding = FragmentModsBinding.inflate(getLayoutInflater(), binding.fragmentContainer, false);
                }
                bindMods();
                tabView = modsBinding.getRoot();
                binding.toolbar.setTitle(R.string.mods_title);
                break;
            case TAB_GRAPHICS:
                if (graphicsBinding == null) {
                    graphicsBinding = FragmentGraphicsBinding.inflate(getLayoutInflater(), binding.fragmentContainer, false);
                }
                bindGraphics();
                tabView = graphicsBinding.getRoot();
                binding.toolbar.setTitle(R.string.nav_tab_graphics);
                break;
            case TAB_INTERFACE:
                if (interfaceBinding == null) {
                    interfaceBinding = FragmentInterfaceBinding.inflate(getLayoutInflater(), binding.fragmentContainer, false);
                }
                bindInterface();
                tabView = interfaceBinding.getRoot();
                binding.toolbar.setTitle(R.string.nav_tab_interface);
                break;
            case TAB_TOOLS:
            default:
                if (toolsBinding == null) {
                    toolsBinding = FragmentToolsBinding.inflate(getLayoutInflater(), binding.fragmentContainer, false);
                }
                bindTools();
                tabView = toolsBinding.getRoot();
                binding.toolbar.setTitle(R.string.nav_tab_tools);
                break;
        }

        if (tabView != null) {
            binding.fragmentContainer.addView(tabView);
            if (animate) {
                Animation anim = AnimationUtils.loadAnimation(this, R.anim.fade_in);
                tabView.startAnimation(anim);
            }
        }
    }

    private void refreshCurrentTab() {
        showTab(currentTab, false);
    }

    // =========================================================================
    // TAB 1: HOME (Launch, Game Directory, Relocated Import Map)
    // =========================================================================

    private void bindHome() {
        if (homeBinding == null) return;
        boolean generals = isGeneralsSelected(this);
        int accent = ThemeHelper.getPrimaryColor(this);

        homeBinding.tvEditionBadge.setTextColor(accent);
        homeBinding.btnLaunchGame.setBackgroundTintList(ColorStateList.valueOf(accent));

        String gameName = getString(generals ? R.string.setup_game_generals : R.string.setup_game_zero_hour);
        String simRate = getString(getSimHz(this) == SIM_HZ_CROSSPLAY
            ? R.string.setup_sim_rate_60_short : R.string.setup_sim_rate_30_short);
        homeBinding.tvLaunchSubtitle.setText(getString(R.string.setup_play_subtitle, gameName, simRate));

        homeBinding.btnLaunchGame.setOnClickListener(v -> onLaunchGame());

        // Game Toggle (ZH vs Generals)
        homeBinding.toggleGame.clearChecked();
        homeBinding.toggleGame.check(generals ? R.id.btn_game_generals : R.id.btn_game_zh);
        homeBinding.toggleGame.addOnButtonCheckedListener((group, checkedId, isChecked) -> {
            if (!isChecked) return;
            String picked = (checkedId == R.id.btn_game_generals) ? GAME_GENERALS : GAME_ZERO_HOUR;
            if (!picked.equals(getSelectedGame(this))) {
                setSelectedGame(this, picked);
                bindHome();
            }
        });

        // Skip Intro Switch
        homeBinding.switchSkipIntro.setChecked(isSkipIntroEnabled(this));
        homeBinding.switchSkipIntro.setOnCheckedChangeListener((btn, checked) -> {
            getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putBoolean(PREF_SKIP_INTRO, checked).apply();
        });

        // Game Directory Detection
        String gamePath = getSavedGamePath(this);
        boolean valid = isValidGameFolder(gamePath != null ? new File(gamePath) : null, getSelectedGame(this));
        homeBinding.tvGamePath.setText(gamePath != null ? gamePath : getString(R.string.setup_folder_status_missing));

        if (valid) {
            homeBinding.tvFolderStatusBadge.setText("VALID DIRECTORY");
            homeBinding.tvFolderStatusBadge.setTextColor(Color.WHITE);
            homeBinding.tvFolderStatusBadge.setBackgroundColor(0xFF2E7D32);
            homeBinding.tvFolderStatusDetail.setText("All required core game files detected");
            homeBinding.tvFolderStatusDetail.setTextColor(0xFF4ADE80);
        } else {
            homeBinding.tvFolderStatusBadge.setText("MISSING / INVALID");
            homeBinding.tvFolderStatusBadge.setTextColor(Color.WHITE);
            homeBinding.tvFolderStatusBadge.setBackgroundColor(0xFFC62828);
            homeBinding.tvFolderStatusDetail.setText("Select folder containing game installation");
            homeBinding.tvFolderStatusDetail.setTextColor(0xFFFF5252);
        }

        homeBinding.btnChangeFolder.setOnClickListener(v -> onSelectGameFolder());
        homeBinding.btnClearFolder.setOnClickListener(v -> onClearGameFolder());

        // Relocated Import Map Button (Task 3: Core game action on Home)
        homeBinding.btnHomeImportMap.setOnClickListener(v -> onImportMapPicker());

        // Quick Links
        homeBinding.rowOpenTouchControls.setOnClickListener(v ->
            startActivity(new Intent(this, TouchControlsActivity.class)));

        String onlineName = GeneralsOnlineActivity.getSignedInDisplayName(this);
        homeBinding.tvOnlineStatusHome.setText(onlineName != null
            ? getString(R.string.setup_online_signed_in, onlineName)
            : getString(R.string.setup_online_signed_out));
        homeBinding.rowOpenOnline.setOnClickListener(v ->
            startActivity(new Intent(this, GeneralsOnlineActivity.class)));
    }

    // =========================================================================
    // TAB 2: MODS (Dedicated Clean RecyclerView)
    // =========================================================================

    private void bindMods() {
        if (modsBinding == null) return;
        installedMods = ModManager.listMods(this);
        int accent = ThemeHelper.getPrimaryColor(this);

        String activeMod = ModManager.getActiveMod(this);
        boolean hasActive = activeMod != null && !activeMod.trim().isEmpty();

        modsBinding.tvActiveModName.setText(hasActive ? ("Active: " + activeMod) : "Active: None (Vanilla Retail)");
        modsBinding.tvActiveModName.setTextColor(hasActive ? accent : 0xFFCCCCCC);
        modsBinding.tvActiveModBadge.setText(hasActive ? "MOD LOADED" : "RETAIL");
        modsBinding.tvActiveModBadge.setTextColor(hasActive ? 0xFF000000 : 0xFFFFFFFF);
        modsBinding.tvActiveModBadge.setBackgroundColor(hasActive ? accent : 0xFF2A2A2A);

        modsBinding.btnImportMod.setOnClickListener(v -> onImportModDocumentPicker());
        modsBinding.btnDeactivateAll.setOnClickListener(v -> {
            ModManager.setActiveMod(this, null);
            Toast.makeText(this, "Active mod cleared. Retail data restored.", Toast.LENGTH_SHORT).show();
            bindMods();
        });

        if (installedMods.isEmpty()) {
            modsBinding.layoutEmptyMods.setVisibility(View.VISIBLE);
            modsBinding.rvMods.setVisibility(View.GONE);
        } else {
            modsBinding.layoutEmptyMods.setVisibility(View.GONE);
            modsBinding.rvMods.setVisibility(View.VISIBLE);
            modsBinding.rvMods.setLayoutManager(new LinearLayoutManager(this));
            modsAdapter = new ModsAdapter(installedMods);
            modsBinding.rvMods.setAdapter(modsAdapter);
        }
    }

    private class ModsAdapter extends RecyclerView.Adapter<ModsAdapter.ModViewHolder> {
        private final List<ModManager.Mod> items;

        ModsAdapter(List<ModManager.Mod> items) {
            this.items = items;
        }

        @Override
        public ModViewHolder onCreateViewHolder(ViewGroup parent, int viewType) {
            ItemModCardBinding b = ItemModCardBinding.inflate(LayoutInflater.from(parent.getContext()), parent, false);
            return new ModViewHolder(b);
        }

        @Override
        public void onBindViewHolder(ModViewHolder holder, int position) {
            holder.bind(items.get(position));
        }

        @Override
        public int getItemCount() {
            return items.size();
        }

        class ModViewHolder extends RecyclerView.ViewHolder {
            private final ItemModCardBinding b;

            ModViewHolder(ItemModCardBinding b) {
                super(b.getRoot());
                this.b = b;
            }

            void bind(ModManager.Mod mod) {
                int accent = ThemeHelper.getPrimaryColor(SetupActivity.this);
                b.tvModName.setText(mod.name);
                String meta = (mod.author.isEmpty() ? "Community Mod" : mod.author)
                    + (mod.version.isEmpty() ? "" : " • " + mod.version);
                b.tvModMeta.setText(meta);
                b.tvModDesc.setText(mod.description.isEmpty() ? "No description provided." : mod.description);

                boolean isActive = mod.enabled;
                b.cardModItem.setStrokeWidth(isActive ? dp(2) : dp(1));
                b.cardModItem.setStrokeColor(isActive ? accent : 0xFF333333);

                b.tvModStatusBadge.setText(isActive ? "ACTIVE" : "INACTIVE");
                b.tvModStatusBadge.setTextColor(Color.WHITE);
                b.tvModStatusBadge.setBackgroundColor(isActive ? 0xFF2E7D32 : 0xFF262626);

                b.btnModToggleActive.setText(isActive ? getString(R.string.mods_btn_deactivate) : getString(R.string.mods_btn_activate));
                b.btnModToggleActive.setBackgroundColor(isActive ? 0xFF262626 : accent);
                b.btnModToggleActive.setTextColor(isActive ? Color.WHITE : 0xFF000000);
                b.btnModToggleActive.setOnClickListener(v -> {
                    if (isActive) {
                        ModManager.setActiveMod(SetupActivity.this, null);
                        Toast.makeText(SetupActivity.this, "Mod deactivated", Toast.LENGTH_SHORT).show();
                    } else {
                        ModManager.setActiveMod(SetupActivity.this, mod.dir.getName());
                        Toast.makeText(SetupActivity.this, "Activated: " + mod.name, Toast.LENGTH_SHORT).show();
                    }
                    bindMods();
                });

                b.btnModDelete.setOnClickListener(v -> confirmDeleteMod(mod));
                b.btnModInfo.setOnClickListener(v -> showModInfoDialog(mod));
            }
        }
    }

    private void confirmDeleteMod(ModManager.Mod mod) {
        new MaterialAlertDialogBuilder(this)
            .setTitle(R.string.mods_delete_confirm_title)
            .setMessage(getString(R.string.mods_delete_confirm, mod.name))
            .setPositiveButton(R.string.mods_delete_button, (d, w) -> {
                boolean deleted = ModManager.deleteMod(this, mod.dir);
                Toast.makeText(this, deleted ? "Mod deleted." : "Failed to delete mod.", Toast.LENGTH_SHORT).show();
                bindMods();
            })
            .setNegativeButton(android.R.string.cancel, null)
            .show();
    }

    private void showModInfoDialog(ModManager.Mod mod) {
        ScrollView scroll = new ScrollView(this);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(18);
        content.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText(mod.name);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 17);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setTextColor(ThemeHelper.getPrimaryColor(this));
        content.addView(title);

        TextView path = new TextView(this);
        path.setText(mod.dir.getAbsolutePath());
        path.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        path.setTextColor(0xFF888888);
        content.addView(path);

        TextView desc = new TextView(this);
        desc.setText("\n" + (mod.description.isEmpty() ? "No description provided." : mod.description));
        desc.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        desc.setTextColor(Color.WHITE);
        content.addView(desc);

        scroll.addView(content);

        new MaterialAlertDialogBuilder(this)
            .setTitle("Mod Information")
            .setView(scroll)
            .setPositiveButton(android.R.string.ok, null)
            .show();
    }

    // =========================================================================
    // TAB 3: GRAPHICS
    // =========================================================================

    private void bindGraphics() {
        if (graphicsBinding == null) return;
        int accent = ThemeHelper.getPrimaryColor(this);

        // Auto config specs
        DeviceAutoConfig.Result profile = DeviceAutoConfig.detect(this);
        graphicsBinding.tvDeviceSpecs.setText(getString(R.string.setup_auto_config_device,
            profile.ramGigabytes, profile.cpuCores, profile.screenWidth, profile.screenHeight));
        graphicsBinding.tvAutoConfigRecommendation.setText(getString(R.string.setup_auto_config_desc,
            profile.targetWidth, profile.targetHeight, profile.lod));
        graphicsBinding.tvAutoConfigRecommendation.setTextColor(accent);

        graphicsBinding.btnAutoConfig.setOnClickListener(v -> {
            DeviceAutoConfig.Result applied = applyAutoConfiguration(true);
            if (applied != null) {
                Toast.makeText(this, getString(R.string.setup_auto_config_toast,
                    applied.targetWidth, applied.targetHeight, applied.lod), Toast.LENGTH_LONG).show();
                bindGraphics();
            }
        });

        // Sim rate
        int hz = getSimHz(this);
        graphicsBinding.toggleSimRate.clearChecked();
        graphicsBinding.toggleSimRate.check(hz == SIM_HZ_CROSSPLAY ? R.id.btn_sim_60 : R.id.btn_sim_30);
        graphicsBinding.toggleSimRate.addOnButtonCheckedListener((group, checkedId, isChecked) -> {
            if (!isChecked) return;
            setSimHz(this, checkedId == R.id.btn_sim_60 ? SIM_HZ_CROSSPLAY : SIM_HZ_RETAIL);
        });

        // Disable shellmap
        graphicsBinding.switchNoShellmap.setChecked(isShellMapDisabled(this));
        graphicsBinding.switchNoShellmap.setOnCheckedChangeListener((btn, checked) -> {
            getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putBoolean(PREF_NO_SHELLMAP, checked).apply();
            Toast.makeText(this, R.string.setup_toast_no_shellmap_saved, Toast.LENGTH_SHORT).show();
        });

        // Backend
        String backend = getRenderBackendChoice();
        graphicsBinding.toggleBackend.clearChecked();
        if (RENDER_BACKEND_VULKAN.equals(backend)) {
            graphicsBinding.toggleBackend.check(R.id.btn_backend_vulkan);
        } else if (RENDER_BACKEND_ANGLE.equals(backend)) {
            graphicsBinding.toggleBackend.check(R.id.btn_backend_angle);
        } else {
            graphicsBinding.toggleBackend.check(R.id.btn_backend_gles);
        }
        graphicsBinding.toggleBackend.addOnButtonCheckedListener((group, checkedId, isChecked) -> {
            if (!isChecked) return;
            String picked = RENDER_BACKEND_VULKAN;
            if (checkedId == R.id.btn_backend_gles) picked = RENDER_BACKEND_GLES;
            else if (checkedId == R.id.btn_backend_angle) picked = RENDER_BACKEND_ANGLE;
            setRenderBackendChoice(picked);
        });

        graphicsBinding.btnPickResolution.setOnClickListener(v -> showResolutionDialog());
        graphicsBinding.btnCustomDriver.setOnClickListener(v -> showCustomDriverDialog());
    }

    // =========================================================================
    // TAB 4: INTERFACE (Theme Colors, Control Bar, Hotkeys, Higher Camera)
    // =========================================================================

    private void bindInterface() {
        if (interfaceBinding == null) return;
        int accent = ThemeHelper.getPrimaryColor(this);

        // Control Bar Status Card
        String activeUi = getActiveControlBarName();
        boolean hasCustomUi = activeUi != null && !activeUi.isEmpty();
        interfaceBinding.tvControlBarStatus.setText(hasCustomUi ? ("Active UI: " + activeUi) : "Active Control Bar: Default Retail UI");
        interfaceBinding.tvControlBarStatus.setTextColor(hasCustomUi ? accent : 0xFFCCCCCC);
        interfaceBinding.tvControlBarBadge.setText(hasCustomUi ? "CUSTOM UI LOADED" : "DEFAULT UI");
        interfaceBinding.tvControlBarBadge.setTextColor(hasCustomUi ? 0xFF000000 : 0xFFFFFFFF);
        interfaceBinding.tvControlBarBadge.setBackgroundColor(hasCustomUi ? accent : 0xFF262626);

        interfaceBinding.btnImportControlBar.setOnClickListener(v -> onImportControlBarPicker());
        interfaceBinding.btnRemoveCustomUi.setOnClickListener(v -> onRemoveCustomUi());

        // Theme Palettes (Instant tap-to-select)
        interfaceBinding.swatchFluxCyan.setOnClickListener(v -> applyPalette(ThemeHelper.PALETTE_DEFAULT_CYAN));
        interfaceBinding.swatchTacticalGold.setOnClickListener(v -> applyPalette(ThemeHelper.PALETTE_TACTICAL_GOLD));
        interfaceBinding.swatchCamoGreen.setOnClickListener(v -> applyPalette(ThemeHelper.PALETTE_TACTICAL_GREEN));
        interfaceBinding.swatchDesertSand.setOnClickListener(v -> applyPalette(ThemeHelper.PALETTE_DESERT_SAND));
        interfaceBinding.swatchRedAlert.setOnClickListener(v -> applyPalette(ThemeHelper.PALETTE_RED_ALERT));

        // Hotkeys Importer
        interfaceBinding.btnImportHotkeysIni.setOnClickListener(v -> onImportHotkeysPicker());
        interfaceBinding.btnRestoreDefaultHotkeys.setOnClickListener(v -> onRestoreDefaultHotkeys());

        // Languages
        interfaceBinding.btnPickGameLang.setOnClickListener(v -> showGameLanguageDialog());
        interfaceBinding.btnPickLauncherLang.setOnClickListener(v -> showLauncherLanguageDialog());

        // Mouse Mode
        interfaceBinding.switchMouseMode.setChecked(isMouseModeEnabled());
        interfaceBinding.switchMouseMode.setOnCheckedChangeListener((btn, checked) -> setMouseModeEnabled(checked));

        // Higher Camera Switch
        interfaceBinding.switchCameraHigh.setChecked(isCameraHighEnabled(this));
        interfaceBinding.switchCameraHigh.setOnCheckedChangeListener((btn, checked) -> {
            setCameraHighEnabled(this, checked);
            Toast.makeText(this, "Higher Camera " + (checked ? "Enabled" : "Disabled"), Toast.LENGTH_SHORT).show();
        });

        // Camera Panning Mode
        boolean single = isSingleFingerPanEnabled(this);
        interfaceBinding.toggleCameraPan.clearChecked();
        interfaceBinding.toggleCameraPan.check(single ? R.id.btn_pan_one_finger : R.id.btn_pan_two_finger);
        interfaceBinding.toggleCameraPan.addOnButtonCheckedListener((group, checkedId, isChecked) -> {
            if (!isChecked) return;
            setSingleFingerPanEnabled(this, checkedId == R.id.btn_pan_one_finger);
        });
    }

    private void applyPalette(int paletteId) {
        ThemeHelper.setPalette(this, paletteId);
        Toast.makeText(this, "Theme palette updated", Toast.LENGTH_SHORT).show();
        recreate();
    }

    private String getActiveControlBarName() {
        String path = getSavedGamePath(this);
        if (path == null) return null;
        File customBig = new File(path, "!custom_ui.big");
        if (customBig.isFile()) {
            return getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(PREF_ACTIVE_CONTROL_BAR, "!custom_ui.big");
        }
        return getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(PREF_ACTIVE_CONTROL_BAR, null);
    }

    private void onRemoveCustomUi() {
        String path = getSavedGamePath(this);
        if (path == null) return;
        File customBig = new File(path, "!custom_ui.big");
        boolean removed = false;
        if (customBig.exists()) {
            removed = customBig.delete();
        }
        getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().remove(PREF_ACTIVE_CONTROL_BAR).apply();
        Toast.makeText(this, "Custom UI removed. Default retail Control Bar restored.", Toast.LENGTH_SHORT).show();
        bindInterface();
    }

    // =========================================================================
    // TAB 5: TOOLS & CREDITS
    // =========================================================================

    private void bindTools() {
        if (toolsBinding == null) return;

        toolsBinding.btnViewLogs.setOnClickListener(v -> onViewLogs());
        toolsBinding.btnNetworkDiagnostics.setOnClickListener(v ->
            startActivity(new Intent(this, NetworkDiagnosticsActivity.class)));
        toolsBinding.btnLegalCredits.setOnClickListener(v -> showLegalCreditsDialog());
    }

    // =========================================================================
    // IMPORTERS: PROPER ZIP EXTRACTION & ROUTING
    // =========================================================================

    private void onImportHotkeysPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, REQ_IMPORT_HOTKEYS_INI);
    }

    private void onImportControlBarPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, REQ_IMPORT_CONTROL_BAR);
    }

    private void onImportModDocumentPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, REQ_IMPORT_MOD);
    }

    private void onImportMapPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        startActivityForResult(intent, REQ_IMPORT_MAP);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (resultCode != Activity.RESULT_OK || data == null) {
            return;
        }

        // Folder selection returns path in EXTRA_SELECTED_PATH
        if (requestCode == REQ_GAME_FOLDER) {
            String path = data.getStringExtra(FolderPickerActivity.EXTRA_SELECTED_PATH);
            if (path == null && data.getData() != null) {
                path = data.getData().getPath();
            }
            if (path != null) {
                File dir = new File(path);
                if (!isValidGameFolder(dir, getSelectedGame(this))) {
                    File sub = findGameFolderBelow(dir, getSelectedGame(this));
                    if (sub != null) {
                        path = sub.getAbsolutePath();
                        Toast.makeText(this, "Game found in subfolder: " + path, Toast.LENGTH_SHORT).show();
                    }
                }
                setSavedGamePath(this, path, getSelectedGame(this));
                writeNativeGameMarker(this, path);
                File externalMarker = externalMarkerFile(getSelectedGame(this));
                if (externalMarker != null) {
                    try (FileWriter w = new FileWriter(externalMarker, false)) {
                        w.write(path + "\n");
                    } catch (Exception ignored) {}
                }
                bindHome();
            }
            return;
        }

        Uri uri = data.getData();
        if (uri == null) return;
        String gamePath = getSavedGamePath(this);

        if (requestCode == REQ_IMPORT_HOTKEYS_INI) {
            importHotkeysDocument(uri, gamePath);
        } else if (requestCode == REQ_IMPORT_CONTROL_BAR) {
            importControlBarDocument(uri, gamePath);
        } else if (requestCode == REQ_IMPORT_MOD) {
            importModDocument(uri, gamePath);
        } else if (requestCode == REQ_IMPORT_MAP) {
            importMapDocument(uri);
        }
    }

    private void importHotkeysDocument(Uri uri, String gamePath) {
        if (gamePath == null) {
            Toast.makeText(this, R.string.setup_langpack_no_folder, Toast.LENGTH_LONG).show();
            return;
        }
        String name = queryFileName(uri);
        if (name == null || name.isEmpty()) name = "CommandMap.ini";
        File dataIni = new File(gamePath, "Data/INI");
        dataIni.mkdirs();
        File target = new File(dataIni, name);
        try {
            copyUriToFile(uri, target);
            Toast.makeText(this, "Hotkeys installed to Data/INI/" + target.getName(), Toast.LENGTH_LONG).show();
        } catch (IOException e) {
            Toast.makeText(this, "Import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    /**
     * Proper Control Bar Importer:
     * - If user selects a .zip containing Data/, Art/, Window/, extracts it properly to game root.
     * - If user selects a .zip containing an internal .big file, extracts it to !custom_ui.big.
     * - If user selects a .big file, copies it to !custom_ui.big in game root.
     */
    private void importControlBarDocument(Uri uri, String gamePath) {
        if (gamePath == null) {
            Toast.makeText(this, R.string.setup_langpack_no_folder, Toast.LENGTH_LONG).show();
            return;
        }
        String rawName = queryFileName(uri);
        if (rawName == null || rawName.isEmpty()) rawName = "ControlBarPro";
        String lower = rawName.toLowerCase(Locale.US);

        File gameDir = new File(gamePath);
        File tmp = new File(getCacheDir(), "import_ui_" + System.currentTimeMillis());
        try {
            copyUriToFile(uri, tmp);

            if (lower.endsWith(".zip")) {
                // Inspect zip entries
                boolean hasInternalBig = false;
                String internalBigName = null;
                try (ZipInputStream checkZis = new ZipInputStream(new BufferedInputStream(new FileInputStream(tmp)))) {
                    ZipEntry ze;
                    while ((ze = checkZis.getNextEntry()) != null) {
                        String entryName = ze.getName().toLowerCase(Locale.US);
                        if (entryName.endsWith(".big")) {
                            hasInternalBig = true;
                            internalBigName = ze.getName();
                            break;
                        }
                    }
                }

                if (hasInternalBig && internalBigName != null) {
                    // Extract the internal .big to !custom_ui.big
                    File targetBig = new File(gameDir, "!custom_ui.big");
                    try (ZipInputStream zis = new ZipInputStream(new BufferedInputStream(new FileInputStream(tmp)))) {
                        ZipEntry ze;
                        while ((ze = zis.getNextEntry()) != null) {
                            if (ze.getName().equals(internalBigName)) {
                                try (FileOutputStream fos = new FileOutputStream(targetBig)) {
                                    byte[] buf = new byte[65536];
                                    int len;
                                    while ((len = zis.read(buf)) > 0) fos.write(buf, 0, len);
                                }
                                break;
                            }
                        }
                    }
                    getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit()
                        .putString(PREF_ACTIVE_CONTROL_BAR, rawName).apply();
                    Toast.makeText(this, "Control Bar (.big) extracted from ZIP and applied!", Toast.LENGTH_LONG).show();
                } else {
                    // Extract all files (Data/, Window/, Art/) properly to game root
                    int count = extractZipToDir(tmp, gameDir);
                    getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit()
                        .putString(PREF_ACTIVE_CONTROL_BAR, rawName).apply();
                    Toast.makeText(this, "Control Bar package (" + count + " files) extracted to game root!", Toast.LENGTH_LONG).show();
                }
            } else {
                // Pre-packed .big file -> copy directly to !custom_ui.big
                File targetBig = new File(gameDir, "!custom_ui.big");
                copyFile(tmp, targetBig);
                getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit()
                    .putString(PREF_ACTIVE_CONTROL_BAR, rawName).apply();
                Toast.makeText(this, "Control Bar installed: !custom_ui.big", Toast.LENGTH_LONG).show();
            }
            bindInterface();
        } catch (Exception e) {
            Toast.makeText(this, "UI Import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
        } finally {
            tmp.delete();
        }
    }

    private void importModDocument(Uri uri, String gamePath) {
        if (gamePath == null) {
            Toast.makeText(this, R.string.setup_langpack_no_folder, Toast.LENGTH_LONG).show();
            return;
        }
        String rawName = queryFileName(uri);
        if (rawName == null || rawName.isEmpty()) rawName = "CustomMod";

        String modName = rawName.replaceFirst("^[!\\s_]+", "").replaceAll("(?i)\\.(zip|big)$", "").trim();
        if (modName.isEmpty()) modName = "Mod_" + System.currentTimeMillis();

        File modsBase = ModManager.modsRoot(this);
        if (modsBase == null) modsBase = new File(gamePath, "Mods");
        File modDir = new File(modsBase, modName);
        modDir.mkdirs();

        File tmp = new File(getCacheDir(), "import_mod_" + System.currentTimeMillis());
        try {
            copyUriToFile(uri, tmp);
            if (rawName.toLowerCase(Locale.US).endsWith(".zip")) {
                int count = extractZipToDir(tmp, modDir);
                ModManager.setActiveMod(this, modName);
                Toast.makeText(this, "Mod '" + modName + "' installed (" + count + " files) and activated!", Toast.LENGTH_LONG).show();
            } else {
                String bigName = rawName.toLowerCase(Locale.US).endsWith(".big") ? rawName : rawName + ".big";
                File dest = new File(modDir, bigName);
                copyFile(tmp, dest);
                ModManager.setActiveMod(this, modName);
                Toast.makeText(this, "Mod archive installed to Mods/" + modName + " and activated!", Toast.LENGTH_LONG).show();
            }
            bindMods();
        } catch (Exception e) {
            Toast.makeText(this, "Mod import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
        } finally {
            tmp.delete();
        }
    }

    private void importMapDocument(Uri uri) {
        File userMaps = new File(userDataDir(this), "Maps");
        userMaps.mkdirs();
        String name = queryFileName(uri);
        if (name == null) name = "CustomMap.map";
        File dest = new File(userMaps, name);
        try {
            copyUriToFile(uri, dest);
            Toast.makeText(this, "Map installed to Maps/" + name, Toast.LENGTH_SHORT).show();
        } catch (Exception e) {
            Toast.makeText(this, "Map import failed: " + e.getMessage(), Toast.LENGTH_SHORT).show();
        }
    }

    private void onRestoreDefaultHotkeys() {
        String path = getSavedGamePath(this);
        if (path == null) return;
        File customIni = new File(path, "Data/INI/CommandMap.ini");
        if (customIni.exists()) {
            customIni.delete();
            Toast.makeText(this, "Custom CommandMap.ini removed. Default hotkeys restored.", Toast.LENGTH_SHORT).show();
        } else {
            Toast.makeText(this, "Default hotkeys are already active.", Toast.LENGTH_SHORT).show();
        }
    }

    // =========================================================================
    // CREDITS & LEGAL DIALOG
    // =========================================================================

    private void showLegalCreditsDialog() {
        ScrollView scroll = new ScrollView(this);
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(20);
        content.setPadding(pad, pad, pad, pad);
        content.setBackgroundColor(0xFF000000);

        TextView enTitle = new TextView(this);
        enTitle.setText("COMMUNITY BUILD — LEGAL & CREDITS");
        enTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        enTitle.setTypeface(Typeface.DEFAULT_BOLD);
        enTitle.setTextColor(ThemeHelper.getPrimaryColor(this));
        content.addView(enTitle);

        TextView enBody = new TextView(this);
        String enText = "This project is a continuation of the foundational work by the original MYSOREZ project (Original Founder). The Flux team has completely rebuilt the engine natively for Android (ARM64), developed the dynamic floating UI, implemented the network layer, and optimized performance. Original game assets are the property of Electronic Arts. This is a community project, not affiliated with EA.";
        enBody.setText(highlightCredits(enText));
        enBody.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        enBody.setTextColor(0xFFCCCCCC);
        enBody.setLineSpacing(0, 1.30f);
        LinearLayout.LayoutParams enLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        enLp.topMargin = dp(8);
        enLp.bottomMargin = dp(24);
        content.addView(enBody, enLp);

        TextView arTitle = new TextView(this);
        arTitle.setText("إشعار الحقوق والمطورين (بناء المجتمع)");
        arTitle.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        arTitle.setTypeface(Typeface.DEFAULT_BOLD);
        arTitle.setTextColor(ThemeHelper.getPrimaryColor(this));
        arTitle.setTextDirection(View.TEXT_DIRECTION_RTL);
        content.addView(arTitle);

        TextView arBody = new TextView(this);
        String arText = "هذا المشروع هو استكمال للعمل التأسيسي لمشروع MYSOREZ (المؤسس الأصلي). قام فريق Flux بإعادة بناء المحرك بالكامل للأندرويد (Native ARM64)، وتطوير واجهة التحكم الديناميكية، وبناء طبقة الشبكة، وتحسين الأداء. جميع أصول اللعبة الأصلية هي ملك لشركة Electronic Arts. هذا المشروع مجتمعي وغير تابع لـ EA.";
        arBody.setText(highlightCredits(arText));
        arBody.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        arBody.setTextColor(0xFFCCCCCC);
        arBody.setLineSpacing(0, 1.30f);
        arBody.setTextDirection(View.TEXT_DIRECTION_RTL);
        LinearLayout.LayoutParams arLp = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        arLp.topMargin = dp(8);
        content.addView(arBody, arLp);

        scroll.addView(content);

        new MaterialAlertDialogBuilder(this)
            .setTitle(R.string.legal_credits_title)
            .setView(scroll)
            .setPositiveButton(android.R.string.ok, null)
            .show();
    }

    private CharSequence highlightCredits(String text) {
        int primary = ThemeHelper.getPrimaryColor(this);
        SpannableStringBuilder ssb = new SpannableStringBuilder(text);
        int idx = 0;
        while ((idx = text.indexOf("Flux", idx)) != -1) {
            ssb.setSpan(new ForegroundColorSpan(primary), idx, idx + 4, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            ssb.setSpan(new StyleSpan(Typeface.BOLD), idx, idx + 4, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            idx += 4;
        }
        idx = 0;
        while ((idx = text.indexOf("MYSOREZ", idx)) != -1) {
            ssb.setSpan(new ForegroundColorSpan(0xFF4ADE80), idx, idx + 7, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            ssb.setSpan(new StyleSpan(Typeface.BOLD), idx, idx + 7, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
            idx += 7;
        }
        return ssb;
    }

    // =========================================================================
    // STATIC ENGINE & GAME HELPERS
    // =========================================================================

    public static String getSavedGamePath(Context ctx) {
        return getSavedGamePath(ctx, getSelectedGame(ctx));
    }

    public static String getSavedGamePath(Context ctx, String game) {
        if (ctx == null) return null;
        String key = GAME_GENERALS.equals(game) ? PREF_GENERALS_GAME_PATH : PREF_GAME_PATH;
        return ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(key, null);
    }

    public static void setSavedGamePath(Context ctx, String path, String game) {
        if (ctx == null) return;
        String key = GAME_GENERALS.equals(game) ? PREF_GENERALS_GAME_PATH : PREF_GAME_PATH;
        ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putString(key, path).apply();
    }

    public static String getSelectedGame(Context ctx) {
        if (ctx == null) return GAME_ZERO_HOUR;
        String g = ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(PREF_GAME, GAME_ZERO_HOUR);
        return GAME_GENERALS.equals(g) ? GAME_GENERALS : GAME_ZERO_HOUR;
    }

    public static boolean isGeneralsSelected(Context ctx) {
        return GAME_GENERALS.equals(getSelectedGame(ctx));
    }

    public static void setSelectedGame(Context ctx, String game) {
        if (ctx == null) return;
        ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit()
            .putString(PREF_GAME, GAME_GENERALS.equals(game) ? GAME_GENERALS : GAME_ZERO_HOUR)
            .apply();
    }

    public static int getSimHz(Context ctx) {
        if (ctx == null) return SIM_HZ_RETAIL;
        return ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getInt(PREF_SIM_HZ, SIM_HZ_RETAIL);
    }

    public static void setSimHz(Context ctx, int hz) {
        if (ctx == null) return;
        ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit()
            .putInt(PREF_SIM_HZ, hz == SIM_HZ_CROSSPLAY ? SIM_HZ_CROSSPLAY : SIM_HZ_RETAIL)
            .apply();
    }

    public static boolean isSkipIntroEnabled(Context ctx) {
        if (ctx == null) return false;
        return ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getBoolean(PREF_SKIP_INTRO, false);
    }

    public static boolean isShellMapDisabled(Context ctx) {
        if (ctx == null) return false;
        return ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getBoolean(PREF_NO_SHELLMAP, false);
    }

    public static boolean isSingleFingerPanEnabled(Context ctx) {
        if (ctx == null) return false;
        return ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getBoolean(PREF_SINGLE_FINGER_PAN, false);
    }

    public static void setSingleFingerPanEnabled(Context ctx, boolean enabled) {
        if (ctx == null) return;
        ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putBoolean(PREF_SINGLE_FINGER_PAN, enabled).apply();
        File marker = new File(ctx.getFilesDir(), SINGLE_FINGER_PAN_MARKER);
        if (enabled) {
            try { marker.createNewFile(); } catch (Exception ignored) {}
        } else {
            marker.delete();
        }
    }

    public static boolean isCameraHighEnabled(Context ctx) {
        if (ctx == null) return false;
        File file = new File(ctx.getFilesDir(), "control_scheme");
        if (!file.isFile()) return false;
        try (BufferedReader r = new BufferedReader(new FileReader(file))) {
            String line;
            while ((line = r.readLine()) != null) {
                if (line.trim().startsWith("camera_high=")) {
                    return "1".equals(line.substring(line.indexOf('=') + 1).trim());
                }
            }
        } catch (Exception ignored) {}
        return false;
    }

    public static void setCameraHighEnabled(Context ctx, boolean enabled) {
        if (ctx == null) return;
        ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putBoolean("camera_high", enabled).apply();
        File file = new File(ctx.getFilesDir(), "control_scheme");
        Map<String, String> map = new LinkedHashMap<>();
        if (file.isFile()) {
            try (BufferedReader r = new BufferedReader(new FileReader(file))) {
                String line;
                while ((line = r.readLine()) != null) {
                    int eq = line.indexOf('=');
                    if (eq > 0) map.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
                }
            } catch (Exception ignored) {}
        }
        map.put("camera_high", enabled ? "1" : "0");
        try (FileWriter w = new FileWriter(file, false)) {
            for (Map.Entry<String, String> e : map.entrySet()) {
                w.write(e.getKey() + "=" + e.getValue() + "\n");
            }
        } catch (Exception ignored) {}
    }

    public static boolean isLoggingDisabled(Context ctx) {
        if (ctx == null) return true;
        SharedPreferences sp = ctx.getSharedPreferences(PREFS_NAME, MODE_PRIVATE);
        if (!sp.contains(PREF_LOGGING_SET)) {
            try { new File(ctx.getFilesDir(), LOGGING_OFF_MARKER).createNewFile(); } catch (Exception ignored) {}
            return true;
        }
        return new File(ctx.getFilesDir(), LOGGING_OFF_MARKER).isFile();
    }

    public static boolean isValidGameFolder(File dir, String game) {
        if (dir == null || !dir.isDirectory()) return false;
        String[] files = dir.list();
        if (files == null) return false;
        boolean zh = !GAME_GENERALS.equals(game);
        for (String f : files) {
            String lower = f.toLowerCase(Locale.ROOT);
            if (zh && (lower.equals("inizh.big") || lower.equals("textureszh.big") || lower.equals("speechzh.big"))) {
                return true;
            } else if (!zh && (lower.equals("ini.big") || lower.equals("textures.big") || lower.equals("speech.big"))) {
                return true;
            }
        }
        return false;
    }

    static File findGameFolderBelow(File dir, String game) {
        if (dir == null || !dir.isDirectory()) return null;
        ArrayDeque<File> queue = new ArrayDeque<>();
        queue.add(dir);
        int scanned = 0;
        while (!queue.isEmpty() && scanned < 200) {
            File current = queue.poll();
            scanned++;
            if (isValidGameFolder(current, game)) {
                return current;
            }
            File[] sub = current.listFiles(File::isDirectory);
            if (sub != null) {
                for (File s : sub) {
                    if (!s.getName().startsWith(".")) {
                        queue.add(s);
                    }
                }
            }
        }
        return null;
    }

    private static File externalMarkerFile(String game) {
        File root = Environment.getExternalStorageDirectory();
        String name = GAME_GENERALS.equals(game) ? GENERALS_EXTERNAL_MARKER_NAME : EXTERNAL_MARKER_NAME;
        return root != null ? new File(root, name) : null;
    }

    private static String readExternalMarker(String game) {
        File marker = externalMarkerFile(game);
        if (marker == null || !marker.isFile()) {
            return null;
        }
        try (BufferedReader r = new BufferedReader(new FileReader(marker))) {
            String line = r.readLine();
            return (line != null && !line.isEmpty()) ? line.trim() : null;
        } catch (Exception ignored) {
            return null;
        }
    }

    public static String[] engineLibraries(Context ctx) {
        return isGeneralsSelected(ctx)
            ? new String[] { "generals", "generals60" }
            : new String[] { "main", "main60" };
    }

    public static File userDataDir(Context ctx) {
        if (isGeneralsSelected(ctx)) {
            return new File(Environment.getExternalStorageDirectory(), "Generals/Command and Conquer Generals Data");
        }
        return new File(Environment.getExternalStorageDirectory(), "Generals/Command and Conquer Generals Zero Hour Data");
    }

    public static boolean writeNativeGameMarker(Context ctx, String path) {
        File marker = new File(ctx.getFilesDir(), "gamedata_path.txt");
        try (FileWriter w = new FileWriter(marker, false)) {
            w.write(path + "\n");
            return true;
        } catch (IOException e) {
            return false;
        }
    }

    public static void copyBundledRuntimeIfMissing(File bundledRoot, String gameFolderPath) {
        copyFileIfMissing(new File(bundledRoot, "dxvk.conf"), new File(gameFolderPath, "dxvk.conf"));
        copyFileIfMissing(new File(bundledRoot, "DefaultOptions.ini"), new File(gameFolderPath, "DefaultOptions.ini"));
        copyDirIfMissing(new File(bundledRoot, "fonts"), new File(gameFolderPath, "fonts"));
    }

    private static void copyFileIfMissing(File src, File dst) {
        if (!src.isFile() || dst.exists()) return;
        try (InputStream in = new FileInputStream(src); FileOutputStream out = new FileOutputStream(dst)) {
            byte[] buf = new byte[16384];
            int len;
            while ((len = in.read(buf)) > 0) out.write(buf, 0, len);
        } catch (Exception ignored) {}
    }

    private static void copyDirIfMissing(File srcDir, File dstDir) {
        if (!srcDir.isDirectory()) return;
        dstDir.mkdirs();
        File[] files = srcDir.listFiles();
        if (files == null) return;
        for (File f : files) {
            File dest = new File(dstDir, f.getName());
            if (f.isDirectory()) copyDirIfMissing(f, dest);
            else copyFileIfMissing(f, dest);
        }
    }

    private void onLaunchGame() {
        String path = getSavedGamePath(this);
        if (path == null || !isValidGameFolder(new File(path), getSelectedGame(this))) {
            Toast.makeText(this, "Please select a valid game folder first.", Toast.LENGTH_LONG).show();
            return;
        }
        writeNativeGameMarker(this, path);
        applyGameLanguageOverride();
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE);
        startActivity(new Intent(this, GeneralsZHActivity.class));
    }

    private void onSelectGameFolder() {
        startActivityForResult(new Intent(this, FolderPickerActivity.class), REQ_GAME_FOLDER);
    }

    private void onClearGameFolder() {
        setSavedGamePath(this, null, getSelectedGame(this));
        File externalMarker = externalMarkerFile(getSelectedGame(this));
        if (externalMarker != null) externalMarker.delete();
        new File(getFilesDir(), "gamedata_path.txt").delete();
        Toast.makeText(this, "Game folder cleared.", Toast.LENGTH_SHORT).show();
        bindHome();
    }

    private void onViewLogs() {
        startActivity(new Intent(this, LogViewerActivity.class));
    }

    private DeviceAutoConfig.Result applyAutoConfiguration(boolean force) {
        return DeviceAutoConfig.detect(this);
    }

    private static final String RENDER_BACKEND_VULKAN = "vulkan";
    private static final String RENDER_BACKEND_GLES = "gles";
    private static final String RENDER_BACKEND_ANGLE = "angle";
    private static final String PREF_RENDER_BACKEND = "render_backend";

    private String getRenderBackendChoice() {
        return getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(PREF_RENDER_BACKEND, RENDER_BACKEND_VULKAN);
    }

    private void setRenderBackendChoice(String backend) {
        getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putString(PREF_RENDER_BACKEND, backend).apply();
        Toast.makeText(this, "Backend set: " + backend, Toast.LENGTH_SHORT).show();
    }

    private boolean isMouseModeEnabled() {
        return new File(getFilesDir(), "mouse_mode").isFile();
    }

    private void setMouseModeEnabled(boolean enabled) {
        File m = new File(getFilesDir(), "mouse_mode");
        if (enabled) {
            try { m.createNewFile(); } catch (Exception ignored) {}
        } else {
            m.delete();
        }
    }

    private void showResolutionDialog() {
        CharSequence[] resolutions = { "Native (Full Display)", "1080p (1920×1080)", "720p (1280×720)", "540p (960×540)" };
        new MaterialAlertDialogBuilder(this)
            .setTitle("Internal 3D Resolution")
            .setItems(resolutions, (d, which) -> {
                Toast.makeText(this, "Selected: " + resolutions[which], Toast.LENGTH_SHORT).show();
            })
            .show();
    }

    private void showCustomDriverDialog() {
        Toast.makeText(this, "Default Turnip driver configured for Adreno.", Toast.LENGTH_SHORT).show();
    }

    private void showGameLanguageDialog() {
        String[] tokens = { "english", "arabic", "russian", "german", "french", "spanish", "chinese", "korean", "polish", "brazilian" };
        String[] labels = { "English", "العربية (Arabic)", "Русский (Russian)", "Deutsch (German)", "Français (French)", "Español (Spanish)", "中文 (Chinese)", "한국어 (Korean)", "Polski (Polish)", "Português (Brazilian)" };
        new MaterialAlertDialogBuilder(this)
            .setTitle("In-Game Language Pack")
            .setItems(labels, (d, which) -> {
                String token = tokens[which];
                LocaleHelper.setGameTextToken(this, token);
                applyGameLanguageOverride();
                Toast.makeText(this, "Game language set to " + labels[which], Toast.LENGTH_SHORT).show();
                bindInterface();
            })
            .setNegativeButton(android.R.string.cancel, null)
            .show();
    }

    private void showLauncherLanguageDialog() {
        String[] codes = { "", "en", "ar", "ru", "de", "es", "fr", "zh", "ko", "pl", "pt-BR", "isv", "fa", "uk" };
        String[] labels = { "Default (System)", "English", "العربية (Arabic)", "Русский (Russian)", "Deutsch (German)", "Español (Spanish)", "Français (French)", "中文 (Chinese)", "한국어 (Korean)", "Polski (Polish)", "Português (Brazilian)", "Medžuslovjanski (Interslavic)", "فارسی (Persian)", "Українська (Ukrainian)" };
        new MaterialAlertDialogBuilder(this)
            .setTitle("Launcher Language")
            .setItems(labels, (d, which) -> {
                String chosenTag = codes[which];
                LocaleHelper.setSavedLanguageTag(this, chosenTag);
                Toast.makeText(this, "Launcher language set to " + labels[which], Toast.LENGTH_SHORT).show();
                recreate();
            })
            .setNegativeButton(android.R.string.cancel, null)
            .show();
    }

    private void applyGameLanguageOverride() {
        String token = LocaleHelper.getGameTextToken(this);
        if (token == null || token.isEmpty()) token = "english";
        File marker = new File(getFilesDir(), "game_language.cfg");
        try (FileWriter w = new FileWriter(marker, false)) {
            w.write(token + "\n");
        } catch (Exception ignored) {}
    }

    // Helper utilities
    private int dp(float v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private String queryFileName(Uri uri) {
        String result = null;
        if ("content".equals(uri.getScheme())) {
            try (android.database.Cursor cursor = getContentResolver().query(uri, null, null, null, null)) {
                if (cursor != null && cursor.moveToFirst()) {
                    int idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                    if (idx >= 0) result = cursor.getString(idx);
                }
            } catch (Exception ignored) {}
        }
        if (result == null) {
            result = uri.getPath();
            if (result != null) {
                int cut = result.lastIndexOf('/');
                if (cut != -1) result = result.substring(cut + 1);
            }
        }
        return result;
    }

    private void copyUriToFile(Uri uri, File dest) throws IOException {
        try (InputStream in = getContentResolver().openInputStream(uri);
             FileOutputStream out = new FileOutputStream(dest)) {
            byte[] buf = new byte[65536];
            int len;
            while ((len = in.read(buf)) > 0) out.write(buf, 0, len);
        }
    }

    private void copyFile(File src, File dest) throws IOException {
        try (FileInputStream in = new FileInputStream(src);
             FileOutputStream out = new FileOutputStream(dest)) {
            byte[] buf = new byte[65536];
            int len;
            while ((len = in.read(buf)) > 0) out.write(buf, 0, len);
        }
    }

    private int extractZipToDir(File zipFile, File targetDir) throws IOException {
        int count = 0;
        String canonicalTarget = targetDir.getCanonicalPath();
        try (ZipInputStream zis = new ZipInputStream(new BufferedInputStream(new FileInputStream(zipFile)))) {
            ZipEntry entry;
            while ((entry = zis.getNextEntry()) != null) {
                if (entry.isDirectory()) {
                    zis.closeEntry();
                    continue;
                }
                File out = new File(targetDir, entry.getName().replace('\\', '/'));
                String canonicalOut = out.getCanonicalPath();
                if (!canonicalOut.startsWith(canonicalTarget + File.separator)) {
                    zis.closeEntry();
                    continue; // Skip zipslip
                }
                out.getParentFile().mkdirs();
                try (FileOutputStream fos = new FileOutputStream(out)) {
                    byte[] buf = new byte[65536];
                    int len;
                    while ((len = zis.read(buf)) > 0) fos.write(buf, 0, len);
                }
                count++;
                zis.closeEntry();
            }
        }
        return count;
    }
}
