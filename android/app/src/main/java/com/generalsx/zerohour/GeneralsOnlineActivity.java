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

// GeneralsX @feature Android port 10/07/2026
//
// Account login for GeneralsOnline (playgenerals.online / TheSuperHackers
// GeneralsOnlineServices), the actively-maintained GameSpy replacement for
// Zero Hour multiplayer -- see docs/port/... for how this was chosen over
// Revora/CnC-Online (which retired Generals/ZH support and redirects here).
//
// GeneralsX @bugfix Android port 10/07/2026 First cut of this screen made
// the user manually copy a code FROM the browser INTO the app -- wrong.
// The real client (github.com/GeneralsOnlineDevelopmentTeam/GameClient,
// OnlineServices_Auth.cpp: NGMP_OnlineServices_AuthInterface::BeginLogin)
// generates the code itself, embeds it directly in the URL it opens
// (playgenerals.online/login/?gamecode=<code>), and polls CheckLogin with
// that same code -- the user never sees or types the code at all, only
// picks Steam/Discord/GameReplays on the site and comes back. Ported that
// exact flow here, including the refresh_token cache so repeat logins skip
// the browser entirely (LoginWithToken).
//
// GeneralsX @feature Flux Build 13/12/2026 2.0 personal: the flow above is retired. The game signs in by itself now
// (GenOnlineSignIn.cpp, login.generals.online) and keeps its session in files/genonline/credentials.json; this
// screen only says whether that session is saved and can forget it (GoLauncherState). The data card shows the
// GeneralsOnline pack and community patch actually on the phone, and Update checks GO's live channel and says
// "up to date" when nothing is newer -- it no longer installs the old playgenerals.online package, which replaced
// community patch 1.0.1 with an older file PC rooms refuse.

package com.generalsx.zerohour;

import android.app.Activity;
import android.app.AlertDialog;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import com.google.android.material.button.MaterialButton;

import java.io.File;

public class GeneralsOnlineActivity extends Activity {

    private final Handler handler = new Handler(Looper.getMainLooper());
    private TextView dataPackStatus;
    private com.google.android.material.button.MaterialButton dataPackButton;
    private com.google.android.material.button.MaterialButton dataPackDeleteButton;
    private com.google.android.material.materialswitch.MaterialSwitch dataPackSwitch;
    // GeneralsX @feature Android port 28/09/2026 "Use the patch with mods too" and which data mod
    // the game folder has (DataPackInstaller.findDataMod, scanned off the UI thread).
    private com.google.android.material.materialswitch.MaterialSwitch dataPackModsSwitch;
    private TextView dataPackModStatus;
    private String detectedDataMod;
    private TextView dataPackChip;
    private boolean dataPackBusy;
    // The automatic version check runs once per process, like the Updates card's.
    private static boolean sDataPackCheckedThisProcess;
    private TextView networkSettingsStatus;
    private TextView dataPackVersions;
    // Set once Update has written its result, so a later redraw does not replace it with the hint.
    private boolean dataPackShowsResult;
    private TextView crossPlayPatchChip;
    private TextView crossPlayHzChip;

    private TextView statusText;
    private MaterialButton signOutButton;

    @Override
    protected void attachBaseContext(android.content.Context newBase) {
        super.attachBaseContext(LocaleHelper.wrap(newBase));
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // GeneralsX @feature Android port 18/10/2026 The launcher's appearance (ThemeHelper).
        ThemeHelper.apply(this);
        super.onCreate(savedInstanceState);
        ThemeHelper.applyBars(this);
        // GeneralsX @feature Flux Build 10/11/2026 No online play while the offline money boost is on.
        if (SetupActivity.offlineMoneyOn(this)) {
            android.widget.Toast.makeText(this, R.string.offline_money_online_blocked, android.widget.Toast.LENGTH_LONG).show();
            finish();
            return;
        }
        setTitle(R.string.online_window_title);
        buildUi();
        refreshStatus();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) {
            handler.removeCallbacksAndMessages(null);
        }
    }

    // GeneralsX @feature Android port launcher-ui-2026 08/09/2026 Same shell
    // as every other launcher screen now: an app bar with the title, a
    // scrolling column of UiKit cards, one accent action.
    private void buildUi() {
        LinearLayout shell = new LinearLayout(this);
        shell.setOrientation(LinearLayout.VERTICAL);
        shell.setBackgroundColor(UiKit.color(this, R.color.gzh_background));
        setContentView(shell);
        InsetUtil.applySafeInsets(shell);

        UiKit.appBar(shell, getString(R.string.online_subtitle),
            getString(R.string.online_window_title), 0, null, null);

        android.widget.FrameLayout host = new android.widget.FrameLayout(this);
        shell.addView(host, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));
        LinearLayout page = UiKit.scrollingPage(host);

        LinearLayout statusCard = UiKit.card(page);
        UiKit.sectionHeader(statusCard, R.drawable.ic_gzh_account,
            getString(R.string.online_window_title), false);
        statusText = UiKit.body(statusCard, null);
        statusText.setTextIsSelectable(true);
        // GeneralsX @feature Android port 27/09/2026 See SetupActivity's online card: the service
        // keeps lobbies with different anti-cheat apart, and this client has none.
        // GeneralsX @tweak Android port 18/10/2026 Only about playing with PC players, so only while
        // cross-play is on (pc_crossplay in the signed settings; off since 18/10/2026).
        if (UpdateManager.featureEnabled(this, "pc_crossplay", false)) {
            UiKit.supporting(statusCard, getString(R.string.setup_online_anticheat_note));
        }
        // GeneralsX @feature Flux Build 13/12/2026 Sign-in is the game's (GenOnlineSignIn); this card says how.
        UiKit.supporting(statusCard, getString(R.string.online_signin_in_game));
        boolean batteryExempt = SetupActivity.isIgnoringBatteryOptimizations(this);
        UiKit.listRow(statusCard, batteryExempt ? R.drawable.ic_gzh_check : R.drawable.ic_gzh_info,
            getString(R.string.battery_opt_title),
            getString(batteryExempt ? R.string.battery_opt_desc_on : R.string.battery_opt_desc_off),
            () -> SetupActivity.requestBatteryOptimizationExemption(this));
        signOutButton = UiKit.button(statusCard, UiKit.BTN_DANGER, R.drawable.ic_gzh_trash,
            getString(R.string.online_button_sign_out), this::onSignOut);

        // GeneralsX @feature Android port 13/09/2026 The online data comes before
        // the cross-play toggle because it gates it: without the community patch
        // the INI checksum cannot match a PC lobby no matter what the toggle
        // claims for the EXE, so the thing that fixes that should be the one a
        // player reaches first.
        buildDataPackCard(page);

        // GeneralsX @feature Flux Build 07/11/2026 v1.4.0-community is Android-only: say so here too.
        addCrossplayNotice(page);
    }

    /**
     * GeneralsX @feature Flux Build 07/11/2026 Why there is no PC cross-play in v1.4.0-community (owner's
     * text, 13 locales); on Home and on this screen. The engine keeps PC lobbies out of the list and
     * reports this client's own checksum (GlobalData.cpp, signed pc_crossplay gate).
     */
    static void addCrossplayNotice(LinearLayout page) {
        android.content.Context c = page.getContext();
        LinearLayout card = UiKit.card(page);
        UiKit.sectionHeader(card, R.drawable.ic_gzh_globe, c.getString(R.string.crossplay_notice_title), false);
        UiKit.body(card, c.getString(R.string.crossplay_notice_body));
    }

    // GeneralsX @feature Android port 13/09/2026 Maps and the community data
    // patch, fetched straight from GeneralsOnline's own published package, so
    // that getting online needs nothing but this device. What the PC does with
    // an installer, this does with the ZIP the same release is published as --
    // see DataPackInstaller for why those two directories and nothing else.
    private void buildDataPackCard(LinearLayout page) {
        LinearLayout card = UiKit.card(page);
        UiKit.sectionHeader(card, R.drawable.ic_gzh_download,
            getString(R.string.online_card_datapacks), false);
        UiKit.supporting(card, getString(R.string.online_datapacks_help_go));

        dataPackChip = UiKit.chip(card, R.drawable.ic_gzh_info, "",
            R.color.gzh_status_warn, R.color.gzh_surface_container_high);

        dataPackStatus = UiKit.body(card, null);
        dataPackStatus.setTextIsSelectable(true);
        // GeneralsX @feature Flux Build 13/12/2026 What is installed, read from the files (GoLauncherState).
        dataPackVersions = UiKit.supporting(card, "");
        dataPackVersions.setTextIsSelectable(true);
        networkSettingsStatus = UiKit.supporting(card, "");

        dataPackButton = UiKit.button(card, UiKit.BTN_PRIMARY, R.drawable.ic_gzh_download,
            getString(R.string.online_button_datapacks_update), this::onUpdateDataPacks);
        dataPackDeleteButton = UiKit.button(card, UiKit.BTN_DANGER, R.drawable.ic_gzh_trash,
            getString(R.string.online_button_datapacks_delete), this::onDeleteDataPacks);

        // Off is a legitimate choice, and it should not mean deleting a 30MB
        // download: the PC client has the same switch. It only reaches the
        // engine on the next launch, which the description says.
        dataPackSwitch = UiKit.switchRow(card,
            getString(R.string.online_switch_datapacks),
            getString(R.string.online_switch_datapacks_desc));
        dataPackSwitch.setChecked(DataPackInstaller.isEnabled());
        dataPackSwitch.setOnCheckedChangeListener((button, checked) -> {
            if (!DataPackInstaller.setEnabled(this, checked)) {
                Toast.makeText(this, R.string.online_datapacks_switch_failed,
                    Toast.LENGTH_LONG).show();
                button.setChecked(!checked);
            }
            refreshDataPackCard();
        });

        // A data mod (Contra and the like) keeps the patch out by default: its INI files and the
        // patch's would mix. This is the player's override, for a mod made for the patch.
        dataPackModsSwitch = UiKit.switchRow(card,
            getString(R.string.online_switch_datapacks_mods),
            getString(R.string.online_switch_datapacks_mods_desc));
        dataPackModsSwitch.setChecked(DataPackInstaller.isEnabledWithMods());
        dataPackModsSwitch.setOnCheckedChangeListener((button, checked) -> {
            if (!DataPackInstaller.setEnabledWithMods(this, checked)) {
                Toast.makeText(this, R.string.online_datapacks_switch_failed,
                    Toast.LENGTH_LONG).show();
                button.setChecked(!checked);
            }
            refreshDataPackCard();
        });
        dataPackModStatus = UiKit.supporting(card, "");
        final String gamePath = SetupActivity.getSavedGamePath(this, SetupActivity.GAME_ZERO_HOUR);
        new Thread(() -> {
            final String mod = DataPackInstaller.findDataMod(gamePath);
            handler.post(() -> {
                // GeneralsX @bugfix Flux Build 05/11/2026 The scan now reads INI contents too and
                // can finish after the screen has closed.
                if (isFinishing() || isDestroyed()) {
                    return;
                }
                detectedDataMod = mod;
                refreshDataPackCard();
            });
        }, "gx-mod-scan").start();

        refreshDataPackCard();
        readPatchInBackground();
        maybeAutoCheckDataPacks();
    }

    /** Hashes the community patch once (cached by size and date), then redraws the card with its real version. */
    private void readPatchInBackground() {
        if (GoLauncherState.patchSha256IfKnown(this) != null || !DataPackInstaller.communityPatchFile().isFile()) {
            return;
        }
        final android.content.Context app = getApplicationContext();
        new Thread(() -> {
            GoLauncherState.patchSha256(app);
            handler.post(() -> {
                if (!isFinishing() && !isDestroyed()) {
                    refreshDataPackCard();
                }
            });
        }, "gx-patch-hash").start();
    }

    /**
     * GeneralsX @feature Flux Build 13/12/2026 Under "Check automatically", the card reads GO's live channel once per
     * process (a few bytes, nothing downloaded) so it can say whether a newer GeneralsOnline pack is out. The old
     * automatic install of the playgenerals.online package is gone: it overwrote community patch 1.0.1.
     */
    private void maybeAutoCheckDataPacks() {
        if (sDataPackCheckedThisProcess || dataPackBusy || !UpdateManager.isAutoCheckEnabled(this)) {
            return;
        }
        sDataPackCheckedThisProcess = true;
        final android.content.Context app = getApplicationContext();
        new Thread(() -> {
            try {
                GoDataUpdater.checkLive(app);
            } catch (Exception e) {
                NetworkTrace.write(app, "[go-data] live channel not reached: " + e.getClass().getSimpleName());
            }
            handler.post(() -> {
                if (!isFinishing() && !isDestroyed()) {
                    refreshDataPackCard();
                }
            });
        }, "gx-online-update-check").start();
    }

    private GoDataUpdater.Progress goProgress() {
        return (done, total) -> {
            final int percent = (int) (done * 100 / Math.max(1, total));
            handler.post(() -> dataPackStatus.setText(
                getString(R.string.online_datapacks_downloading, percent)));
        };
    }

    /**
     * One place decides what the card says. GeneralsX @feature Flux Build 13/12/2026 It reads the files: the GO pack
     * release in use (GoDataUpdater), the patch's own hash (GoLauncherState), the live release seen at the last check.
     * Nothing here waits for a sign-in any more; the data is the same for everyone.
     */
    private void refreshDataPackCard() {
        if (dataPackStatus == null) {
            return;
        }

        final File patch = DataPackInstaller.communityPatchFile();
        final boolean installed = patch.isFile();
        final String patchSha = GoLauncherState.patchSha256IfKnown(this);
        final String patchVersion = GoLauncherState.knownPatchVersion(patchSha, installed ? patch.length() : -1);
        // Known to be another file than 1.0.1 only once it has been hashed; until then nothing is claimed.
        final boolean patchMismatch = installed && patchSha != null && patchVersion == null;
        final String goRelease = GoDataUpdater.currentRelease(this);
        final String goNewer = GoDataUpdater.newerLiveSeen(this);

        final java.util.Date settingsDate = UpdateManager.settingsPublished(this);
        networkSettingsStatus.setText(settingsDate != null
            ? getString(R.string.online_network_settings,
                android.text.format.DateFormat.getDateFormat(this).format(settingsDate))
            : getString(R.string.online_network_settings_builtin));

        final String goLine = goNewer != null
            ? getString(R.string.online_pack_go_newer, goRelease, goNewer)
            : getString(R.string.online_pack_go, goRelease);
        final String patchLine;
        if (!installed) {
            patchLine = getString(R.string.online_pack_patch_missing);
        } else if (patchSha == null) {
            patchLine = getString(R.string.online_pack_patch_reading);
        } else if (patchVersion != null) {
            patchLine = getString(R.string.online_pack_patch_known, patchVersion);
        } else {
            patchLine = getString(R.string.online_pack_patch_other);
        }
        dataPackVersions.setText(goLine + "\n" + patchLine);
        if (!dataPackBusy && !dataPackShowsResult) {
            dataPackStatus.setText(goNewer != null
                ? getString(R.string.online_update_go_available, goNewer)
                : getString(R.string.online_update_press_to_check));
        }

        dataPackButton.setEnabled(!dataPackBusy);
        dataPackDeleteButton.setEnabled(installed && !dataPackBusy);
        dataPackSwitch.setEnabled(installed);
        dataPackSwitch.setChecked(DataPackInstaller.isEnabled());
        if (dataPackModsSwitch != null) {
            final boolean withMods = DataPackInstaller.isEnabledWithMods();
            dataPackModsSwitch.setEnabled(installed && DataPackInstaller.isEnabled());
            dataPackModsSwitch.setChecked(withMods);
            final int activeManagedMods = ModManager.enabledCount(this);
            if (activeManagedMods > 0) {
                dataPackModStatus.setText(getString(R.string.mods_online_active_banner, activeManagedMods)
                    + "\n" + getString(R.string.mods_online_crc_warning));
                dataPackModStatus.setTextColor(UiKit.color(this, R.color.gzh_status_warn));
                dataPackModStatus.setOnClickListener(v -> {
                    new AlertDialog.Builder(this)
                        .setTitle(R.string.mods_online_crc_title)
                        .setMessage(R.string.mods_online_crc_warning)
                        .setPositiveButton(R.string.mods_online_disable_all_btn, (d, w) -> {
                            ModManager.switchOff(this, null);
                            ModManager.writeActiveList(this);
                            refreshDataPackCard();
                            Toast.makeText(this, R.string.mods_toggle_off_vanilla_hint, Toast.LENGTH_SHORT).show();
                        })
                        .setNegativeButton(android.R.string.cancel, null)
                        .show();
                });
            } else if (detectedDataMod == null) {
                dataPackModStatus.setText(R.string.online_datapacks_mod_none);
                dataPackModStatus.setTextColor(UiKit.color(this, R.color.gzh_on_surface_variant));
                dataPackModStatus.setOnClickListener(null);
            } else {
                dataPackModStatus.setText(getString(withMods
                    ? R.string.online_datapacks_mod_found_forced
                    : R.string.online_datapacks_mod_found_skipped, detectedDataMod));
                dataPackModStatus.setTextColor(UiKit.color(this, R.color.gzh_on_surface_variant));
                dataPackModStatus.setOnClickListener(null);
            }
        }

        if (!installed) {
            setChip(dataPackChip, R.drawable.ic_gzh_info,
                R.string.online_datapacks_chip_patch_missing, R.color.gzh_status_warn);
        } else if (!DataPackInstaller.isEnabled()) {
            setChip(dataPackChip, R.drawable.ic_gzh_info,
                R.string.online_datapacks_chip_off, R.color.gzh_status_warn);
        } else if (patchMismatch) {
            setChip(dataPackChip, R.drawable.ic_gzh_info,
                R.string.online_datapacks_chip_patch_other, R.color.gzh_status_warn);
        } else if (goNewer != null) {
            setChip(dataPackChip, R.drawable.ic_gzh_download,
                R.string.online_datapacks_chip_update, R.color.gzh_status_warn);
        } else {
            setChip(dataPackChip, R.drawable.ic_gzh_check,
                R.string.online_datapacks_chip_ready, R.color.gzh_status_ok);
        }

        if (crossPlayPatchChip != null) {
            final boolean havePatch = DataPackInstaller.communityPatchFile().isFile();
            setChip(crossPlayPatchChip,
                havePatch ? R.drawable.ic_gzh_check : R.drawable.ic_gzh_info,
                havePatch ? R.string.online_crossplay_patch_found
                          : R.string.online_crossplay_patch_missing,
                havePatch ? R.color.gzh_status_ok : R.color.gzh_status_warn);
        }
    }

    // UiKit.chip() builds one; this restyles it afterwards, which the card
    // needs because its state changes without the screen being rebuilt.
    private void setChip(TextView chip, int iconRes, int labelRes, int colorRes) {
        if (chip == null) {
            return;
        }
        int tint = UiKit.color(this, colorRes);
        chip.setText(labelRes);
        chip.setTextColor(tint);
        android.graphics.drawable.Drawable icon =
            androidx.core.content.ContextCompat.getDrawable(this, iconRes);
        if (icon != null) {
            int size = Math.round(15 * getResources().getDisplayMetrics().density);
            icon.setBounds(0, 0, size, size);
            icon.setTint(tint);
            chip.setCompoundDrawablesRelative(icon, null, null, null);
        }
    }

    private void onDeleteDataPacks() {
        new android.app.AlertDialog.Builder(this)
            .setTitle(R.string.online_button_datapacks_delete)
            .setMessage(R.string.online_datapacks_delete_confirm)
            .setPositiveButton(R.string.online_button_datapacks_delete, (dialog, which) -> {
                if (dataPackBusy) {
                    return;
                }
                dataPackBusy = true;
                refreshDataPackCard();
                final android.content.Context app = getApplicationContext();
                new Thread(() -> {
                    final int removed = DataPackInstaller.uninstall(app);
                    handler.post(() -> {
                        dataPackBusy = false;
                        if (isFinishing() || isDestroyed()) {
                            return;
                        }
                        if (removed < 0) {
                            Toast.makeText(this, R.string.online_datapacks_delete_no_record,
                                Toast.LENGTH_LONG).show();
                        } else {
                            Toast.makeText(this,
                                getString(R.string.online_datapacks_deleted, removed),
                                Toast.LENGTH_LONG).show();
                        }
                        refreshDataPackCard();
                    });
                }, "gx-datapack-delete").start();
            })
            .setNegativeButton(R.string.common_cancel, null)
            .show();
    }

    /**
     * GeneralsX @feature Flux Build 13/12/2026 The smart Update. It asks GO's live channel for the newest pack and
     * downloads it only when it is newer than the one in use (GoDataUpdater.update verifies size and SHA-256 before it
     * replaces anything). When nothing is newer it says so. The community patch is never replaced from here: the old
     * playgenerals.online package is older than 1.0.1, and the address GeneralsOnline publishes patches at for its PC
     * launcher is not known to this app, so the card says the patch was left as it is.
     */
    private void onUpdateDataPacks() {
        if (dataPackBusy) {
            return;
        }
        dataPackBusy = true;
        dataPackButton.setEnabled(false);
        dataPackDeleteButton.setEnabled(false);
        dataPackStatus.setText(R.string.online_datapacks_checking);
        final android.content.Context app = getApplicationContext();

        new Thread(() -> {
            String updated = null;
            String error = null;
            try {
                updated = GoDataUpdater.update(app, goProgress());
            } catch (Exception e) {
                error = e.getMessage() != null ? e.getMessage() : e.getClass().getSimpleName();
                NetworkTrace.write(app, "[go-data] update from the launcher failed: " + e);
            }
            // GeneralsX @feature Flux Build 25/12/2026 Also download & verify Community Patch 1.0.1 alongside GO pack.
            String patchUpdated = null;
            String patchError = null;
            try {
                patchUpdated = GoDataUpdater.ensureCommunityPatch(app, (done, total) -> handler.post(() -> {
                    if (isFinishing() || isDestroyed()) {
                        return;
                    }
                    int pct = (int) (done * 100 / Math.max(1, total));
                    dataPackStatus.setText(getString(R.string.go_patch_progress, pct));
                }));
            } catch (Exception e) {
                patchError = e.getMessage() != null ? e.getMessage() : e.getClass().getSimpleName();
                NetworkTrace.write(app, "[community-patch] update from the launcher failed: " + e);
            }
            GoLauncherState.patchSha256(app);
            final String goUpdated = updated;
            final String goError = error;
            final String cpUpdated = patchUpdated;
            final String cpError = patchError;
            handler.post(() -> {
                dataPackBusy = false;
                if (isFinishing() || isDestroyed()) {
                    return;
                }
                refreshDataPackCard();
                final String goLine;
                if (goError != null) {
                    goLine = getString(R.string.online_update_go_failed, goError);
                } else if (goUpdated != null) {
                    goLine = getString(R.string.online_update_go_done, goUpdated);
                } else {
                    goLine = getString(R.string.online_update_go_current, GoDataUpdater.currentRelease(app));
                }
                final String patchLine;
                if (cpError != null) {
                    patchLine = getString(R.string.online_update_patch_failed, cpError);
                } else if (cpUpdated != null) {
                    patchLine = getString(R.string.online_update_patch_done, cpUpdated);
                } else {
                    patchLine = getString(R.string.online_update_patch_current, GoDataUpdater.COMMUNITY_PATCH_VERSION);
                }
                dataPackShowsResult = true;
                dataPackStatus.setText(goLine + "\n" + patchLine);
            });
        }, "gx-online-update").start();
    }

    // The engine reads this as a marker file in the game folder (GlobalData::init);
    // the switch just creates or deletes it. Same convention as the gx_* markers,
    // which is why it needs the game folder and says so when there is not one.
    private void buildCrossPlayCard(LinearLayout page) {
        LinearLayout card = UiKit.card(page);
        UiKit.sectionHeader(card, R.drawable.ic_gzh_globe,
            getString(R.string.online_card_crossplay), false);

        final HardwareTier tier = detectHardwareTier();
        if (tier == HardwareTier.TIER_LOW) {
            com.google.android.material.materialswitch.MaterialSwitch off = UiKit.switchRow(card,
                getString(R.string.online_switch_crossplay),
                getString(R.string.online_crossplay_tier_low));
            off.setChecked(false);
            off.setEnabled(false);
            return;
        }

        UiKit.supporting(card, getString(R.string.online_crossplay_help));
        UiKit.chip(card, R.drawable.ic_gzh_check,
            getString(tier == HardwareTier.TIER_HIGH ? R.string.online_crossplay_tier_high : R.string.online_crossplay_tier_mid_warning),
            tier == HardwareTier.TIER_HIGH ? R.color.gzh_status_ok : R.color.gzh_status_warn,
            R.color.gzh_surface_container_high);

        // GeneralsX @feature Android port 13/09/2026 The EXE checksum is only half
        // of what a PC-hosted game checks; the other half is the INI checksum, and
        // that one this device can genuinely match rather than claim. The PC client
        // mounts a community data patch it downloads into its user-data folder, so a
        // retail-only install computes a different number and is turned away no
        // matter what it reports for the EXE. Nothing here can fetch that file, so
        // say plainly whether it is present -- before the game-folder check below,
        // because the patch lives in the user-data folder either way.
        final boolean havePatch = DataPackInstaller.communityPatchFile().isFile();
        crossPlayPatchChip = UiKit.chip(card,
            havePatch ? R.drawable.ic_gzh_check : R.drawable.ic_gzh_info,
            getString(havePatch
                ? R.string.online_crossplay_patch_found
                : R.string.online_crossplay_patch_missing),
            havePatch ? R.color.gzh_status_ok : R.color.gzh_status_warn,
            R.color.gzh_surface_container_high);

        final File marker = crossPlayMarkerFile();
        if (marker == null) {
            UiKit.chip(card, R.drawable.ic_gzh_info,
                getString(R.string.setup_diagnostics_no_folder),
                R.color.gzh_status_warn, R.color.gzh_surface_container_high);
            return;
        }

        com.google.android.material.materialswitch.MaterialSwitch sw = UiKit.switchRow(card,
            getString(R.string.online_switch_crossplay),
            getString(R.string.online_switch_crossplay_desc));
        sw.setChecked(marker.isFile());
        sw.setOnCheckedChangeListener((button, checked) -> {
            if (checked) {
                try {
                    marker.createNewFile();
                } catch (java.io.IOException e) {
                    Toast.makeText(this,
                        getString(R.string.setup_toast_options_save_failed, e.getMessage()),
                        Toast.LENGTH_LONG).show();
                    button.setChecked(false);
                    return;
                }
                // GeneralsX @feature Android port 15/09/2026 Cross-play is not just a
                // checksum claim: the Windows client simulates at 60 Hz, and a 30 Hz
                // client cannot stay in lockstep with it whatever it reports. So turning
                // this on switches the engine too - and says so, because it costs twice
                // the logic work per second and a slow device will feel it.
                if (SetupActivity.getSimHz(this) != SetupActivity.SIM_HZ_CROSSPLAY) {
                    SetupActivity.setSimHz(this, SetupActivity.SIM_HZ_CROSSPLAY);
                    refreshCrossPlayHzChip();
                    new com.google.android.material.dialog.MaterialAlertDialogBuilder(this)
                        .setTitle(R.string.online_crossplay_hz_title)
                        .setMessage(R.string.online_crossplay_hz_message)
                        .setPositiveButton(android.R.string.ok, null)
                        .show();
                }
            } else {
                marker.delete();
            }
        });

        // The tick rate is the other half of cross-play, so show where it stands here
        // rather than making someone go and look in the graphics settings.
        crossPlayHzChip = UiKit.chip(card, R.drawable.ic_gzh_chip, "",
            R.color.gzh_on_surface, R.color.gzh_surface_container_high);
        refreshCrossPlayHzChip();
    }

    private void refreshCrossPlayHzChip() {
        if (crossPlayHzChip == null) {
            return;
        }
        boolean crossPlayRate = SetupActivity.getSimHz(this) == SetupActivity.SIM_HZ_CROSSPLAY;
        crossPlayHzChip.setText(getString(crossPlayRate
            ? R.string.online_crossplay_hz_60
            : R.string.online_crossplay_hz_30));
    }

    private File crossPlayMarkerFile() {
        String gamePath = SetupActivity.getSavedGamePath(this, SetupActivity.GAME_ZERO_HOUR);
        return gamePath != null ? new File(gamePath, "gx_pc_compat.txt") : null;
    }


    // GeneralsX @feature Flux Build 13/12/2026 Sign-out forgets the game's saved GeneralsOnline session
    // (GoLauncherState.forgetGameSession), plus anything the retired launcher sign-in left behind, so that the
    // game asks to sign in again. Local only, like the old button: the account itself is untouched.
    private void onSignOut() {
        new AlertDialog.Builder(this)
            .setTitle(R.string.online_signout_confirm_title)
            .setMessage(R.string.online_signout_confirm)
            .setPositiveButton(R.string.online_button_sign_out, (dialog, which) -> {
                final boolean ok = GoLauncherState.forgetGameSession(this);
                GeneralsOnlineSession.clearSession(this);
                refreshStatus();
                Toast.makeText(this, ok ? R.string.online_toast_signed_out : R.string.online_signout_failed,
                    Toast.LENGTH_LONG).show();
            })
            .setNegativeButton(R.string.common_cancel, null)
            .show();
    }

    private void refreshStatus() {
        final boolean signedIn = isSignedIn(this);
        statusText.setText(signedIn
            ? R.string.online_signin_status_saved
            : R.string.online_signin_status_none);
        signOutButton.setEnabled(signedIn);
        refreshDataPackCard();
    }

    @Override
    protected void onResume() {
        super.onResume();
        // The game may have signed in or out since this screen was built.
        if (statusText != null) {
            refreshStatus();
        }
    }

    // Static helper so other screens (SetupActivity) can show a one-line status.
    static boolean isSignedIn(android.content.Context ctx) {
        return GoLauncherState.hasGameSession(ctx);
    }

    enum HardwareTier {
        TIER_LOW,
        TIER_MID,
        TIER_HIGH
    }

    static HardwareTier detectHardwareTier() {
        String hardware = (android.os.Build.HARDWARE + " " + android.os.Build.BOARD + " " + android.os.Build.MODEL).toLowerCase(java.util.Locale.US);
        // High Tier: SD 888, 888+, 8 Gen 1/2/3/4/Elite, Dimensity 9000/9200/9300
        if (hardware.contains("sm8350") || hardware.contains("lahaina")
                || hardware.contains("sm8450") || hardware.contains("taro")
                || hardware.contains("sm8475")
                || hardware.contains("sm8550") || hardware.contains("kalama")
                || hardware.contains("sm8650") || hardware.contains("pineapple")
                || hardware.contains("sm8750") || hardware.contains("sun")
                || hardware.contains("mt6983") || hardware.contains("mt6985") || hardware.contains("mt6989")
                || hardware.contains("gen 2") || hardware.contains("gen 3") || hardware.contains("gen 4")
                || hardware.contains("888")) {
            return HardwareTier.TIER_HIGH;
        }

        // Mid Tier: SD 865, 870, 7+ Gen 2
        if (hardware.contains("sm8250") || hardware.contains("kona")
                || hardware.contains("sm7475")
                || hardware.contains("sm7550")
                || hardware.contains("865") || hardware.contains("870")
                || hardware.contains("mt6895") || hardware.contains("mt6893")) {
            return HardwareTier.TIER_MID;
        }

        int cores = Runtime.getRuntime().availableProcessors();
        if (cores >= 8) {
            return HardwareTier.TIER_MID;
        }

        return HardwareTier.TIER_LOW;
    }
}
