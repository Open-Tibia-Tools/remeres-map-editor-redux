#include "palette/palette_icon_settings.h"
#include "ui/managers/palette_layout_plan.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>

TEST_CASE("ResolveSupportedTileSize keeps 32, 64 and 128 px and falls back to 32", "[palette_persistence]")
{
    REQUIRE(ResolveSupportedTileSize(32) == 32);
    REQUIRE(ResolveSupportedTileSize(64) == 64);
    REQUIRE(ResolveSupportedTileSize(128) == 128);
    REQUIRE(ResolveSupportedTileSize(0) == 32);
    REQUIRE(ResolveSupportedTileSize(48) == 32);
    REQUIRE(ResolveSupportedTileSize(256) == 32);
    REQUIRE(ResolveSupportedTileSize(-64) == 32);
}

TEST_CASE("ResolvePaletteIconSettings treats every saved list spelling as list mode", "[palette_persistence]")
{
    REQUIRE(ResolvePaletteIconSettings(32, "listbox").list_mode);
    REQUIRE(ResolvePaletteIconSettings(32, "textlistbox").list_mode);
    REQUIRE(ResolvePaletteIconSettings(32, "List style").list_mode);
    REQUIRE_FALSE(ResolvePaletteIconSettings(32, "32x32 px").list_mode);
    REQUIRE_FALSE(ResolvePaletteIconSettings(64, "64x64 px").list_mode);
}

TEST_CASE("ResolvePaletteIconSettings takes an unsupported size from the saved style", "[palette_persistence]")
{
    REQUIRE(ResolvePaletteIconSettings(0, "64x64 px") == PaletteIconSettings { .tile_size = 64, .list_mode = false });
    REQUIRE(ResolvePaletteIconSettings(48, "128x128 px") == PaletteIconSettings { .tile_size = 128, .list_mode = false });
    REQUIRE(ResolvePaletteIconSettings(999, "32x32 px").tile_size == 32);
    REQUIRE(ResolvePaletteIconSettings(999, "something else").tile_size == 32);
    REQUIRE(ResolvePaletteIconSettings(999, "textlistbox") == PaletteIconSettings { .tile_size = 32, .list_mode = true });
    // A supported saved size wins over the style.
    REQUIRE(ResolvePaletteIconSettings(128, "64x64 px").tile_size == 128);
    REQUIRE(ResolvePaletteIconSettings(64, "List style") == PaletteIconSettings { .tile_size = 64, .list_mode = true });
}

TEST_CASE("WithPaletteListMode keeps the shared tile size instead of a page's own copy", "[palette_persistence]")
{
    // Another page stored 128 px; switching list mode on and off must not bring back an older size.
    const PaletteIconSettings stored { .tile_size = 128, .list_mode = false };
    const PaletteIconSettings list = WithPaletteListMode(stored, true);
    REQUIRE(list == PaletteIconSettings { .tile_size = 128, .list_mode = true });
    REQUIRE(WithPaletteListMode(list, false) == stored);
}

TEST_CASE("WithPaletteTileSize switches to grid mode at a supported size", "[palette_persistence]")
{
    REQUIRE(WithPaletteTileSize(64) == PaletteIconSettings { .tile_size = 64, .list_mode = false });
    REQUIRE(WithPaletteTileSize(128) == PaletteIconSettings { .tile_size = 128, .list_mode = false });
    REQUIRE(WithPaletteTileSize(7) == PaletteIconSettings { .tile_size = 32, .list_mode = false });
}

TEST_CASE("PaletteStyleForIconSettings writes a style ResolvePaletteIconSettings reads back", "[palette_persistence]")
{
    REQUIRE(PaletteStyleForIconSettings({ .tile_size = 32, .list_mode = false }) == "32x32 px");
    REQUIRE(PaletteStyleForIconSettings({ .tile_size = 64, .list_mode = false }) == "64x64 px");
    REQUIRE(PaletteStyleForIconSettings({ .tile_size = 128, .list_mode = false }) == "128x128 px");
    REQUIRE(PaletteStyleForIconSettings({ .tile_size = 64, .list_mode = true }) == "List style");

    for (const int size : { 32, 64, 128 }) {
        for (const bool list : { false, true }) {
            const PaletteIconSettings settings { .tile_size = size, .list_mode = list };
            REQUIRE(ResolvePaletteIconSettings(size, PaletteStyleForIconSettings(settings)) == settings);
        }
    }
}

TEST_CASE("SplitPaletteLayout returns the saved pane infos without empty entries", "[palette_persistence]")
{
    REQUIRE(SplitPaletteLayout("").empty());
    REQUIRE(SplitPaletteLayout("|").empty());
    REQUIRE(SplitPaletteLayout("name=A;dir=4|") == std::vector<std::string> { "name=A;dir=4" });
    REQUIRE(SplitPaletteLayout("name=A|name=B") == std::vector<std::string> { "name=A", "name=B" });
    REQUIRE(SplitPaletteLayout("name=A||name=B|") == std::vector<std::string> { "name=A", "name=B" });
}

TEST_CASE("PlanPaletteRestore matches saved panes to palettes by pane name, not list order", "[palette_persistence]")
{
    // CreatePalette pushes to the front and activation reorders the list, so the second restore
    // sees the palettes in the opposite order of the saved layout.
    const std::vector<std::string> saved { "Palette_1", "Palette_2" };
    const std::vector<std::string> existing { "Palette_2", "Palette_1" };
    const std::vector<PaletteRestoreStep> steps = PlanPaletteRestore(saved, existing);
    REQUIRE(steps == std::vector<PaletteRestoreStep> {
        { .saved_index = 0, .existing_palette = 1 },
        { .saved_index = 1, .existing_palette = 0 },
    });
}

TEST_CASE("PlanPaletteRestore gives unnamed palettes the unmatched panes and creates the rest", "[palette_persistence]")
{
    // A palette created while the client loaded has a generated name the layout does not know.
    const std::vector<std::string> saved { "Palette_1", "Palette_2", "Palette_3" };
    const std::vector<std::string> existing { "Palette_9", "Palette_2" };
    REQUIRE(PlanPaletteRestore(saved, existing) == std::vector<PaletteRestoreStep> {
        { .saved_index = 0, .existing_palette = 0 },
        { .saved_index = 1, .existing_palette = 1 },
        { .saved_index = 2, .existing_palette = std::nullopt },
    });

    REQUIRE(PlanPaletteRestore(saved, {}) == std::vector<PaletteRestoreStep> {
        { .saved_index = 0, .existing_palette = std::nullopt },
        { .saved_index = 1, .existing_palette = std::nullopt },
        { .saved_index = 2, .existing_palette = std::nullopt },
    });
}

TEST_CASE("PlanPaletteRestore reuses each palette at most once", "[palette_persistence]")
{
    const std::vector<std::string> saved { "Palette_1", "Palette_1" };
    const std::vector<std::string> existing { "Palette_1" };
    REQUIRE(PlanPaletteRestore(saved, existing) == std::vector<PaletteRestoreStep> {
        { .saved_index = 0, .existing_palette = 0 },
        { .saved_index = 1, .existing_palette = std::nullopt },
    });
}

TEST_CASE("ResolveRestoredPaneName keeps the free name when the saved one is taken", "[palette_persistence]")
{
    // wxAUI asserts on duplicate pane names, which blocked the editor from opening.
    REQUIRE(ResolveRestoredPaneName("Palette_1", "Palette_3", true) == "Palette_3");
    REQUIRE(ResolveRestoredPaneName("Palette_1", "Palette_3", false) == "Palette_1");
    REQUIRE(ResolveRestoredPaneName("", "Palette_3", false) == "Palette_3");
}

TEST_CASE("PlanPaletteLayoutSave saves the shown palettes", "[palette_persistence]")
{
    const std::array visibility { PaneVisibility::Hidden, PaneVisibility::Shown, PaneVisibility::Shown };
    const auto plan = PlanPaletteLayoutSave(visibility);
    REQUIRE(plan.has_value());
    REQUIRE(plan->palettes == std::vector<std::size_t> { 1, 2 });
    REQUIRE_FALSE(plan->show_hidden);
}

TEST_CASE("PlanPaletteLayoutSave saves the active hidden palette at its last size when none is shown", "[palette_persistence]")
{
    // Resize, hide, exit: the layout must take the new size instead of keeping the old one.
    // Only the first (most recently active) palette: one closed earlier must not come back.
    const std::array visibility { PaneVisibility::Hidden, PaneVisibility::Hidden };
    const auto plan = PlanPaletteLayoutSave(visibility);
    REQUIRE(plan.has_value());
    REQUIRE(plan->palettes == std::vector<std::size_t> { 0 });
    REQUIRE(plan->show_hidden);
}

TEST_CASE("A hidden palette is saved at the width it had while shown", "[palette_persistence]")
{
    // Resize to 600 px, hide, exit: the saved best size is 600 px, even when the hidden window
    // gets another size meanwhile.
    LastShownPaneSize last;
    REQUIRE_FALSE(last.Get().has_value());
    last.OnResize(true, PaneSize { .width = 300, .height = 700 });
    last.OnResize(true, PaneSize { .width = 600, .height = 700 });
    last.OnResize(false, PaneSize { .width = 20, .height = 700 }); // hidden: ignored
    last.OnResize(true, PaneSize { .width = 0, .height = 0 }); // collapsed: ignored
    REQUIRE(last.Get() == PaneSize { .width = 600, .height = 700 });

    REQUIRE(HiddenPaneSaveSize(last.Get(), true, false) == PaneSize { .width = 600, .height = 700 });
    // A floating or maximized pane keeps its own size info, and a palette never shown has none.
    REQUIRE_FALSE(HiddenPaneSaveSize(last.Get(), false, false).has_value());
    REQUIRE_FALSE(HiddenPaneSaveSize(last.Get(), true, true).has_value());
    REQUIRE_FALSE(HiddenPaneSaveSize(std::nullopt, true, false).has_value());
}

TEST_CASE("PlanPaletteLayoutSave keeps the saved layout without palettes", "[palette_persistence]")
{
    REQUIRE_FALSE(PlanPaletteLayoutSave({}).has_value());
}
