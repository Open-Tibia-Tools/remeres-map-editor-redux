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

TEST_CASE("NormalizeScreenshotDirectory preserves whitespace-only paths", "[preferences]")
{
    REQUIRE(NormalizeScreenshotDirectory("").empty());
    REQUIRE(NormalizeScreenshotDirectory("   ") == "   ");
    REQUIRE(NormalizeScreenshotDirectory("/tmp/captures ") == "/tmp/captures ");
}

TEST_CASE("ComputePreferenceApplyEffects preserves pending effects across save failures and uses live memcached state", "[preferences]")
{
    const PreferenceDraft baseline = MakeDefaultPreferenceDraft();
    PreferenceDraft modified = baseline;
    modified.vsyncMode = 0;
    modified.showTilesetEditor = true;
    modified.floorVisibilityMode = 2;
    modified.useMemcachedSprites = false;

    // On initial failed save (m_persistedBaseline unchanged) and subsequent retry: effects stay pending.
    const auto effectsOnRetry = ComputePreferenceApplyEffects(baseline, modified, true);
    REQUIRE(effectsOnRetry.vsyncChanged);
    REQUIRE(effectsOnRetry.paletteRebuildNeeded);
    REQUIRE(effectsOnRetry.floorRefreshNeeded);
    REQUIRE(effectsOnRetry.memcachedRestartNotice);

    // Reopening Preferences after Apply (persisted queued=false, live still true):
    PreferenceDraft reopenedBaseline = modified;
    const auto reopenedUnchanged = ComputePreferenceApplyEffects(reopenedBaseline, reopenedBaseline, true);
    REQUIRE_FALSE(reopenedUnchanged.vsyncChanged);
    REQUIRE(reopenedUnchanged.memcachedRestartNotice);

    // Reverting queued sprite caching back to the live value clears Restart Required.
    PreferenceDraft revertedMemcached = reopenedBaseline;
    revertedMemcached.useMemcachedSprites = true;
    const auto afterRevert = ComputePreferenceApplyEffects(reopenedBaseline, revertedMemcached, true);
    REQUIRE_FALSE(afterRevert.memcachedRestartNotice);
}

TEST_CASE("QueuedBoolSettingState tracks Apply, reopen, unrelated save, and restart", "[preferences]")
{
    auto state = QueuedBoolSettingState::DefaultInit(true);
    REQUIRE(state.liveValue == true);
    REQUIRE(state.queuedToSave == true);
    REQUIRE_FALSE(state.NeedsRestartNotice(true));

    // User toggles sprite caching off and clicks Apply -> only queued value updates; restart notice triggers.
    state.StageForSave(false);
    REQUIRE(state.liveValue == true);
    REQUIRE(state.queuedToSave == false);
    REQUIRE(state.NeedsRestartNotice(state.queuedToSave));

    // Reopening Preferences loads persisted _TO_SAVE (false), and saving an unrelated setting keeps it false.
    const bool reloadedDraftValue = state.ValueForPersistence();
    REQUIRE_FALSE(reloadedDraftValue);
    state.StageForSave(reloadedDraftValue);
    REQUIRE_FALSE(state.ValueForPersistence());
    REQUIRE(state.liveValue == true);

    // After restart, persisted value becomes live.
    state.LoadFromPersisted(false);
    REQUIRE(state.liveValue == false);
    REQUIRE_FALSE(state.NeedsRestartNotice(false));
}
