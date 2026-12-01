// SPDX-License-Identifier: MIT
#include "app/preferences/preferences_model.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <format>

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

    int NormalizePaletteTooltipDelayMs(int ms) noexcept
    {
        return std::clamp(ms, 100, 5000);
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

    PreferenceApplyEffects ComputePreferenceApplyEffects(const PreferenceDraft& baseline, const PreferenceDraft& draft) noexcept
    {
        PreferenceApplyEffects effects;
        effects.iconBgChanged = (baseline.iconBackground != draft.iconBackground);
        effects.hardwareProfileChanged = (baseline.hardwareProfileMode != draft.hardwareProfileMode);
        effects.themeChanged = (baseline.theme != draft.theme);
        const bool iconDensityChanged = (baseline.largeContainerIcons != draft.largeContainerIcons);
        effects.paletteRebuildNeeded
            = effects.themeChanged || iconDensityChanged || (baseline.paletteDynamicStyle != draft.paletteDynamicStyle);
        effects.floorRefreshNeeded
            = (baseline.floorVisibilityMode != draft.floorVisibilityMode) || (baseline.higherFloorShading != draft.higherFloorShading);
        effects.vsyncChanged = (baseline.vsyncMode != draft.vsyncMode);
        effects.uiSpriteFilteringChanged
            = (NormalizeUiSpriteFiltering(baseline.uiSpriteFiltering) != NormalizeUiSpriteFiltering(draft.uiSpriteFiltering));
        return effects;
    }

    namespace {

        [[nodiscard]] bool IsListPaletteStyle(std::string_view style) noexcept
        {
            return style == "listbox" || style == "textlistbox" || style == "List style";
        }

        // Parses "<N>x<N> px" when <N> is a supported palette preset; returns 0 otherwise.
        [[nodiscard]] int ParseGridStyleTileSize(std::string_view style) noexcept
        {
            if (style == "small icons" || style == "large icons") {
                return 32;
            }
            const size_t xPos = style.find('x');
            if (xPos == std::string_view::npos || xPos == 0) {
                return 0;
            }
            int first = 0;
            const auto [ptr1, ec1] = std::from_chars(style.data(), style.data() + xPos, first);
            if (ec1 != std::errc() || ptr1 != style.data() + xPos || !IsSupportedPaletteTileSize(first)) {
                return 0;
            }
            const std::string_view suffix = style.substr(xPos + 1);
            const size_t pxPos = suffix.find(" px");
            if (pxPos == std::string_view::npos || pxPos + 3 != suffix.size()) {
                return 0;
            }
            int second = 0;
            const auto [ptr2, ec2] = std::from_chars(suffix.data(), suffix.data() + pxPos, second);
            if (ec2 != std::errc() || ptr2 != suffix.data() + pxPos || second != first) {
                return 0;
            }
            return first;
        }

    } // namespace

    std::string FormatPaletteStyle(int tileSize)
    {
        const int normalized = NormalizePaletteTileSize(tileSize);
        return std::format("{}x{} px", normalized, normalized);
    }

    int PaletteStyleSelectionIndex(std::string_view style) noexcept
    {
        if (IsListPaletteStyle(style)) {
            return static_cast<int>(kPaletteTileSizes.size());
        }
        const int parsed = ParseGridStyleTileSize(style);
        for (size_t i = 0; i < kPaletteTileSizes.size(); ++i) {
            if (kPaletteTileSizes[i] == parsed) {
                return static_cast<int>(i);
            }
        }
        return 0;
    }

    std::string PaletteStyleFromSelectionIndex(int index)
    {
        if (index == static_cast<int>(kPaletteTileSizes.size())) {
            return "listbox";
        }
        if (index >= 0 && index < static_cast<int>(kPaletteTileSizes.size())) {
            return FormatPaletteStyle(kPaletteTileSizes[static_cast<size_t>(index)]);
        }
        return FormatPaletteStyle(32);
    }

    int TileSizeForPaletteStyle(std::string_view style, int currentTileSize) noexcept
    {
        if (IsListPaletteStyle(style)) {
            return NormalizePaletteTileSize(currentTileSize);
        }
        const int parsed = ParseGridStyleTileSize(style);
        return parsed > 0 ? parsed : 32;
    }

    std::string ResolvePaletteStyleForPersistence(std::string_view currentStyle, int tileSize)
    {
        if (IsListPaletteStyle(currentStyle)) {
            return std::string(currentStyle);
        }
        return FormatPaletteStyle(tileSize);
    }

    int TooltipTileSizeSelectionIndex(int size) noexcept
    {
        const int normalized = NormalizeTooltipTileSize(size);
        for (size_t i = 0; i < kTooltipTileSizes.size(); ++i) {
            if (kTooltipTileSizes[i] == normalized) {
                return static_cast<int>(i);
            }
        }
        return 1; // 32 px
    }

    int TooltipTileSizeFromSelectionIndex(int index) noexcept
    {
        if (index >= 0 && index < static_cast<int>(kTooltipTileSizes.size())) {
            return kTooltipTileSizes[static_cast<size_t>(index)];
        }
        return 32;
    }

    PreferenceDraft MakeDefaultPreferenceDraft()
    {
        return PreferenceDraft {};
    }

} // namespace rme::app::preferences
