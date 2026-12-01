// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <array>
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
        bool paletteTooltipEnabled = true;
        int paletteTooltipDelayMs = 500;
        int paletteTooltipTileSize = 32;
        int mapTooltipTileSize = 32;
        int uiSpriteFiltering = 0; // 0 = Nearest (Crisp), 1 = Smooth (Linear)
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

    [[nodiscard]] int SpeedFloatToSlider(float speed, int minVal = 1, int maxVal = 100) noexcept;
    [[nodiscard]] float SliderToSpeedFloat(int sliderVal, bool inverted) noexcept;
    [[nodiscard]] int NormalizePaletteTooltipDelayMs(int ms) noexcept;

    [[nodiscard]] constexpr int NormalizeUiSpriteFiltering(int value) noexcept
    {
        return value == 1 ? 1 : 0;
    }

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
        bool uiSpriteFilteringChanged = false;
    };

    [[nodiscard]] PreferenceApplyEffects
    ComputePreferenceApplyEffects(const PreferenceDraft& baseline, const PreferenceDraft& draft) noexcept;

    inline constexpr std::array<int, 5> kPaletteTileSizes { 32, 48, 64, 96, 128 };
    inline constexpr std::array<int, 5> kTooltipTileSizes { 24, 32, 48, 64, 96 };

    [[nodiscard]] constexpr bool IsSupportedPaletteTileSize(int size) noexcept
    {
        return std::ranges::find(kPaletteTileSizes, size) != kPaletteTileSizes.end();
    }

    [[nodiscard]] constexpr int NormalizePaletteTileSize(int size) noexcept
    {
        return IsSupportedPaletteTileSize(size) ? size : 32;
    }

    [[nodiscard]] constexpr bool IsSupportedTooltipTileSize(int size) noexcept
    {
        return std::ranges::find(kTooltipTileSizes, size) != kTooltipTileSizes.end();
    }

    [[nodiscard]] constexpr int NormalizeTooltipTileSize(int size) noexcept
    {
        return IsSupportedTooltipTileSize(size) ? size : 32;
    }

    [[nodiscard]] std::string FormatPaletteStyle(int tileSize);
    [[nodiscard]] int PaletteStyleSelectionIndex(std::string_view style) noexcept;
    [[nodiscard]] std::string PaletteStyleFromSelectionIndex(int index);
    [[nodiscard]] int TileSizeForPaletteStyle(std::string_view style, int currentTileSize) noexcept;
    [[nodiscard]] std::string ResolvePaletteStyleForPersistence(std::string_view currentStyle, int tileSize);

    [[nodiscard]] int TooltipTileSizeSelectionIndex(int size) noexcept;
    [[nodiscard]] int TooltipTileSizeFromSelectionIndex(int index) noexcept;

    [[nodiscard]] PreferenceDraft MakeDefaultPreferenceDraft();

} // namespace rme::app::preferences
