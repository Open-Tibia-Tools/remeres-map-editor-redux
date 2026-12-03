// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "rendering/drawers/overlays/decay_overlay_rules.h"

using namespace rme::rendering::decay_overlay;
using Catch::Matchers::WithinAbs;

TEST_CASE("Decay overlay collects only when enabled, outside in-game view and at readable zoom", "[rendering][decay_overlay]")
{
    REQUIRE(ShouldCollect(true, false, 1.0f));
    REQUIRE(ShouldCollect(true, false, kMaxLabelZoom));

    // Toggle off: no tile scan at all.
    REQUIRE_FALSE(ShouldCollect(false, false, 1.0f));

    // In-game preview mode hides editor-only badges like hooks and doors.
    REQUIRE_FALSE(ShouldCollect(true, true, 1.0f));

    // Past the label LOD cutoff the badges would be unreadable.
    REQUIRE_FALSE(ShouldCollect(true, false, kMaxLabelZoom + 0.5f));
}

TEST_CASE("Decay badge sits inside the bottom-right corner of the tile", "[rendering][decay_overlay]")
{
    const BadgeRect badge = BadgeInBottomRightCorner(100.0f, 200.0f, 32.0f, 20.0f, 8.0f, 4.0f, 2.0f, 1.0f);

    REQUIRE_THAT(badge.width, WithinAbs(28.0f, 0.001f));
    REQUIRE_THAT(badge.height, WithinAbs(12.0f, 0.001f));
    // Right and bottom edges are one inset pixel inside the tile.
    REQUIRE_THAT(badge.x + badge.width, WithinAbs(131.0f, 0.001f));
    REQUIRE_THAT(badge.y + badge.height, WithinAbs(231.0f, 0.001f));
    REQUIRE_THAT(badge.x, WithinAbs(103.0f, 0.001f));
    REQUIRE_THAT(badge.y, WithinAbs(219.0f, 0.001f));

    // Zoomed out (small tiles) the pill keeps its size and grows past the tile's left/top edge.
    const BadgeRect small = BadgeInBottomRightCorner(0.0f, 0.0f, 8.0f, 20.0f, 8.0f, 4.0f, 2.0f, 1.0f);
    REQUIRE_THAT(small.x + small.width, WithinAbs(7.0f, 0.001f));
    REQUIRE(small.x < 0.0f);

    static_assert(BadgeInBottomRightCorner(0.0f, 0.0f, 32.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f).x == 32.0f);
}

TEST_CASE("Decay badge stacks above a creature spawn-time badge instead of covering it", "[rendering][decay_overlay]")
{
    REQUIRE(HasSpawnTimeBadge(true, false, 60));
    REQUIRE_FALSE(HasSpawnTimeBadge(false, false, 0));
    REQUIRE_FALSE(HasSpawnTimeBadge(true, true, 60)); // NPCs show no spawn time
    REQUIRE_FALSE(HasSpawnTimeBadge(true, false, 0));

    const BadgeRect alone = BadgeInBottomRightCorner(100.0f, 200.0f, 32.0f, 20.0f, 8.0f, 4.0f, 2.0f, 1.0f);
    const BadgeRect stacked = BadgeInBottomRightCorner(100.0f, 200.0f, 32.0f, 20.0f, 8.0f, 4.0f, 2.0f, 1.0f, true);
    REQUIRE_THAT(stacked.x, WithinAbs(alone.x, 0.001f));
    // Its bottom edge sits one gap above where the spawn-time pill (same height) starts.
    REQUIRE_THAT(stacked.y + stacked.height, WithinAbs(alone.y - kStackGap, 0.001f));
}
