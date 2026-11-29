// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

#include "ui/welcome/startup_value_fit.h"

using namespace rme::ui::welcome;

TEST_CASE("DecideStartupValueFit chooses wrap vs middle-ellipsize cleanly", "[welcome]")
{
    SECTION("Empty token list wraps")
    {
        const std::vector<int> empty;
        REQUIRE(DecideStartupValueFit(empty, 200) == StartupValueFitMode::Wrap);
        REQUIRE(DecideStartupValueFit(empty, 0) == StartupValueFitMode::Wrap);
    }

    SECTION("Exact fit wraps without truncation")
    {
        const std::array widths {40, 120, 200};
        REQUIRE(DecideStartupValueFit(widths, 200) == StartupValueFitMode::Wrap);
    }

    SECTION("Oversized single token triggers middle ellipsizing")
    {
        const std::array widths {40, 201, 80};
        REQUIRE(DecideStartupValueFit(widths, 200) == StartupValueFitMode::EllipsizeMiddle);
    }
}
