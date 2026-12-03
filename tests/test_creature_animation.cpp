// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "rendering/core/creature_animation.h"
#include "rendering/core/render_frame_context.h"
#include "util/ui_tile_animation.h"

#include <optional>

using namespace rme::rendering::animation;

TEST_CASE("map, In-Game Preview and UI views share one set of creature rules", "[creature_animation]")
{
	// UI views (palettes, lists) re-export the core rules instead of keeping their own copy.
	STATIC_CHECK(&rme::ui::animation::CreatureAnimationFrame == &CreatureAnimationFrame);
	STATIC_CHECK(&rme::ui::animation::CreatureAnimationStepMs == &CreatureAnimationStepMs);
	STATIC_CHECK(&rme::ui::animation::NextFrameDelayMs == &NextFrameDelayMs);
}

TEST_CASE("creature frames follow OTClient pacing across client generations", "[creature_animation]")
{
	// 8.00 (pre-10.50): a 3-frame outfit has one standing frame and walks 1 <-> 2 every 205 ms.
	constexpr CreatureAnimationSpec classic_800 { .frames = 3 };
	STATIC_CHECK(CreatureAnimationStepMs(classic_800) == kCreatureWalkStepSlowMs);
	STATIC_CHECK(CreatureAnimationFrame(classic_800, 0) == 1);
	STATIC_CHECK(CreatureAnimationFrame(classic_800, 205) == 2);
	STATIC_CHECK(CreatureAnimationFrame(classic_800, 410) == 1);

	// 10.98 (FrameGroups): a one-frame Idle falls back to its 8-frame walking group at 80 ms.
	constexpr CreatureAnimationSpec frame_group_1098 { .frames = 8, .using_walking_group = true };
	STATIC_CHECK(CreatureAnimationStepMs(frame_group_1098) == kCreatureWalkStepMultiMs);
	STATIC_CHECK(CreatureAnimationFrame(frame_group_1098, 7 * 80) == 7);
	STATIC_CHECK(CreatureAnimationFrame(frame_group_1098, 8 * 80) == 0);

	// AnimateAlways: round(1000 / frames) per frame, all frames including 0.
	constexpr CreatureAnimationSpec animate_always { .frames = 3, .animate_always = true };
	STATIC_CHECK(CreatureAnimationStepMs(animate_always) == 333);
	STATIC_CHECK(CreatureAnimationFrame(animate_always, 0) == 0);
	STATIC_CHECK(CreatureAnimationFrame(animate_always, 333) == 1);
	STATIC_CHECK(CreatureAnimationFrame(animate_always, 999) == 0);

	// appearances.dat (protobuf) Idle with explicit durations keeps the sprite's own frame and step.
	constexpr CreatureAnimationSpec protobuf_idle {
		.frames = 4,
		.has_explicit_durations = true,
		.idle_frame = 3,
		.idle_step_ms = 150,
	};
	STATIC_CHECK(CreatureAnimationStepMs(protobuf_idle) == 150);
	STATIC_CHECK(CreatureAnimationFrame(protobuf_idle, 12345) == 3);
	STATIC_CHECK(CreatureAnimationDelayMs(protobuf_idle, 100) == 50);

	// An out-of-range idle frame is clamped instead of reading past the frame count.
	constexpr CreatureAnimationSpec bad_idle { .frames = 2, .has_explicit_durations = true, .idle_frame = 9, .idle_step_ms = 100 };
	STATIC_CHECK(CreatureAnimationFrame(bad_idle, 0) == 1);

	// Wide explicit durations (>= 65536 ms) must stay non-zero so animated outfits are not baked static.
	constexpr CreatureAnimationSpec wide_idle { .frames = 2, .has_explicit_durations = true, .idle_frame = 1, .idle_step_ms = 65536 };
	STATIC_CHECK(CreatureAnimationStepMs(wide_idle) == 65536);
}

TEST_CASE("map creatures are drawn per frame only when they animate inside the LOD range", "[creature_animation]")
{
	STATIC_CHECK(DrawCreatureDynamically(true, 1.0f, 205));
	STATIC_CHECK(DrawCreatureDynamically(true, 9.9f, 80));

	// Show Creature Animation off: every creature stays baked and still.
	STATIC_CHECK_FALSE(DrawCreatureDynamically(false, 1.0f, 205));
	// Beyond the LOD cutoff creatures are a few pixels wide; they stay baked.
	STATIC_CHECK_FALSE(DrawCreatureDynamically(true, kMapCreatureAnimationMaxZoom, 205));
	// A still outfit never costs a per-frame draw.
	STATIC_CHECK_FALSE(DrawCreatureDynamically(true, 1.0f, 0));
}

TEST_CASE("creatures animate only below the LOD cutoff in every view", "[creature_animation]")
{
	STATIC_CHECK(AnimateCreaturesAtZoom(true, 1.0f));
	STATIC_CHECK_FALSE(AnimateCreaturesAtZoom(false, 1.0f));
	// Drawing (chunk bake, CreatureDrawer) and the pixel hit test agree past the cutoff.
	STATIC_CHECK_FALSE(AnimateCreaturesAtZoom(true, kMapCreatureAnimationMaxZoom));
}

TEST_CASE("an outfit's step is the shortest animating part", "[creature_animation]")
{
	STATIC_CHECK(ShortestStepMs(0, 0) == 0);
	STATIC_CHECK(ShortestStepMs(205, 0) == 205);
	STATIC_CHECK(ShortestStepMs(0, 80) == 80);
	STATIC_CHECK(ShortestStepMs(205, 80) == 80);
	STATIC_CHECK(ShortestStepMs(-5, 0) == 0);
}

TEST_CASE("Show Creature Animation migrates from the former combined Show Animation", "[creature_animation]")
{
	// A stored value always wins.
	STATIC_CHECK(CreatureAnimationSettingOnLoad(std::optional<bool> { true }, false));
	STATIC_CHECK_FALSE(CreatureAnimationSettingOnLoad(std::optional<bool> { false }, true));
	// Files written before the split keep what Show Animation said for creatures too.
	STATIC_CHECK(CreatureAnimationSettingOnLoad(std::nullopt, true));
	STATIC_CHECK_FALSE(CreatureAnimationSettingOnLoad(std::nullopt, false));
}

class AtlasManager { };
class GraphicManager { };
class ItemDefinitionStore { };
struct DrawingOptions { };
struct RenderView { };

TEST_CASE("RenderFrameContext::withView preserves creature_elapsed_ms and frame fields", "[creature_animation]")
{
	AtlasManager atlas;
	GraphicManager gfx;
	ItemDefinitionStore defs;
	DrawingOptions options;
	RenderView main_view;
	RenderView floor_view;

	const RenderFrameContext ctx {
		.atlas = atlas,
		.gfx = gfx,
		.item_definitions = defs,
		.options = options,
		.view = main_view,
		.elapsed_time = 4200,
		.current_house_id = 77,
		.creature_elapsed_ms = 987654,
	};

	const RenderFrameContext derived = ctx.withView(floor_view);
	CHECK(&derived.atlas == &atlas);
	CHECK(&derived.gfx == &gfx);
	CHECK(&derived.item_definitions == &defs);
	CHECK(&derived.options == &options);
	CHECK(&derived.view == &floor_view);
	CHECK(derived.elapsed_time == 4200);
	CHECK(derived.current_house_id == 77);
	CHECK(derived.creature_elapsed_ms == 987654);
}
