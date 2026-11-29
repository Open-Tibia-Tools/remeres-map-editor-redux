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
}

TEST_CASE("PreferencesModel preserves listbox palette style across persistence", "[preferences]")
{
    REQUIRE(PaletteStyleSelectionIndex("32x32 px") == 0);
    REQUIRE(PaletteStyleSelectionIndex("64x64 px") == 1);
    REQUIRE(PaletteStyleSelectionIndex("128x128 px") == 2);
    REQUIRE(PaletteStyleSelectionIndex("listbox") == 3);
    REQUIRE(PaletteStyleSelectionIndex("List style") == 3);

    REQUIRE(PaletteStyleFromSelectionIndex(3) == "listbox");
    REQUIRE(TileSizeForPaletteStyle("64x64 px", 32) == 64);
    REQUIRE(TileSizeForPaletteStyle("listbox", 64) == 64);
    REQUIRE(TileSizeForPaletteStyle("List style", 64) == 64);

    REQUIRE(ResolvePaletteStyleForPersistence("listbox", 32) == "listbox");
    REQUIRE(ResolvePaletteStyleForPersistence("textlistbox", 64) == "textlistbox");
    REQUIRE(ResolvePaletteStyleForPersistence("List style", 32) == "List style");
    REQUIRE(ResolvePaletteStyleForPersistence("List style", 64) == "List style");
    REQUIRE(ResolvePaletteStyleForPersistence("List style", 128) == "List style");
    REQUIRE(ResolvePaletteStyleForPersistence("32x32 px", 128) == "128x128 px");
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

    const auto unchanged = ComputePreferenceApplyEffects(baseline, baseline);
    REQUIRE_FALSE(unchanged.vsyncChanged);
    REQUIRE_FALSE(unchanged.paletteRebuildNeeded);
    REQUIRE_FALSE(unchanged.floorRefreshNeeded);
}

TEST_CASE("ResolvePaletteStyleSelection keeps the loaded style while its entry stays selected", "[preferences]")
{
    REQUIRE(ResolvePaletteStyleSelection(3, "textlistbox") == "textlistbox");
    REQUIRE(ResolvePaletteStyleSelection(3, "List style") == "List style");
    REQUIRE(ResolvePaletteStyleSelection(0, "small icons") == "small icons");
    REQUIRE(ResolvePaletteStyleSelection(1, "small icons") == "64x64 px");
    REQUIRE(ResolvePaletteStyleSelection(3, "32x32 px") == "listbox");
    REQUIRE(ResolvePaletteStyleSelection(0, "128x128 px") == "32x32 px");
}

TEST_CASE("ResolveOverlayAlpha keeps the exact loaded alpha unless the percentage changed", "[preferences]")
{
    REQUIRE(ResolveOverlayAlpha(AlphaToOpacityPercent(122), 122) == 122);
    REQUIRE(ResolveOverlayAlpha(AlphaToOpacityPercent(89), 89) == 89);
    REQUIRE(ResolveOverlayAlpha(50, 255) == 128);
    REQUIRE(ResolveOverlayAlpha(0, 89) == 0);
    REQUIRE(ResolveOverlayAlpha(100, 250) == 255);
}
