// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "app/preferences/overlay_defaults.h"

namespace rme::app::preferences {

    /// Pure value representation of Preferences fields (never includes window layouts, hotkeys, or client registry).
    struct PreferenceDraft {
        // General
        bool welcomeDialog = true;
        bool useUpdater = true;
        bool onlyOneInstance = true;
        bool alwaysMakeBackup = false;
        bool showLoadWarningsDialog = true;
        bool showMissingItemsWarning = false;
        int undoSize = 10000;
        int undoMemSize = 1024;
        int minimapUpdateDelay = 333;
        int copyPositionFormat = 0;

        // Editor
        int floorVisibilityMode = 0;
        int higherFloorShading = 50;
        bool groupActions = true;
        bool houseBrushRemoveItems = false;
        bool autoAssignDoorId = true;
        bool doodadBrushEraseLike = false;
        bool eraserLeaveUnique = true;
        bool autoCreateSpawn = true;
        bool warnDuplicateId = true;
        bool rawLikeSimone = true;
        bool mergeMove = false;
        bool mergePaste = false;
        bool borderizeDrag = true;
        bool borderizePaste = true;
        int borderizeDragThreshold = 6000;

        // Graphics
        bool hideItemsWhenZoomed = true;
        bool antiAliasing = false;
        int iconBackground = 0;
        int vsyncMode = 1;
        bool showFpsCounter = false;
        int hardwareProfileMode = 0;
        std::string screenshotDirectory;
        std::string screenshotFormat = "png";
        OverlayDefaultsTable overlays = kOverlayDefaults;

        // Interface
        int theme = 0;
        std::string paletteDynamicStyle = "32x32 px";
        int paletteTileSize = 32;
        bool largeContainerIcons = true;
        bool switchMouseButtons = false;
        bool doubleClickProperties = true;
        bool invertScroll = false;
        int scrollSpeedSlider = 35; // 1..100 -> 0.1x..10.0x
        int zoomSpeedSlider = 14; // 1..100 -> 0.1x..10.0x

        // Compatibility
        int waypointStorageFormat = 0;
        bool saveWithOtbMagicNumber = false;
    };

    [[nodiscard]] int AlphaToOpacityPercent(int alpha) noexcept;
    [[nodiscard]] int OpacityPercentToAlpha(int opacityPercent) noexcept;
    /// Keeps the exact loaded alpha unless the user changed the (lossy) opacity percentage.
    [[nodiscard]] uint8_t ResolveOverlayAlpha(int opacityPercent, uint8_t loadedAlpha) noexcept;

    [[nodiscard]] int SpeedFloatToSlider(float speed, int minVal = 1, int maxVal = 100) noexcept;
    [[nodiscard]] float SliderToSpeedFloat(int sliderVal, bool inverted) noexcept;

    [[nodiscard]] std::string NormalizeScreenshotFormat(std::string_view raw);
    [[nodiscard]] std::string NormalizeScreenshotDirectory(std::string_view raw);

    [[nodiscard]] constexpr size_t ComputeUndoMemoryLimitBytes(int limitMb) noexcept
    {
        return limitMb > 0 ? static_cast<size_t>(limitMb) * size_t {1024} * size_t {1024} : 0u;
    }

    struct PreferenceApplyEffects {
        bool iconBgChanged = false;
        bool hardwareProfileChanged = false;
        bool themeChanged = false;
        bool paletteRebuildNeeded = false;
        bool floorRefreshNeeded = false;
        bool vsyncChanged = false;
    };

    [[nodiscard]] PreferenceApplyEffects
    ComputePreferenceApplyEffects(const PreferenceDraft& baseline, const PreferenceDraft& draft) noexcept;

    [[nodiscard]] int PaletteStyleSelectionIndex(std::string_view style) noexcept;
    [[nodiscard]] std::string PaletteStyleFromSelectionIndex(int index);
    /// Keeps the loaded style string (legacy aliases included) unless the user picked another entry.
    [[nodiscard]] std::string ResolvePaletteStyleSelection(int selection, std::string_view loadedStyle);
    [[nodiscard]] int TileSizeForPaletteStyle(std::string_view style, int currentTileSize) noexcept;
    [[nodiscard]] std::string ResolvePaletteStyleForPersistence(std::string_view currentStyle, int tileSize);

    /// Puts values read from config.toml into the ranges the dialog accepts (undo size,
    /// undo memory, minimap delay, floor shading, drag threshold, hardware profile, theme,
    /// waypoint format); everything else is kept.
    [[nodiscard]] PreferenceDraft SanitizeLoadedDraft(PreferenceDraft draft) noexcept;

    /// Sets the draft's palette tile size from its style (`storedTileSize` for list styles) and
    /// the style to what Settings::save() persists for that size.
    void NormalizePaletteForSave(PreferenceDraft& draft, int storedTileSize);

    [[nodiscard]] PreferenceDraft MakeDefaultPreferenceDraft();

} // namespace rme::app::preferences
