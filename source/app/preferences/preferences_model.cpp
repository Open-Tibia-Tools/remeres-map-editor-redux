// SPDX-License-Identifier: MIT
#include "app/preferences/preferences_model.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace rme::app::preferences {

    int AlphaToOpacityPercent(int alpha) noexcept
    {
        const int clamped = std::clamp(alpha, 0, 255);
        return std::clamp(static_cast<int>(std::round((static_cast<double>(clamped) * 100.0) / 255.0)), 0, 100);
    }

    int OpacityPercentToAlpha(int opacityPercent) noexcept
    {
        const int clamped = std::clamp(opacityPercent, 0, 100);
        return std::clamp(static_cast<int>(std::round((static_cast<double>(clamped) * 255.0) / 100.0)), 0, 255);
    }

    int SpeedFloatToSlider(float speed, int minVal, int maxVal) noexcept
    {
        const int hi = std::max(minVal, maxVal);
        if (!std::isfinite(speed)) {
            return minVal;
        }
        const double scaled = std::round(static_cast<double>(std::abs(speed)) * 10.0);
        const double clamped = std::clamp(scaled, static_cast<double>(minVal), static_cast<double>(hi));
        return static_cast<int>(clamped);
    }

    float SliderToSpeedFloat(int sliderVal, bool inverted) noexcept
    {
        const float sign = inverted ? -1.0f : 1.0f;
        return sign * (static_cast<float>(sliderVal) / 10.0f);
    }

    std::string NormalizeScreenshotFormat(std::string_view raw)
    {
        std::string lower(raw);
        for (char& ch : lower) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        if (lower == "jpg" || lower == "jpeg") {
            return "jpg";
        }
        if (lower == "tga") {
            return "tga";
        }
        if (lower == "bmp") {
            return "bmp";
        }
        return "png";
    }

    std::string NormalizeScreenshotDirectory(std::string_view raw)
    {
        return raw.empty() ? std::string() : std::string(raw);
    }

    PreferenceApplyEffects
    ComputePreferenceApplyEffects(const PreferenceDraft& baseline, const PreferenceDraft& draft, bool liveUseMemcachedSprites) noexcept
    {
        PreferenceApplyEffects effects;
        effects.iconBgChanged = (baseline.iconBackground != draft.iconBackground);
        effects.hardwareProfileChanged = (baseline.hardwareProfileMode != draft.hardwareProfileMode);
        effects.themeChanged = (baseline.theme != draft.theme);
        const bool iconDensityChanged = (baseline.largeTerrainToolbar != draft.largeTerrainToolbar)
            || (baseline.largeCollectionToolbar != draft.largeCollectionToolbar)
            || (baseline.largeDoodadSizebar != draft.largeDoodadSizebar) || (baseline.largeItemSizebar != draft.largeItemSizebar)
            || (baseline.largeHouseSizebar != draft.largeHouseSizebar) || (baseline.largeRawSizebar != draft.largeRawSizebar)
            || (baseline.largeContainerIcons != draft.largeContainerIcons) || (baseline.largeChooseItemIcons != draft.largeChooseItemIcons);
        effects.paletteRebuildNeeded = effects.themeChanged || iconDensityChanged || (baseline.showTilesetEditor != draft.showTilesetEditor)
            || (baseline.paletteDynamicStyle != draft.paletteDynamicStyle);
        effects.floorRefreshNeeded
            = (baseline.floorVisibilityMode != draft.floorVisibilityMode) || (baseline.higherFloorShading != draft.higherFloorShading);
        effects.vsyncChanged = (baseline.vsyncMode != draft.vsyncMode);
        effects.memcachedRestartNotice = (liveUseMemcachedSprites != draft.useMemcachedSprites);
        return effects;
    }

    int PaletteStyleSelectionIndex(std::string_view style) noexcept
    {
        if (style == "64x64 px") {
            return 1;
        }
        if (style == "128x128 px") {
            return 2;
        }
        if (style == "listbox" || style == "textlistbox" || style == "List style") {
            return 3;
        }
        return 0;
    }

    std::string PaletteStyleFromSelectionIndex(int index)
    {
        switch (index) {
            case 1:
                return "64x64 px";
            case 2:
                return "128x128 px";
            case 3:
                return "listbox";
            case 0:
            default:
                return "32x32 px";
        }
    }

    int TileSizeForPaletteStyle(std::string_view style, int currentTileSize) noexcept
    {
        if (style == "64x64 px") {
            return 64;
        }
        if (style == "128x128 px") {
            return 128;
        }
        if (style == "32x32 px" || style == "small icons" || style == "large icons") {
            return 32;
        }
        if (style == "listbox" || style == "textlistbox" || style == "List style") {
            return (currentTileSize == 32 || currentTileSize == 64 || currentTileSize == 128) ? currentTileSize : 32;
        }
        return 32;
    }

    std::string ResolvePaletteStyleForPersistence(std::string_view currentStyle, int tileSize)
    {
        if (currentStyle == "listbox" || currentStyle == "textlistbox" || currentStyle == "List style") {
            return std::string(currentStyle);
        }
        if (tileSize == 32 || tileSize == 64 || tileSize == 128) {
            return std::to_string(tileSize) + "x" + std::to_string(tileSize) + " px";
        }
        return "32x32 px";
    }

    PreferenceDraft MakeDefaultPreferenceDraft()
    {
        return PreferenceDraft {};
    }

} // namespace rme::app::preferences
