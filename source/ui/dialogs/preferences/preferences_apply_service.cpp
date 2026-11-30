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
#include "app/preferences/settings_rollback.h"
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

        using SettingsWriter = SettingsRollback<Settings>;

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

        void WriteRgbaToSettings(SettingsWriter& out, const RgbaBlendDefault& val, const OverlaySettingKeys& keys)
        {
            out.Int(keys.r, val.r);
            out.Int(keys.g, val.g);
            out.Int(keys.b, val.b);
            out.Int(keys.a, val.a);
            out.Int(keys.mode, std::clamp(val.blendMode, 0, 1));
        }

        void WriteDraftToSettings(SettingsWriter& out, const PreferenceDraft& draft)
        {
            // General
            out.Int(Config::WELCOME_DIALOG, draft.welcomeDialog);
            out.Int(Config::USE_UPDATER, draft.useUpdater);
            out.Int(Config::ONLY_ONE_INSTANCE, draft.onlyOneInstance);
            out.Int(Config::ALWAYS_MAKE_BACKUP, draft.alwaysMakeBackup);
            out.Int(Config::SHOW_LOAD_WARNINGS_DIALOG, draft.showLoadWarningsDialog);
            out.Int(Config::SHOW_MISSING_ITEMS_WARNING, draft.showMissingItemsWarning);
            out.Int(Config::UNDO_SIZE, draft.undoSize);
            out.Int(Config::UNDO_MEM_SIZE, draft.undoMemSize);
            out.Int(Config::MINIMAP_UPDATE_DELAY, draft.minimapUpdateDelay);
            out.Int(Config::COPY_POSITION_FORMAT, draft.copyPositionFormat);

            // Editor
            out.Int(Config::FLOOR_VISIBILITY_MODE, draft.floorVisibilityMode);
            out.Int(Config::TRANSPARENT_FLOORS_SHADE, draft.higherFloorShading);
            out.Int(Config::AUTO_ASSIGN_DOORID, draft.autoAssignDoorId);
            out.Int(Config::ERASER_LEAVE_UNIQUE, draft.eraserLeaveUnique);
            out.Int(Config::DOODAD_BRUSH_ERASE_LIKE, draft.doodadBrushEraseLike);
            out.Int(Config::HOUSE_BRUSH_REMOVE_ITEMS, draft.houseBrushRemoveItems);
            out.Int(Config::AUTO_CREATE_SPAWN, draft.autoCreateSpawn);
            out.Int(Config::WARN_FOR_DUPLICATE_ID, draft.warnDuplicateId);
            out.Int(Config::RAW_LIKE_SIMONE, draft.rawLikeSimone);
            out.Int(Config::GROUP_ACTIONS, draft.groupActions);
            out.Int(Config::MERGE_MOVE, draft.mergeMove);
            out.Int(Config::MERGE_PASTE, draft.mergePaste);
            out.Int(Config::BORDERIZE_DRAG, draft.borderizeDrag);
            out.Int(Config::BORDERIZE_PASTE, draft.borderizePaste);
            out.Int(Config::BORDERIZE_DRAG_THRESHOLD, draft.borderizeDragThreshold);

            // Graphics
            out.Int(Config::VSYNC_MODE, draft.vsyncMode);
            out.Int(Config::ANTI_ALIASING, draft.antiAliasing);
            out.Int(Config::HIDE_ITEMS_WHEN_ZOOMED, draft.hideItemsWhenZoomed);
            out.Int(Config::SHOW_FPS_COUNTER, draft.showFpsCounter);
            out.Int(Config::HARDWARE_PROFILE_MODE, draft.hardwareProfileMode);
            out.Int(Config::ICON_BACKGROUND, draft.iconBackground);

            out.Int(Config::CURSOR_SHOW_OUTLINE, draft.overlays.cursorShowOutline);
            out.Int(Config::ZONE_BORDERS_ENABLED, draft.overlays.zoneBordersEnabled);
            for (const OverlaySettingKeys& keys : kOverlaySettingKeys) {
                WriteRgbaToSettings(out, draft.overlays.*(keys.member), keys);
            }

            out.String(Config::SCREENSHOT_DIRECTORY, draft.screenshotDirectory);
            out.String(Config::SCREENSHOT_FORMAT, draft.screenshotFormat);

            // Interface
            out.Int(Config::SWITCH_MOUSEBUTTONS, draft.switchMouseButtons);
            out.Int(Config::DOUBLECLICK_PROPERTIES, draft.doubleClickProperties);
            out.Float(Config::SCROLL_SPEED, SliderToSpeedFloat(draft.scrollSpeedSlider, draft.invertScroll));
            out.Float(Config::ZOOM_SPEED, SliderToSpeedFloat(draft.zoomSpeedSlider, false));
            out.String(Config::PALETTE_DYNAMIC_STYLE, draft.paletteDynamicStyle);
            out.Int(Config::PALETTE_TILE_SIZE, draft.paletteTileSize);
            out.Int(Config::THEME, draft.theme);
            out.Int(Config::USE_LARGE_CONTAINER_ICONS, draft.largeContainerIcons);

            // Compatibility
            out.Int(Config::WAYPOINT_STORAGE_FORMAT, draft.waypointStorageFormat);
            out.Int(Config::SAVE_WITH_OTB_MAGIC_NUMBER, draft.saveWithOtbMagicNumber);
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
        draft.undoSize = g_settings.getInteger(Config::UNDO_SIZE);
        draft.undoMemSize = g_settings.getInteger(Config::UNDO_MEM_SIZE);
        draft.minimapUpdateDelay = g_settings.getInteger(Config::MINIMAP_UPDATE_DELAY);
        draft.copyPositionFormat = static_cast<int>(PositionFormatFromSetting(g_settings.getInteger(Config::COPY_POSITION_FORMAT)));

        draft.floorVisibilityMode = static_cast<int>(SanitizeFloorVisibilityMode(g_settings.getInteger(Config::FLOOR_VISIBILITY_MODE)));
        draft.higherFloorShading = g_settings.getInteger(Config::TRANSPARENT_FLOORS_SHADE);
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
        draft.borderizeDragThreshold = g_settings.getInteger(Config::BORDERIZE_DRAG_THRESHOLD);

        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(g_settings.getInteger(Config::VSYNC_MODE)));
        draft.antiAliasing = g_settings.getBoolean(Config::ANTI_ALIASING);
        draft.hideItemsWhenZoomed = g_settings.getBoolean(Config::HIDE_ITEMS_WHEN_ZOOMED);
        draft.showFpsCounter = g_settings.getBoolean(Config::SHOW_FPS_COUNTER);
        draft.hardwareProfileMode = g_settings.getInteger(Config::HARDWARE_PROFILE_MODE);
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
        draft.theme = g_settings.getInteger(Config::THEME);
        draft.largeContainerIcons = g_settings.getBoolean(Config::USE_LARGE_CONTAINER_ICONS);

        draft.waypointStorageFormat = g_settings.getInteger(Config::WAYPOINT_STORAGE_FORMAT);
        draft.saveWithOtbMagicNumber = g_settings.getBoolean(Config::SAVE_WITH_OTB_MAGIC_NUMBER);
        return SanitizeLoadedDraft(std::move(draft));
    }

    std::optional<PreferenceDraft> PreferencesApplyService::Apply(
        const PreferenceDraft& baseline, PreferenceDraft draft, const std::function<void()>& refreshThemedUi
    ) const
    {
        draft.vsyncMode = static_cast<int>(sanitizeVSyncMode(draft.vsyncMode));
        // The style and tile size exactly as Settings::save() stores them, so the returned
        // baseline matches the file and an unchanged Apply writes nothing new.
        NormalizePaletteForSave(draft, g_settings.getInteger(Config::PALETTE_TILE_SIZE));

        const PreferenceApplyEffects effects = ComputePreferenceApplyEffects(baseline, draft);

        // Every key the draft writes is restored when the file cannot be written.
        const bool saved = WriteAndSaveOrRollBack(
            g_settings, [&draft](SettingsWriter& out) { WriteDraftToSettings(out, draft); }, [] { return g_settings.save(); }
        );
        if (!saved) {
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
