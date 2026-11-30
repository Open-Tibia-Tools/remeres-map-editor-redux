// Scoped (current brush only) border pass on a tile whose ground a floor-below stroke just erased:
// the erased brush must stay in the ownership context, or a border id it shares with the active
// brush looks like the active brush's own and is removed without a replacement.
// Linked into the test_magic_wand_plan full-editor binary (see CMakeLists.txt).
#include "app/main.h"
#include "brushes/brush.h"
#include "brushes/ground/border_update_policy.h"
#include "brushes/ground/ground_border_calculator.h"
#include "brushes/ground/ground_brush.h"
#include "editor/copybuffer.h"
#include "editor/editor.h"
#include "ext/pugixml.hpp"
#include "game/item.h"
#include "item_definitions/core/item_definition_store.h"
#include "item_definitions/core/item_definition_types.h"
#include "map/map.h"
#include "map/tile.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

extern Brushes g_brushes;

namespace {

	constexpr ServerItemId kActiveGround = 5300;
	constexpr ServerItemId kErasedGround = 5301;
	constexpr ServerItemId kSharedBorder = 5310;

	void Define(ServerItemId id, ItemGroup_t group) {
		ResolvedItemDefinitionRow row;
		row.server_id = id;
		row.client_id = static_cast<uint16_t>(id);
		row.group = group;
		g_item_definitions.append(std::move(row));
	}

	template <typename F>
	void Load(const std::string& xml, F&& use) {
		pugi::xml_document doc;
		REQUIRE(doc.load_buffer(xml.data(), xml.size()));
		use(doc.first_child());
	}

	// Two ground brushes whose outer border is the same border set, so every piece id is shared.
	struct SharedBorderWorld {
		SharedBorderWorld() {
			g_item_definitions.clear();
			g_brushes.clear();
			GroundBrush::init();
			Define(kActiveGround, ITEM_GROUP_GROUND);
			Define(kErasedGround, ITEM_GROUP_GROUND);
			Define(kSharedBorder, ITEM_GROUP_NONE);

			std::vector<std::string> warnings;
			std::string border = "<border id=\"1\">";
			for (const char* edge : { "n", "e", "s", "w", "cnw", "cne", "cse", "csw", "dnw", "dne", "dse", "dsw" }) {
				border += "<borderitem edge=\"" + std::string(edge) + "\" item=\"" + std::to_string(kSharedBorder) + "\"/>";
			}
			border += "</border>";
			Load(border, [&](pugi::xml_node node) { REQUIRE(g_brushes.unserializeBorder(node, warnings)); });
			Load("<brush z-order=\"2\"><item id=\"" + std::to_string(kActiveGround) + "\" chance=\"1\"/><border align=\"outer\" id=\"1\"/></brush>",
				 [&](pugi::xml_node node) { REQUIRE(active.load(node, warnings)); });
			Load("<brush z-order=\"1\"><item id=\"" + std::to_string(kErasedGround) + "\" chance=\"1\"/><border align=\"outer\" id=\"1\"/></brush>",
				 [&](pugi::xml_node node) { REQUIRE(erased.load(node, warnings)); });
			REQUIRE(active.getBorderOwnership().contains(kSharedBorder));
			REQUIRE(erased.getBorderOwnership().contains(kSharedBorder));
		}

		// An isolated tile at (10,10) whose ground was just erased: no ground, no grounds around it,
		// and the shared border piece the erased ground left on it.
		static Tile* ErasedTile(Map& map) {
			Tile* tile = map.createTile(10, 10, 7);
			tile->items.push_back(std::make_unique<Item>(kSharedBorder, 0));
			REQUIRE(tile->items.back()->isBorder());
			return tile;
		}

		static bool Has(const Tile* tile, ServerItemId id) {
			return std::ranges::any_of(tile->items, [id](const auto& item) { return item->getID() == id; });
		}

		BorderUpdate::Options Scoped(std::span<const GroundBrush* const> removed) const {
			return BorderUpdate::Options {
				.scope = BorderUpdate::Scope::CurrentBrushOnly,
				.placement = BorderUpdate::Placement::Bottom,
				.active_brush = &active,
				.removed_ground_brushes = removed,
			};
		}

		GroundBrush active;
		GroundBrush erased;
		// Declared after the brushes, so it runs first on destruction, also when a load assertion in
		// the constructor throws: the globals never keep pointers to destroyed brushes.
		struct GlobalsGuard {
			~GlobalsGuard() {
				g_item_definitions.clear();
				g_brushes.clear();
			}
		} globals_guard;
	};

} // namespace

TEST_CASE("a scoped pass keeps a border id shared with a ground the stroke erased", "[border_update][floor_below]") {
	SharedBorderWorld world;
	CopyBuffer copybuffer;
	MapVersion version;

	SECTION("the erased brush in the context keeps the shared piece") {
		Editor editor(copybuffer, version);
		Tile* tile = SharedBorderWorld::ErasedTile(editor.map);
		const std::array<const GroundBrush*, 1> removed { &world.erased };
		GroundBorderCalculator::calculate(&editor.map, tile, world.Scoped(removed));
		CHECK(SharedBorderWorld::Has(tile, kSharedBorder));
	}

	SECTION("without it the shared piece looks like the active brush's own and is removed") {
		// The case the floor-below erase hit before it passed the erased brushes on.
		Editor editor(copybuffer, version);
		Tile* tile = SharedBorderWorld::ErasedTile(editor.map);
		GroundBorderCalculator::calculate(&editor.map, tile, world.Scoped({}));
		CHECK_FALSE(SharedBorderWorld::Has(tile, kSharedBorder));
	}

	SECTION("erasing the active brush's own ground still lets it rewrite its piece") {
		Editor editor(copybuffer, version);
		Tile* tile = SharedBorderWorld::ErasedTile(editor.map);
		const std::array<const GroundBrush*, 1> removed { &world.active };
		GroundBorderCalculator::calculate(&editor.map, tile, world.Scoped(removed));
		CHECK_FALSE(SharedBorderWorld::Has(tile, kSharedBorder));
	}
}
