// SPDX-License-Identifier: MIT
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "app/preferences/preferences_model.h"
#include "app/preferences/settings_rollback.h"

#include <map>
#include <string>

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
    // 127 shows as 50 %, and 50 % alone converts back to 128: only the kept alpha gives 127.
    REQUIRE(AlphaToOpacityPercent(127) == 50);
    REQUIRE(OpacityPercentToAlpha(50) == 128);
    REQUIRE(ResolveOverlayAlpha(AlphaToOpacityPercent(127), 127) == 127);
    REQUIRE(ResolveOverlayAlpha(50, 255) == 128);
    REQUIRE(ResolveOverlayAlpha(0, 89) == 0);
    REQUIRE(ResolveOverlayAlpha(100, 250) == 255);
}

TEST_CASE("SanitizeLoadedDraft keeps loaded values inside the dialog ranges", "[preferences]")
{
    PreferenceDraft low;
    low.undoSize = 0;
    low.undoMemSize = 1;
    low.minimapUpdateDelay = 0;
    low.higherFloorShading = -5;
    low.borderizeDragThreshold = -1;
    low.hardwareProfileMode = -1;
    low.theme = -3;
    low.waypointStorageFormat = -1;
    const PreferenceDraft lowOut = SanitizeLoadedDraft(low);
    REQUIRE(lowOut.undoSize == 10);
    REQUIRE(lowOut.undoMemSize == 5);
    REQUIRE(lowOut.minimapUpdateDelay == 50);
    REQUIRE(lowOut.higherFloorShading == 0);
    REQUIRE(lowOut.borderizeDragThreshold == 0);
    REQUIRE(lowOut.hardwareProfileMode == 0);
    REQUIRE(lowOut.theme == 0);
    REQUIRE(lowOut.waypointStorageFormat == 0);

    PreferenceDraft high;
    high.undoSize = 60000;
    high.undoMemSize = 70000;
    high.minimapUpdateDelay = 9000;
    high.higherFloorShading = 101;
    high.borderizeDragThreshold = 2000000;
    high.hardwareProfileMode = 4;
    high.theme = 3;
    high.waypointStorageFormat = 3;
    const PreferenceDraft highOut = SanitizeLoadedDraft(high);
    REQUIRE(highOut.undoSize == 50000);
    REQUIRE(highOut.undoMemSize == 65536);
    REQUIRE(highOut.minimapUpdateDelay == 5000);
    REQUIRE(highOut.higherFloorShading == 100);
    REQUIRE(highOut.borderizeDragThreshold == 1000000);
    REQUIRE(highOut.hardwareProfileMode == 3);
    REQUIRE(highOut.theme == 2);
    // An unknown waypoint format falls back to the first one instead of the nearest.
    REQUIRE(highOut.waypointStorageFormat == 0);

    PreferenceDraft valid;
    valid.undoSize = 500;
    valid.theme = 2;
    valid.waypointStorageFormat = 2;
    valid.screenshotDirectory = "shots";
    const PreferenceDraft validOut = SanitizeLoadedDraft(valid);
    REQUIRE(validOut.undoSize == 500);
    REQUIRE(validOut.theme == 2);
    REQUIRE(validOut.waypointStorageFormat == 2);
    REQUIRE(validOut.screenshotDirectory == "shots");
}

// CodeRabbit on #1182: a legacy "custom" style was saved as "32x32 px" but Apply returned
// "custom", so the baseline never matched the file and every Apply wrote the style again.
TEST_CASE("NormalizePaletteForSave gives the style Settings::save() persists", "[preferences]")
{
    PreferenceDraft draft;
    draft.paletteDynamicStyle = "custom";
    NormalizePaletteForSave(draft, 32);
    REQUIRE(draft.paletteTileSize == 32);
    REQUIRE(draft.paletteDynamicStyle == "32x32 px");

    draft.paletteDynamicStyle = "small icons";
    NormalizePaletteForSave(draft, 64);
    REQUIRE(draft.paletteDynamicStyle == "32x32 px");

    draft.paletteDynamicStyle = "64x64 px";
    NormalizePaletteForSave(draft, 32);
    REQUIRE(draft.paletteTileSize == 64);
    REQUIRE(draft.paletteDynamicStyle == "64x64 px");

    // List styles keep their alias and the stored grid size.
    draft.paletteDynamicStyle = "textlistbox";
    NormalizePaletteForSave(draft, 128);
    REQUIRE(draft.paletteTileSize == 128);
    REQUIRE(draft.paletteDynamicStyle == "textlistbox");

    // Normalising twice changes nothing more.
    PreferenceDraft again = draft;
    NormalizePaletteForSave(again, 128);
    REQUIRE(again.paletteDynamicStyle == draft.paletteDynamicStyle);
    REQUIRE(again.paletteTileSize == draft.paletteTileSize);
}

namespace {
    struct FakeSettingsStore {
        std::map<uint32_t, int> ints;
        std::map<uint32_t, float> floats;
        std::map<uint32_t, std::string> strings;

        int getInteger(uint32_t key) const { return ints.contains(key) ? ints.at(key) : 0; }
        void setInteger(uint32_t key, int value) { ints[key] = value; }
        float getFloat(uint32_t key) const { return floats.contains(key) ? floats.at(key) : 0.0f; }
        void setFloat(uint32_t key, float value) { floats[key] = value; }
        std::string getString(uint32_t key) const { return strings.contains(key) ? strings.at(key) : std::string {}; }
        void setString(uint32_t key, std::string value) { strings[key] = std::move(value); }
    };
}

TEST_CASE("A failed save restores every key the draft wrote", "[preferences]")
{
    FakeSettingsStore store;
    store.ints = {{1, 10}, {2, 20}, {3, 30}};
    store.floats = {{4, 1.5f}};
    store.strings = {{5, "png"}};
    const FakeSettingsStore before = store;

    const bool saved = WriteAndSaveOrRollBack(
        store,
        [](SettingsRollback<FakeSettingsStore>& out) {
            out.Int(1, 11);
            out.Int(1, 12); // written twice: the value before the first write comes back
            out.Int(2, 21);
            out.Float(4, 2.5f);
            out.String(5, "jpg");
            REQUIRE(out.WrittenKeys() == 4);
        },
        [] { return false; }
    );
    REQUIRE_FALSE(saved);
    REQUIRE(store.ints == before.ints);
    REQUIRE(store.floats == before.floats);
    REQUIRE(store.strings == before.strings);
}

TEST_CASE("A successful save keeps the written values", "[preferences]")
{
    FakeSettingsStore store;
    store.ints = {{1, 10}, {3, 30}};
    const bool saved = WriteAndSaveOrRollBack(
        store, [](SettingsRollback<FakeSettingsStore>& out) { out.Int(1, 99); }, [] { return true; }
    );
    REQUIRE(saved);
    REQUIRE(store.ints.at(1) == 99);
    REQUIRE(store.ints.at(3) == 30);
}
