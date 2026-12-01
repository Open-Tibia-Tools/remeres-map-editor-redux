// SPDX-License-Identifier: MIT
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "app/preferences/preferences_model.h"

using namespace rme::app::preferences;

TEST_CASE("PreferencesModel opacity and speed conversions", "[preferences]")
{
    REQUIRE(AlphaToOpacityPercent(0) == 0);
    REQUIRE(AlphaToOpacityPercent(128) == 50);
    REQUIRE(AlphaToOpacityPercent(255) == 100);

    REQUIRE(OpacityPercentToAlpha(0) == 0);
    REQUIRE(OpacityPercentToAlpha(50) == 128);
    REQUIRE(OpacityPercentToAlpha(100) == 255);

    REQUIRE(SpeedFloatToSlider(-3.5f) == 35);
    REQUIRE(SpeedFloatToSlider(1.4f) == 14);
    REQUIRE(SpeedFloatToSlider(15.0f, 1, 1000) == 150);
    REQUIRE(SpeedFloatToSlider(1000000000.0f, 1, 1000) == 1000);
    REQUIRE(SpeedFloatToSlider(-1000000000.0f, 1, 1000) == 1000);
    REQUIRE(SpeedFloatToSlider(std::numeric_limits<float>::infinity(), 1, 1000) == 1);
    REQUIRE(SpeedFloatToSlider(std::numeric_limits<float>::quiet_NaN(), 1, 1000) == 1);
    REQUIRE(SliderToSpeedFloat(35, false) == Catch::Approx(3.5f));
    REQUIRE(SliderToSpeedFloat(35, true) == Catch::Approx(-3.5f));
    REQUIRE(NormalizePaletteTooltipDelayMs(0) == 100);
    REQUIRE(NormalizePaletteTooltipDelayMs(500) == 500);
    REQUIRE(NormalizePaletteTooltipDelayMs(9000) == 5000);
}

TEST_CASE("PreferencesModel preserves palette presets and listbox style across persistence", "[preferences]")
{
    REQUIRE(IsSupportedPaletteTileSize(32));
    REQUIRE(IsSupportedPaletteTileSize(48));
    REQUIRE(IsSupportedPaletteTileSize(64));
    REQUIRE(IsSupportedPaletteTileSize(96));
    REQUIRE(IsSupportedPaletteTileSize(128));
    REQUIRE_FALSE(IsSupportedPaletteTileSize(40));
    REQUIRE(NormalizePaletteTileSize(48) == 48);
    REQUIRE(NormalizePaletteTileSize(96) == 96);
    REQUIRE(NormalizePaletteTileSize(10) == 32);

    REQUIRE(PaletteStyleSelectionIndex("32x32 px") == 0);
    REQUIRE(PaletteStyleSelectionIndex("48x48 px") == 1);
    REQUIRE(PaletteStyleSelectionIndex("64x64 px") == 2);
    REQUIRE(PaletteStyleSelectionIndex("96x96 px") == 3);
    REQUIRE(PaletteStyleSelectionIndex("128x128 px") == 4);
    REQUIRE(PaletteStyleSelectionIndex("listbox") == 5);
    REQUIRE(PaletteStyleSelectionIndex("List style") == 5);

    REQUIRE(PaletteStyleFromSelectionIndex(1) == "48x48 px");
    REQUIRE(PaletteStyleFromSelectionIndex(3) == "96x96 px");
    REQUIRE(PaletteStyleFromSelectionIndex(5) == "listbox");
    REQUIRE(TileSizeForPaletteStyle("48x48 px", 32) == 48);
    REQUIRE(TileSizeForPaletteStyle("64x64 px", 32) == 64);
    REQUIRE(TileSizeForPaletteStyle("96x96 px", 32) == 96);
    REQUIRE(TileSizeForPaletteStyle("listbox", 48) == 48);
    REQUIRE(TileSizeForPaletteStyle("List style", 96) == 96);

    REQUIRE(ResolvePaletteStyleForPersistence("listbox", 32) == "listbox");
    REQUIRE(ResolvePaletteStyleForPersistence("textlistbox", 64) == "textlistbox");
    REQUIRE(ResolvePaletteStyleForPersistence("List style", 48) == "List style");
    REQUIRE(ResolvePaletteStyleForPersistence("List style", 96) == "List style");
    REQUIRE(ResolvePaletteStyleForPersistence("32x32 px", 48) == "48x48 px");
    REQUIRE(ResolvePaletteStyleForPersistence("32x32 px", 96) == "96x96 px");
    REQUIRE(ResolvePaletteStyleForPersistence("32x32 px", 128) == "128x128 px");

    REQUIRE(NormalizeTooltipTileSize(24) == 24);
    REQUIRE(NormalizeTooltipTileSize(32) == 32);
    REQUIRE(NormalizeTooltipTileSize(48) == 48);
    REQUIRE(NormalizeTooltipTileSize(64) == 64);
    REQUIRE(NormalizeTooltipTileSize(96) == 96);
    REQUIRE(NormalizeTooltipTileSize(128) == 32);
    REQUIRE(TooltipTileSizeSelectionIndex(24) == 0);
    REQUIRE(TooltipTileSizeSelectionIndex(32) == 1);
    REQUIRE(TooltipTileSizeSelectionIndex(96) == 4);
    REQUIRE(TooltipTileSizeFromSelectionIndex(0) == 24);
    REQUIRE(TooltipTileSizeFromSelectionIndex(1) == 32);
    REQUIRE(TooltipTileSizeFromSelectionIndex(4) == 96);
}

TEST_CASE("PreferencesModel overlay defaults and preference draft defaults", "[preferences]")
{
    const auto defaults = MakeDefaultPreferenceDraft();
    REQUIRE(defaults.undoSize == 10000);
    REQUIRE(defaults.undoMemSize == 1024);
    REQUIRE(defaults.higherFloorShading == 50);
    REQUIRE(defaults.overlays.primaryCursor.g == 166);
    REQUIRE(defaults.overlays.cursorShowOutline == true);
    REQUIRE(defaults.overlays.zonePz.r == 20);
    REQUIRE(defaults.overlays.zoneSpawn.blendMode == 1);
    REQUIRE(defaults.overlays.houseActive.blendMode == 1);
    REQUIRE(defaults.paletteDynamicStyle == "32x32 px");
    REQUIRE(defaults.waypointStorageFormat == 0);
    REQUIRE(defaults.borderizeDrag == true);
    REQUIRE(defaults.borderizePaste == true);
    REQUIRE(defaults.borderizeDragThreshold == 6000);
    REQUIRE(defaults.minimapUpdateDelay == 333);
    REQUIRE(defaults.largeContainerIcons == true);
    REQUIRE(defaults.paletteTooltipEnabled == true);
    REQUIRE(defaults.paletteTooltipDelayMs == 500);
    REQUIRE(defaults.paletteTooltipTileSize == 32);
    REQUIRE(defaults.mapTooltipTileSize == 32);
    REQUIRE(defaults.uiSpriteFiltering == 0);
    REQUIRE(defaults.autoCreateSpawn == true);
    REQUIRE(defaults.saveWithOtbMagicNumber == false);
    REQUIRE(defaults.antiAliasing == false);
}

TEST_CASE("NormalizeScreenshotDirectory preserves whitespace-only paths", "[preferences]")
{
    REQUIRE(NormalizeScreenshotDirectory("").empty());
    REQUIRE(NormalizeScreenshotDirectory("   ") == "   ");
    REQUIRE(NormalizeScreenshotDirectory("/tmp/captures ") == "/tmp/captures ");
}

TEST_CASE("ComputeUndoMemoryLimitBytes avoids 32-bit overflow above 2047 MB", "[preferences]")
{
    REQUIRE(ComputeUndoMemoryLimitBytes(0) == 0u);
    REQUIRE(ComputeUndoMemoryLimitBytes(-10) == 0u);
    REQUIRE(ComputeUndoMemoryLimitBytes(1024) == size_t {1024} * size_t {1024} * size_t {1024});
    REQUIRE(ComputeUndoMemoryLimitBytes(4096) == size_t {4096} * size_t {1024} * size_t {1024});
    REQUIRE(ComputeUndoMemoryLimitBytes(65536) == size_t {65536} * size_t {1024} * size_t {1024});
}

TEST_CASE("ComputePreferenceApplyEffects tracks dirty fields accurately", "[preferences]")
{
    const PreferenceDraft baseline = MakeDefaultPreferenceDraft();
    PreferenceDraft modified = baseline;
    modified.vsyncMode = 0;
    modified.paletteDynamicStyle = "64x64 px";
    modified.floorVisibilityMode = 2;

    const auto effects = ComputePreferenceApplyEffects(baseline, modified);
    REQUIRE(effects.vsyncChanged);
    REQUIRE(effects.paletteRebuildNeeded);
    REQUIRE(effects.floorRefreshNeeded);
    REQUIRE_FALSE(effects.iconBgChanged);
    REQUIRE_FALSE(effects.hardwareProfileChanged);
    REQUIRE_FALSE(effects.themeChanged);

    PreferenceDraft containerToggle = baseline;
    containerToggle.largeContainerIcons = !baseline.largeContainerIcons;
    const auto containerEffects = ComputePreferenceApplyEffects(baseline, containerToggle);
    REQUIRE(containerEffects.paletteRebuildNeeded);

    PreferenceDraft filteringToggle = baseline;
    filteringToggle.uiSpriteFiltering = 1;
    const auto filteringEffects = ComputePreferenceApplyEffects(baseline, filteringToggle);
    REQUIRE(filteringEffects.uiSpriteFilteringChanged);
    REQUIRE_FALSE(filteringEffects.paletteRebuildNeeded);

    REQUIRE(NormalizeUiSpriteFiltering(0) == 0);
    REQUIRE(NormalizeUiSpriteFiltering(1) == 1);
    REQUIRE(NormalizeUiSpriteFiltering(42) == 0);

    const auto unchanged = ComputePreferenceApplyEffects(baseline, baseline);
    REQUIRE_FALSE(unchanged.vsyncChanged);
    REQUIRE_FALSE(unchanged.paletteRebuildNeeded);
    REQUIRE_FALSE(unchanged.floorRefreshNeeded);
    REQUIRE_FALSE(unchanged.uiSpriteFilteringChanged);
}
