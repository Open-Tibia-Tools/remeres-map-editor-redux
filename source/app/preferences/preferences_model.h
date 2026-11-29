// SPDX-License-Identifier: MIT
#pragma once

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
        bool showTilesetEditor = false;
        bool showLoadWarningsDialog = true;
        bool showMissingItemsWarning = false;
        int undoSize = 400;
        int undoMemSize = 40;
        int workerThreads = 1;
        int replaceSize = 500;
        int searchResultsLimit = 100000;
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
        bool autoCreateSpawn = false;
        bool warnDuplicateId = true;
        bool rawLikeSimone = true;
        bool mergeMove = false;
        bool mergePaste = false;
        bool borderizeDrag = true;
        bool borderizePaste = true;
        int borderizeDragThreshold = 6000;
        int borderizePasteThreshold = 10000;

        // Graphics
        bool hideItemsWhenZoomed = true;
        bool antiAliasing = false;
        bool useGuiSelectionShadow = false;
        int iconBackground = 0;
        bool useMemcachedSprites = true;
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
        bool largeTerrainToolbar = true;
        bool largeCollectionToolbar = true;
        bool largeDoodadSizebar = true;
        bool largeItemSizebar = true;
        bool largeHouseSizebar = true;
        bool largeRawSizebar = true;
        bool largeContainerIcons = true;
        bool largeChooseItemIcons = true;
        bool switchMouseButtons = false;
        bool doubleClickProperties = true;
        bool invertScroll = false;
        int scrollSpeedSlider = 35; // 1..100 -> 0.1x..10.0x
        int zoomSpeedSlider = 14; // 1..100 -> 0.1x..10.0x

        // Compatibility
        int waypointStorageFormat = 0;
        bool useOtbm4ForAllMaps = false;
        bool saveWithOtbMagicNumber = false;
    };

    [[nodiscard]] int AlphaToOpacityPercent(int alpha) noexcept;
    [[nodiscard]] int OpacityPercentToAlpha(int opacityPercent) noexcept;

    [[nodiscard]] int SpeedFloatToSlider(float speed, int minVal = 1, int maxVal = 100) noexcept;
    [[nodiscard]] float SliderToSpeedFloat(int sliderVal, bool inverted) noexcept;

    [[nodiscard]] std::string NormalizeScreenshotFormat(std::string_view raw);
    [[nodiscard]] std::string NormalizeScreenshotDirectory(std::string_view raw);

    struct PreferenceApplyEffects {
        bool iconBgChanged = false;
        bool hardwareProfileChanged = false;
        bool themeChanged = false;
        bool paletteRebuildNeeded = false;
        bool floorRefreshNeeded = false;
        bool vsyncChanged = false;
        bool memcachedRestartNotice = false;
    };

    /// Pure state model mirroring IntToSave queued persistence across restarts.
    struct QueuedBoolSettingState {
        bool liveValue = true;
        bool queuedToSave = true;

        [[nodiscard]] static QueuedBoolSettingState DefaultInit(bool defaultValue) noexcept
        {
            return QueuedBoolSettingState {.liveValue = defaultValue, .queuedToSave = defaultValue};
        }

        void LoadFromPersisted(bool persistedValue) noexcept
        {
            liveValue = persistedValue;
            queuedToSave = persistedValue;
        }

        void StageForSave(bool newValue) noexcept
        {
            queuedToSave = newValue;
        }

        [[nodiscard]] bool ValueForPersistence() const noexcept
        {
            return queuedToSave;
        }

        [[nodiscard]] bool NeedsRestartNotice(bool candidateValue) const noexcept
        {
            return liveValue != candidateValue;
        }
    };

    [[nodiscard]] PreferenceApplyEffects
    ComputePreferenceApplyEffects(const PreferenceDraft& baseline, const PreferenceDraft& draft, bool liveUseMemcachedSprites) noexcept;

    [[nodiscard]] int PaletteStyleSelectionIndex(std::string_view style) noexcept;
    [[nodiscard]] std::string PaletteStyleFromSelectionIndex(int index);
    [[nodiscard]] int TileSizeForPaletteStyle(std::string_view style, int currentTileSize) noexcept;
    [[nodiscard]] std::string ResolvePaletteStyleForPersistence(std::string_view currentStyle, int tileSize);

    [[nodiscard]] PreferenceDraft MakeDefaultPreferenceDraft();

} // namespace rme::app::preferences
