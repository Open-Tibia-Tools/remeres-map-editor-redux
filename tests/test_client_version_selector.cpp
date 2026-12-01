// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "app/client_config/client_version_selector.h"

using namespace rme::app::client_config;

TEST_CASE("SelectMatchingItemsVersionOrCatalog and SelectBestMatchOrCatalog prefer saved then catalog", "[client_config][selector]")
{
    const std::vector<ClientVersionCandidate> saved = {
        {"Unconfigured 10.98", 3, 57, true, false},
        {"Configured 10.98", 3, 57, true, true},
    };
    const std::vector<ClientVersionCandidate> catalog = {
        {"Catalog 10.98", 3, 57, true, false},
        {"Catalog 13.20", 3, 64, true, false},
    };

    const auto itemsHit = SelectMatchingItemsVersionOrCatalog(saved, catalog, 3, 57);
    REQUIRE(itemsHit.has_value());
    REQUIRE_FALSE(itemsHit->fromCatalog);
    REQUIRE(itemsHit->index == 1u); // Prefers configured profile in saved list

    const auto catalogItemsHit = SelectMatchingItemsVersionOrCatalog(saved, catalog, 3, 64);
    REQUIRE(catalogItemsHit.has_value());
    REQUIRE(catalogItemsHit->fromCatalog);
    REQUIRE(catalogItemsHit->index == 1u);

    const auto bestHit = SelectBestMatchOrCatalog(saved, catalog, 57, "Configured 10.98");
    REQUIRE(bestHit.has_value());
    REQUIRE_FALSE(bestHit->fromCatalog);
    REQUIRE(bestHit->index == 1u);

    const auto catalogBestHit = SelectBestMatchOrCatalog(saved, catalog, 64);
    REQUIRE(catalogBestHit.has_value());
    REQUIRE(catalogBestHit->fromCatalog);
    REQUIRE(catalogBestHit->index == 1u);

    REQUIRE_FALSE(SelectMatchingItemsVersionOrCatalog(saved, catalog, 9, 999).has_value());
    REQUIRE_FALSE(SelectBestMatchOrCatalog(saved, catalog, 999).has_value());
}

TEST_CASE("SelectMapConversionTargetId follows preferred -> exact items -> best match order", "[client_config][selector]")
{
    const std::vector<ClientVersionCandidate> saved = {
        {"10.98 Standard", 3, 57, true, true},
        {"10.98 Custom", 3, 57, true, true},
        {"10.98 Legacy Items", 2, 57, true, false},
    };

    // 1. Explicit preferred profile wins over first list order match.
    REQUIRE(SelectMapConversionTargetId(saved, "10.98 Custom", 3, 57) == "10.98 Custom");

    // 2. Unknown preferred falls back to exact items major + client ID.
    REQUIRE(SelectMapConversionTargetId(saved, "Missing", 2, 57) == "10.98 Legacy Items");

    // 3. Mismatched major falls back to best match for client ID.
    REQUIRE(SelectMapConversionTargetId(saved, "", 9, 57, "10.98 Custom") == "10.98 Custom");

    // 4. Unknown client ID yields nullopt.
    REQUIRE_FALSE(SelectMapConversionTargetId(saved, "", 3, 999).has_value());
}

TEST_CASE("SelectInitialMapPropertyVersionId preserves compatible loaded profile", "[client_config][selector]")
{
    const std::vector<ClientVersionCandidate> saved = {
        {"10.98 Standard (OTBM3)", 3, 57, true, true},
        {"10.98 Canary (OTBM4 only)", 3, 57, true, true},
    };
    const ClientVersionCandidate loaded {"10.98 Canary (OTBM4 only)", 3, 57, true, true};

    // Even when another compatible profile appears earlier or OTBM filtering would hide loaded, loaded wins.
    const auto selected = SelectInitialMapPropertyVersionId(saved, loaded, 3, 57);
    REQUIRE(selected == "10.98 Canary (OTBM4 only)");

    // When loaded has different items/client version, map's items/client chooses matching profile.
    REQUIRE(SelectInitialMapPropertyVersionId(saved, loaded, 3, 57) == "10.98 Canary (OTBM4 only)");
    const ClientVersionCandidate loadedOther {"7.6", 1, 3, true, true};
    REQUIRE(SelectInitialMapPropertyVersionId(saved, loadedOther, 3, 57) == "10.98 Standard (OTBM3)");
}

TEST_CASE("SelectNewMapClientId prefers the Welcome Screen selection over the default profile", "[client_config][selector]")
{
    const std::vector<ClientVersionCandidate> saved = {
        {"8.60", 1, 20, true, true},
        {"10.98", 3, 57, true, true},
    };

    // Selected saved profile wins over the default one.
    REQUIRE(SelectNewMapClientId(saved, "8.60", "10.98") == "8.60");

    // No selection (File > New, toolbar, startup) keeps the default profile.
    REQUIRE(SelectNewMapClientId(saved, "", "10.98") == "10.98");

    // A selection that is no longer saved falls back to the default profile.
    REQUIRE(SelectNewMapClientId(saved, "Removed", "10.98") == "10.98");

    // Neither names a saved profile: the caller falls back to the protocol setting.
    REQUIRE_FALSE(SelectNewMapClientId(saved, "Removed", "").has_value());
    REQUIRE_FALSE(SelectNewMapClientId({}, "8.60", "10.98").has_value());
}

TEST_CASE("SelectNewestMapVersion picks the highest supported OTBM version", "[client_config][selector]")
{
    enum class TestMapVersion { Otbm1 = 0, Otbm2 = 1, Otbm3 = 2, Otbm4 = 3 };

    const std::vector<TestMapVersion> unordered = {TestMapVersion::Otbm2, TestMapVersion::Otbm4, TestMapVersion::Otbm3};
    REQUIRE(SelectNewestMapVersion<TestMapVersion>(unordered) == TestMapVersion::Otbm4);

    const std::vector<TestMapVersion> single = {TestMapVersion::Otbm1};
    REQUIRE(SelectNewestMapVersion<TestMapVersion>(single) == TestMapVersion::Otbm1);

    // A profile without listed OTBM versions yields nothing; the caller picks its fallback.
    REQUIRE_FALSE(SelectNewestMapVersion<TestMapVersion>({}).has_value());

    static_assert(!SelectNewestMapVersion<int>(std::span<const int> {}).has_value());
    static_assert(SelectNewestMapVersion<int>(std::span<const int> {}).value_or(-1) == -1);
}
