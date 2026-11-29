// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_apply_service.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "app/main.h"
#include "app/settings.h"
#include "map/position_format.h"
#include "rendering/core/floor_visibility_mode.h"
#include "rendering/core/hardware_profile.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"
#include "ui/managers/vsync_policy.h"
#include "ui/theme.h"

namespace rme::ui::dialogs {

    using namespace rme::app::preferences;

    namespace {

        struct OverlaySettingKeys {
            Config::Key r;
            Config::Key g;
            Config::Key b;
            Config::Key a;
            Config::Key mode;
            RgbaBlendDefault OverlayDefaultsTable::* member;
        };

        constexpr std::array<OverlaySettingKeys, 9> kOverlaySettingKeys {{
            {Config::ZONE_BORDER_COLOR_R, Config::ZONE_BORDER_COLOR_G, Config::ZONE_BORDER_COLOR_B, Config::ZONE_BORDER_COLOR_A,
             Config::ZONE_BORDER_BLEND_MODE, &OverlayDefaultsTable::zoneBorder},
            {Config::ZONE_PZ_COLOR_R, Config::ZONE_PZ_COLOR_G, Config::ZONE_PZ_COLOR_B, Config::ZONE_PZ_COLOR_A, Config::ZONE_PZ_BLEND_MODE,
             &OverlayDefaultsTable::zonePz},
            {Config::ZONE_NOPVP_COLOR_R, Config::ZONE_NOPVP_COLOR_G, Config::ZONE_NOPVP_COLOR_B, Config::ZONE_NOPVP_COLOR_A,
             Config::ZONE_NOPVP_BLEND_MODE, &OverlayDefaultsTable::zoneNoPvp},
            {Config::ZONE_NOLOGOUT_COLOR_R, Config::ZONE_NOLOGOUT_COLOR_G, Config::ZONE_NOLOGOUT_COLOR_B, Config::ZONE_NOLOGOUT_COLOR_A,
             Config::ZONE_NOLOGOUT_BLEND_MODE, &OverlayDefaultsTable::zoneNoLogout},
            {Config::ZONE_PVP_COLOR_R, Config::ZONE_PVP_COLOR_G, Config::ZONE_PVP_COLOR_B, Config::ZONE_PVP_COLOR_A,
             Config::ZONE_PVP_BLEND_MODE, &OverlayDefaultsTable::zonePvp},
            {Config::ZONE_BLOCKING_COLOR_R, Config::ZONE_BLOCKING_COLOR_G, Config::ZONE_BLOCKING_COLOR_B, Config::ZONE_BLOCKING_COLOR_A,
             Config::ZONE_BLOCKING_BLEND_MODE, &OverlayDefaultsTable::zoneBlocking},
            {Config::ZONE_SPAWN_COLOR_R, Config::ZONE_SPAWN_COLOR_G, Config::ZONE_SPAWN_COLOR_B, Config::ZONE_SPAWN_COLOR_A,
             Config::ZONE_SPAWN_BLEND_MODE, &OverlayDefaultsTable::zoneSpawn},
            {Config::HOUSE_ACTIVE_COLOR_R, Config::HOUSE_ACTIVE_COLOR_G, Config::HOUSE_ACTIVE_COLOR_B, Config::HOUSE_ACTIVE_COLOR_A,
             Config::HOUSE_ACTIVE_BLEND_MODE, &OverlayDefaultsTable::houseActive},
            {Config::HOUSE_INACTIVE_COLOR_R, Config::HOUSE_INACTIVE_COLOR_G, Config::HOUSE_INACTIVE_COLOR_B, Config::HOUSE_INACTIVE_COLOR_A,
             Config::HOUSE_INACTIVE_BLEND_MODE, &OverlayDefaultsTable::houseInactive},
        }};

        constexpr std::array<Config::Key, 40> kSnapshotIntKeys {{
            Config::WELCOME_DIALOG,
            Config::USE_UPDATER,
            Config::ONLY_ONE_INSTANCE,
            Config::ALWAYS_MAKE_BACKUP,
            Config::SHOW_LOAD_WARNINGS_DIALOG,
            Config::SHOW_MISSING_ITEMS_WARNING,
            Config::UNDO_SIZE,
            Config::UNDO_MEM_SIZE,
            Config::MINIMAP_UPDATE_DELAY,
            Config::COPY_POSITION_FORMAT,
            Config::FLOOR_VISIBILITY_MODE,
            Config::TRANSPARENT_FLOORS_SHADE,
            Config::AUTO_ASSIGN_DOORID,
            Config::ERASER_LEAVE_UNIQUE,
            Config::DOODAD_BRUSH_ERASE_LIKE,
            Config::HOUSE_BRUSH_REMOVE_ITEMS,
            Config::AUTO_CREATE_SPAWN,
            Config::WARN_FOR_DUPLICATE_ID,
            Config::RAW_LIKE_SIMONE,
            Config::GROUP_ACTIONS,
            Config::MERGE_MOVE,
            Config::MERGE_PASTE,
            Config::BORDERIZE_DRAG,
            Config::BORDERIZE_PASTE,
            Config::BORDERIZE_DRAG_THRESHOLD,
            Config::VSYNC_MODE,
            Config::ANTI_ALIASING,
            Config::HIDE_ITEMS_WHEN_ZOOMED,
            Config::SHOW_FPS_COUNTER,
            Config::HARDWARE_PROFILE_MODE,
            Config::ICON_BACKGROUND,
            Config::CURSOR_SHOW_OUTLINE,
            Config::ZONE_BORDERS_ENABLED,
            Config::SWITCH_MOUSEBUTTONS,
            Config::DOUBLECLICK_PROPERTIES,
            Config::PALETTE_TILE_SIZE,
            Config::THEME,
            Config::USE_LARGE_CONTAINER_ICONS,
            Config::WAYPOINT_STORAGE_FORMAT,
            Config::SAVE_WITH_OTB_MAGIC_NUMBER,
        }};

        constexpr std::array<Config::Key, 2> kSnapshotFloatKeys {{
            Config::SCROLL_SPEED,
            Config::ZOOM_SPEED,
        }};

        constexpr std::array<Config::Key, 3> kSnapshotStringKeys {{
            Config::SCREENSHOT_DIRECTORY,
            Config::SCREENSHOT_FORMAT,
            Config::PALETTE_DYNAMIC_STYLE,
        }};

        struct RawSettingsSnapshot {
            std::vector<std::pair<Config::Key, int>> ints;
            std::vector<std::pair<Config::Key, float>> floats;
            std::vector<std::pair<Config::Key, std::string>> strings;
        };

        RgbaBlendDefault ReadRgbaFromSettings(const OverlaySettingKeys& keys)
        {
            return RgbaBlendDefault {
                .r = static_cast<uint8_t>(std::clamp(g_settings.getInteger(keys.r), 0, 255)),
                .g = static_cast<uint8_t>(std::clamp(g_settings.getInteger(keys.g), 0, 255)),
                .b = static_cast<uint8_t>(std::clamp(g_settings.getInteger(keys.b), 0, 255)),
                .a = static_cast<uint8_t>(std::clamp(g_settings.getInteger(keys.a), 0, 255)),
                .blendMode = std::clamp(g_settings.getInteger(keys.mode), 0, 1),
            };
        }

        void WriteRgbaToSettings(const RgbaBlendDefault& val, const OverlaySettingKeys& keys)
        {
            g_settings.setInteger(keys.r, val.r);
            g_settings.setInteger(keys.g, val.g);
            g_settings.setInteger(keys.b, val.b);
            g_settings.setInteger(keys.a, val.a);
            g_settings.setInteger(keys.mode, std::clamp(val.blendMode, 0, 1));
        }

        void WriteDraftToSettings(const PreferenceDraft& draft)
        {
            // General
            g_settings.setInteger(Config::WELCOME_DIALOG, draft.welcomeDialog);
            g_settings.setInteger(Config::USE_UPDATER, draft.useUpdater);
            g_settings.setInteger(Config::ONLY_ONE_INSTANCE, draft.onlyOneInstance);
            g_settings.setInteger(Config::ALWAYS_MAKE_BACKUP, draft.alwaysMakeBackup);
            g_settings.setInteger(Config::SHOW_LOAD_WARNINGS_DIALOG, draft.showLoadWarningsDialog);
            g_settings.setInteger(Config::SHOW_MISSING_ITEMS_WARNING, draft.showMissingItemsWarning);
            g_settings.setInteger(Config::UNDO_SIZE, draft.undoSize);
            g_settings.setInteger(Config::UNDO_MEM_SIZE, draft.undoMemSize);
            g_settings.setInteger(Config::MINIMAP_UPDATE_DELAY, draft.minimapUpdateDelay);
            g_settings.setInteger(Config::COPY_POSITION_FORMAT, draft.copyPositionFormat);

            // Editor
            g_settings.setInteger(Config::FLOOR_VISIBILITY_MODE, draft.floorVisibilityMode);
            g_settings.setInteger(Config::TRANSPARENT_FLOORS_SHADE, draft.higherFloorShading);
            g_settings.setInteger(Config::AUTO_ASSIGN_DOORID, draft.autoAssignDoorId);
            g_settings.setInteger(Config::ERASER_LEAVE_UNIQUE, draft.eraserLeaveUnique);
            g_settings.setInteger(Config::DOODAD_BRUSH_ERASE_LIKE, draft.doodadBrushEraseLike);
            g_settings.setInteger(Config::HOUSE_BRUSH_REMOVE_ITEMS, draft.houseBrushRemoveItems);
            g_settings.setInteger(Config::AUTO_CREATE_SPAWN, draft.autoCreateSpawn);
            g_settings.setInteger(Config::WARN_FOR_DUPLICATE_ID, draft.warnDuplicateId);
            g_settings.setInteger(Config::RAW_LIKE_SIMONE, draft.rawLikeSimone);
            g_settings.setInteger(Config::GROUP_ACTIONS, draft.groupActions);
            g_settings.setInteger(Config::MERGE_MOVE, draft.mergeMove);
            g_settings.setInteger(Config::MERGE_PASTE, draft.mergePaste);
            g_settings.setInteger(Config::BORDERIZE_DRAG, draft.borderizeDrag);
            g_settings.setInteger(Config::BORDERIZE_PASTE, draft.borderizePaste);
            g_settings.setInteger(Config::BORDERIZE_DRAG_THRESHOLD, draft.borderizeDragThreshold);

            // Graphics
            g_settings.setInteger(Config::VSYNC_MODE, draft.vsyncMode);
            g_settings.setInteger(Config::ANTI_ALIASING, draft.antiAliasing);
            g_settings.setInteger(Config::HIDE_ITEMS_WHEN_ZOOMED, draft.hideItemsWhenZoomed);
            g_settings.setInteger(Config::SHOW_FPS_COUNTER, draft.showFpsCounter);
            g_settings.setInteger(Config::HARDWARE_PROFILE_MODE, draft.hardwareProfileMode);
            g_settings.setInteger(Config::ICON_BACKGROUND, draft.iconBackground);

            g_settings.setInteger(Config::CURSOR_SHOW_OUTLINE, draft.overlays.cursorShowOutline);
            g_settings.setInteger(Config::ZONE_BORDERS_ENABLED, draft.overlays.zoneBordersEnabled);
            for (const OverlaySettingKeys& keys : kOverlaySettingKeys) {
                WriteRgbaToSettings(draft.overlays.*(keys.member), keys);
            }

            g_settings.setString(Config::SCREENSHOT_DIRECTORY, draft.screenshotDirectory);
            g_settings.setString(Config::SCREENSHOT_FORMAT, draft.screenshotFormat);

            // Interface
            g_settings.setInteger(Config::SWITCH_MOUSEBUTTONS, draft.switchMouseButtons);
            g_settings.setInteger(Config::DOUBLECLICK_PROPERTIES, draft.doubleClickProperties);
            g_settings.setFloat(Config::SCROLL_SPEED, SliderToSpeedFloat(draft.scrollSpeedSlider, draft.invertScroll));
            g_settings.setFloat(Config::ZOOM_SPEED, SliderToSpeedFloat(draft.zoomSpeedSlider, false));
            g_settings.setString(Config::PALETTE_DYNAMIC_STYLE, draft.paletteDynamicStyle);
            g_settings.setInteger(Config::PALETTE_TILE_SIZE, draft.paletteTileSize);
            g_settings.setInteger(Config::THEME, draft.theme);
            g_settings.setInteger(Config::USE_LARGE_CONTAINER_ICONS, draft.largeContainerIcons);

            // Compatibility
            g_settings.setInteger(Config::WAYPOINT_STORAGE_FORMAT, draft.waypointStorageFormat);
            g_settings.setInteger(Config::SAVE_WITH_OTB_MAGIC_NUMBER, draft.saveWithOtbMagicNumber);
        }

        RawSettingsSnapshot CaptureRawSettingsSnapshot()
        {
            RawSettingsSnapshot snapshot;
            snapshot.ints.reserve(kSnapshotIntKeys.size() + kOverlaySettingKeys.size() * 5);
            for (const Config::Key key : kSnapshotIntKeys) {
                snapshot.ints.emplace_back(key, g_settings.getInteger(key));
            }
            for (const OverlaySettingKeys& keys : kOverlaySettingKeys) {
                for (const Config::Key key : {keys.r, keys.g, keys.b, keys.a, keys.mode}) {
                    snapshot.ints.emplace_back(key, g_settings.getInteger(key));
                }
            }
            snapshot.floats.reserve(kSnapshotFloatKeys.size());
            for (const Config::Key key : kSnapshotFloatKeys) {
                snapshot.floats.emplace_back(key, g_settings.getFloat(key));
            }
            snapshot.strings.reserve(kSnapshotStringKeys.size());
            for (const Config::Key key : kSnapshotStringKeys) {
                snapshot.strings.emplace_back(key, g_settings.getString(key));
            }
            return snapshot;
        }

        void RestoreRawSettingsSnapshot(const RawSettingsSnapshot& snapshot)
        {
            for (const auto& [key, val] : snapshot.ints) {
                g_settings.setInteger(key, val);
            }
            for (const auto& [key, val] : snapshot.floats) {
                g_settings.setFloat(key, val);
            }
            for (const auto& [key, val] : snapshot.strings) {
                g_settings.setString(key, val);
            }
        }

    } // namespace

    PreferencesApplyService::PreferencesApplyService(wxWindow* popupParent) noexcept :
        m_popupParent(popupParent)
    {
    }

    PreferenceDraft PreferencesApplyService::LoadDraft() const
    {
        PreferenceDraft draft;
        draft.welcomeDialog = g_settings.getBoolean(Config::WELCOME_DIALOG);
        draft.useUpdater = g_settings.getBoolean(Config::USE_UPDATER);
        draft.onlyOneInstance = g_settings.getBoolean(Config::ONLY_ONE_INSTANCE);
        draft.alwaysMakeBackup = g_settings.getBoolean(Config::ALWAYS_MAKE_BACKUP);
        draft.showLoadWarningsDialog = g_settings.getBoolean(Config::SHOW_LOAD_WARNINGS_DIALOG);
        draft.showMissingItemsWarning = g_settings.getBoolean(Config::SHOW_MISSING_ITEMS_WARNING);
        draft.undoSize = std::clamp(g_settings.getInteger(Config::UNDO_SIZE), 10, 50000);
        draft.undoMemSize = std::clamp(g_settings.getInteger(Config::UNDO_MEM_SIZE), 5, 65536);
        draft.minimapUpdateDelay = std::clamp(g_settings.getInteger(Config::MINIMAP_UPDATE_DELAY), 50, 5000);
        draft.copyPositionFormat = static_cast<int>(PositionFormatFromSetting(g_settings.getInteger(Config::COPY_POSITION_FORMAT)));

        draft.floorVisibilityMode = static_cast<int>(SanitizeFloorVisibilityMode(g_settings.getInteger(Config::FLOOR_VISIBILITY_MODE)));
        draft.higherFloorShading = std::clamp(g_settings.getInteger(Config::TRANSPARENT_FLOORS_SHADE), 0, 100);
        draft.groupActions = g_settings.getBoolean(Config::GROUP_ACTIONS);
        draft.houseBrushRemoveItems = g_settings.getBoolean(Config::HOUSE_BRUSH_REMOVE_ITEMS);
        draft.autoAssignDoorId = g_settings.getBoolean(Config::AUTO_ASSIGN_DOORID);
        draft.doodadBrushEraseLike = g_settings.getBoolean(Config::DOODAD_BRUSH_ERASE_LIKE);
        draft.eraserLeaveUnique = g_settings.getBoolean(Config::ERASER_LEAVE_UNIQUE);
        draft.autoCreateSpawn = g_settings.getBoolean(Config::AUTO_CREATE_SPAWN);
        draft.warnDuplicateId = g_settings.getBoolean(Config::WARN_FOR_DUPLICATE_ID);
        draft.rawLikeSimone = g_settings.getBoolean(Config::RAW_LIKE_SIMONE);
        draft.mergeMove = g_settings.getBoolean(Config::MERGE_MOVE);
        draft.mergePaste = g_settings.getBoolean(Config::MERGE_PASTE);
        draft.borderizeDrag = g_settings.getBoolean(Config::BORDERIZE_DRAG);
        draft.borderizePaste = g_settings.getBoolean(Config::BORDERIZE_PASTE);
        draft.borderizeDragThreshold = std::clamp(g_settings.getInteger(Config::BORDERIZE_DRAG_THRESHOLD), 0, 1000000);

        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(g_settings.getInteger(Config::VSYNC_MODE)));
        draft.antiAliasing = g_settings.getBoolean(Config::ANTI_ALIASING);
        draft.hideItemsWhenZoomed = g_settings.getBoolean(Config::HIDE_ITEMS_WHEN_ZOOMED);
        draft.showFpsCounter = g_settings.getBoolean(Config::SHOW_FPS_COUNTER);
        draft.hardwareProfileMode = std::clamp(g_settings.getInteger(Config::HARDWARE_PROFILE_MODE), 0, 3);
        draft.iconBackground = g_settings.getInteger(Config::ICON_BACKGROUND);
        draft.screenshotDirectory = g_settings.getString(Config::SCREENSHOT_DIRECTORY);
        draft.screenshotFormat = NormalizeScreenshotFormat(g_settings.getString(Config::SCREENSHOT_FORMAT));

        draft.overlays.cursorShowOutline = g_settings.getBoolean(Config::CURSOR_SHOW_OUTLINE);
        draft.overlays.zoneBordersEnabled = g_settings.getBoolean(Config::ZONE_BORDERS_ENABLED);
        for (const OverlaySettingKeys& keys : kOverlaySettingKeys) {
            draft.overlays.*(keys.member) = ReadRgbaFromSettings(keys);
        }

        draft.switchMouseButtons = g_settings.getBoolean(Config::SWITCH_MOUSEBUTTONS);
        draft.doubleClickProperties = g_settings.getBoolean(Config::DOUBLECLICK_PROPERTIES);
        const float scrollSpd = g_settings.getFloat(Config::SCROLL_SPEED);
        draft.invertScroll = scrollSpd < 0.0f;
        draft.scrollSpeedSlider = SpeedFloatToSlider(scrollSpd, 1, 1000);
        draft.zoomSpeedSlider = SpeedFloatToSlider(g_settings.getFloat(Config::ZOOM_SPEED), 1, 1000);
        draft.paletteDynamicStyle = g_settings.getString(Config::PALETTE_DYNAMIC_STYLE);
        draft.paletteTileSize = g_settings.getInteger(Config::PALETTE_TILE_SIZE);
        draft.theme = std::clamp(g_settings.getInteger(Config::THEME), 0, 2);
        draft.largeContainerIcons = g_settings.getBoolean(Config::USE_LARGE_CONTAINER_ICONS);

        const int wp = g_settings.getInteger(Config::WAYPOINT_STORAGE_FORMAT);
        draft.waypointStorageFormat = (wp >= 0 && wp <= 2) ? wp : 0;
        draft.saveWithOtbMagicNumber = g_settings.getBoolean(Config::SAVE_WITH_OTB_MAGIC_NUMBER);
        return draft;
    }

    std::optional<PreferenceDraft> PreferencesApplyService::Apply(
        const PreferenceDraft& baseline, PreferenceDraft draft, const std::function<void()>& refreshThemedUi
    ) const
    {
        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(draft.vsyncMode));
        draft.paletteTileSize = TileSizeForPaletteStyle(draft.paletteDynamicStyle, g_settings.getInteger(Config::PALETTE_TILE_SIZE));

        const PreferenceApplyEffects effects = ComputePreferenceApplyEffects(baseline, draft);

        const RawSettingsSnapshot previousSettings = CaptureRawSettingsSnapshot();
        WriteDraftToSettings(draft);
        if (!g_settings.save()) {
            RestoreRawSettingsSnapshot(previousSettings);
            DialogUtil::PopupDialog(
                m_popupParent, "Save Error", "Failed to save preferences to config.toml. Check file write permissions.", wxOK | wxICON_ERROR
            );
            return std::nullopt;
        }

        if (effects.iconBgChanged) {
            g_gui.gfx.cleanSoftwareSprites();
        }
        if (effects.hardwareProfileChanged) {
            HardwareProfileManager::get().setProfileMode(static_cast<HardwareProfileMode>(draft.hardwareProfileMode));
        }
        if (effects.themeChanged) {
            Theme::setType(static_cast<Theme::Type>(draft.theme));
            refreshThemedUi();
        }

        if (effects.paletteRebuildNeeded) {
            g_gui.RebuildPalettes();
        }
        g_gui.RefreshView();
        if (effects.floorRefreshNeeded) {
            g_gui.UpdateMinimap(true);
            g_gui.UpdateMenubar();
        }

        if (effects.vsyncChanged) {
            ReapplyVSync();
        }
        return draft;
    }

    void PreferencesApplyService::ReapplyVSync() const
    {
        const auto vsyncSummary = g_gl_context.ReapplyVSyncToRegisteredCanvases();
        if (vsyncSummary.adaptive_fallback) {
            DialogUtil::PopupDialog(
                m_popupParent, "Adaptive VSync Unavailable",
                "Adaptive VSync is not supported by the active OpenGL driver. Standard VSync has been enabled for this session "
                "instead.",
                wxOK | wxICON_WARNING
            );
        } else if (vsyncSummary.apply_failed) {
            DialogUtil::PopupDialog(
                m_popupParent, "VSync Apply Failed",
                "The selected VSync mode could not be applied on the active OpenGL canvases. Rendering will continue using the driver "
                "default.",
                wxOK | wxICON_WARNING
            );
        }
    }

} // namespace rme::ui::dialogs
