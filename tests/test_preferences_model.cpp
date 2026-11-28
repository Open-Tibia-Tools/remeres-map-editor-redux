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
    REQUIRE(defaults.undoSize == 400);
    REQUIRE(defaults.undoMemSize == 40);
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
    REQUIRE(defaults.borderizePasteThreshold == 10000);
    REQUIRE(defaults.searchResultsLimit == 100000);
    REQUIRE(defaults.minimapUpdateDelay == 333);
    REQUIRE(defaults.useOtbm4ForAllMaps == false);
    REQUIRE(defaults.saveWithOtbMagicNumber == false);
    REQUIRE(defaults.antiAliasing == false);
}
