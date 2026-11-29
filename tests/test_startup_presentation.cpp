// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include "ui/welcome/startup_map_presentation.h"
#include "ui/welcome/startup_recent_store.h"

using namespace rme::ui::welcome;

TEST_CASE("StartupRecentStore enforces 100-entry Welcome cap independently of 10-entry menu cap", "[welcome]")
{
    StartupRecentStore store;
    REQUIRE(store.MaxEntries() == 100);

    std::vector<std::string> seed;
    seed.reserve(120);
    for (int i = 0; i < 120; ++i) {
        seed.push_back(std::format("C:/maps/world_{}.otbm", i));
    }

    store.Load(seed);
    REQUIRE(store.Entries().size() == 100);
    REQUIRE(store.Entries().front() == "C:/maps/world_0.otbm");
    REQUIRE(store.Entries().back() == "C:/maps/world_99.otbm");

    const auto menu = store.MenuEntries();
    REQUIRE(menu.size() == 10);
    REQUIRE(menu.front() == "C:/maps/world_0.otbm");
    REQUIRE(menu.back() == "C:/maps/world_9.otbm");

    SECTION("Touch moves existing normalized duplicate to front without growing")
    {
        store.Touch("C:/maps/./world_50.otbm");
        REQUIRE(store.Entries().size() == 100);
        REQUIRE(store.Entries().front() == "C:/maps/./world_50.otbm");
    }

    SECTION("Remove and ClearMissing keep non-missing entries untouched")
    {
        REQUIRE(store.Remove("C:/maps/world_1.otbm"));
        REQUIRE_FALSE(store.Remove("C:/maps/does_not_exist.otbm"));
        REQUIRE(store.Entries().size() == 99);

        const std::size_t cleared = store.ClearMissing([](std::string_view p) {
            return p.ends_with("world_0.otbm") || p.ends_with("world_2.otbm");
        });
        REQUIRE(cleared == 97);
        REQUIRE(store.Entries().size() == 2);
    }
}

TEST_CASE("Startup map display separates prominent filename and compact folder summary", "[welcome]")
{
    const char sep = static_cast<char>(std::filesystem::path::preferred_separator);

    SECTION("Deep path trims leading folders while preserving last two segments")
    {
        const auto display = FormatMapListDisplay("C:/Users/karol/OneDrive/Desktop/Testy/Tibia800/realera.otbm");
        REQUIRE(display.fileName == "realera.otbm");
        REQUIRE(display.folderSummary == std::string("...") + sep + "Testy" + sep + "Tibia800");
    }

    SECTION("Secondary line formats missing status clearly")
    {
        REQUIRE(FormatSecondaryRecentLine("Testy\\Tibia800", "2026-10-04 12:42", true) == "Testy\\Tibia800 | 2026-10-04 12:42");
        REQUIRE(FormatSecondaryRecentLine("Testy\\Tibia800", "2026-10-04 12:42", false) == "Missing on disk | Testy\\Tibia800");
    }

    SECTION("Filter matches path and filename case-insensitively with trimmed spaces")
    {
        REQUIRE(MatchesRecentFilter("C:/Maps/Tibia800/realera.otbm", "  REALERA  "));
        REQUIRE(MatchesRecentFilter("C:/Maps/Tibia800/realera.otbm", "tibia800"));
        REQUIRE_FALSE(MatchesRecentFilter("C:/Maps/Tibia800/realera.otbm", "tibia74"));
    }
}

TEST_CASE("Startup compatibility highlights and auto/manual client selection behave deterministically", "[welcome]")
{
    const std::array<uint32_t, 2> supportedOtbm {1, 2};
    REQUIRE(EvaluateOtbmSupportedCompat(2, supportedOtbm, true, true) == FieldCompatHighlight::Match);
    REQUIRE(EvaluateOtbmSupportedCompat(5, supportedOtbm, true, true) == FieldCompatHighlight::Mismatch);
    REQUIRE(EvaluateVersionFieldCompat(2, 2, true, true) == FieldCompatHighlight::Match);
    REQUIRE(EvaluateVersionFieldCompat(3, 2, true, true) == FieldCompatHighlight::Mismatch);
    REQUIRE(EvaluateVersionFieldCompat(2, 2, false, true) == FieldCompatHighlight::Neutral);

    const std::array<StartupClientCandidate, 4> clients {{
        {1, 1, false},
        {2, 7, false},
        {3, 20, true},
        {2, 10, false},
    }};

    SECTION("Auto selects exact major+minor match first")
    {
        REQUIRE(SelectStartupClientIndex(clients, 2, 7, std::nullopt, ClientMatchMode::Auto) == 1);
    }

    SECTION("Auto falls back to minor match then default client")
    {
        REQUIRE(SelectStartupClientIndex(clients, 99, 10, std::nullopt, ClientMatchMode::Auto) == 3);
        REQUIRE(SelectStartupClientIndex(clients, 99, 99, std::nullopt, ClientMatchMode::Auto) == 2);
        REQUIRE(SelectStartupClientIndex(clients, std::nullopt, std::nullopt, std::nullopt, ClientMatchMode::Auto) == 2);
    }

    SECTION("Manual preserves user choice until mode returns to Auto")
    {
        REQUIRE(SelectStartupClientIndex(clients, 2, 7, 0, ClientMatchMode::Manual) == 0);
        REQUIRE(SelectStartupClientIndex(clients, 2, 7, 0, ClientMatchMode::Auto) == 1);
    }
}

TEST_CASE("NormalizeRecentPathKey preserves parent traversal across symlinks and root/UNC prefixes", "[welcome]")
{
    REQUIRE(NormalizeRecentPathKey("", false).empty());
    REQUIRE(NormalizeRecentPathKey("a/./b//c.otbm/", false) == "a/b/c.otbm");
    REQUIRE(NormalizeRecentPathKey("/maps/link/../town.otbm", false) != NormalizeRecentPathKey("/maps/town.otbm", false));
    REQUIRE(NormalizeRecentPathKey("/maps/link/../town.otbm", false) == "/maps/link/../town.otbm");
    REQUIRE(NormalizeRecentPathKey("/", false) == "/");
    REQUIRE(NormalizeRecentPathKey("/.", false) == "/");
    REQUIRE(NormalizeRecentPathKey("///.", false) == "/");
    REQUIRE(NormalizeRecentPathKey(".", false) == ".");
    REQUIRE(NormalizeRecentPathKey("./.", false) == ".");
    REQUIRE(NormalizeRecentPathKey("C:\\", false) == "C:/");
    REQUIRE(NormalizeRecentPathKey("C:\\", true) == "c:/");
    REQUIRE(NormalizeRecentPathKey("\\\\server\\share\\maps\\./a.otbm", false) == "//server/share/maps/a.otbm");
}
