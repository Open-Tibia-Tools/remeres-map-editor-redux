//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#ifndef RME_GROUND_BRUSH_H
#define RME_GROUND_BRUSH_H

#include "brushes/brush.h"
#include "brushes/ground/border_variant_choice.h"

#include <optional>
#include <string>
#include <string_view>

//=============================================================================

class GroundBrush : public TerrainBrush {
	friend class GroundBrushLoader;
	friend class GroundBorderCalculator;

public:
	struct SpecificCaseBlock {
		SpecificCaseBlock() :
			match_group(0), group_match_alignment(BORDER_NONE), to_replace_id(0), with_id(0), delete_all(false), keepBorder(false) { }
		std::vector<uint16_t> items_to_match;
		uint32_t match_group;
		BorderType group_match_alignment;
		uint16_t to_replace_id;
		uint16_t with_id;
		bool delete_all;
		bool keepBorder;
	};

	struct BorderBlock {
		bool outer;
		bool super;
		uint32_t to;

		std::unique_ptr<AutoBorder> owned_autoborder;
		AutoBorder* autoborder;
		std::vector<std::unique_ptr<SpecificCaseBlock>> specific_cases;

		[[nodiscard]] constexpr bool matches(uint32_t target_id) const noexcept {
			return to == target_id || to == Brush::WILDCARD_ID;
		}
		[[nodiscard]] constexpr bool isWildcard() const noexcept {
			return to == Brush::WILDCARD_ID;
		}
	};

	struct ItemChanceBlock {
		int chance = 0;
		uint16_t id = 0;
	};

	using BorderBlocks = std::vector<std::unique_ptr<BorderBlock>>;

	// <alternate_border name="..."> in grounds.xml: another set of <border> blocks the brush can
	// paint with instead of its default set (same format as BME).
	struct BorderVariant {
		std::string name;
		BorderBlocks borders;
	};

	static void init();

	GroundBrush();
	~GroundBrush() override;


	bool load(pugi::xml_node node, std::vector<std::string>& warnings) override;

	void draw(BaseMap* map, Tile* tile, void* parameter) override;
	void undraw(BaseMap* map, Tile* tile) override;
	void getRelatedItems(std::vector<uint16_t>& items) override;
	// True when the item is a piece of one of this ground's borders (optional, autoborders or specific cases).
	[[nodiscard]] bool ownsBorderItem(uint32_t item_id) const;

	[[nodiscard]] uint16_t getPlacementItemId() const {
		if (!border_items.empty()) {
			return border_items.front().id;
		}
		return 0;
	}

	// `variant`: the border variant picked for one brush while painting (nullptr: infer variants).
	static void doBorders(BaseMap* map, Tile* tile, const GroundBorderVariantSelection* variant = nullptr);
	static const BorderBlock* getBrushTo(GroundBrush* first, GroundBrush* second);
	// Same, with the border sets to use for each brush (a variant set or the default one).
	static const BorderBlock* getBrushTo(
		GroundBrush* first, GroundBrush* second, const BorderBlocks* first_blocks, const BorderBlocks* second_blocks
	);

	int32_t getZ() const override {
		return z_order;
	}
	bool useSoloOptionalBorder() const {
		return use_only_optional;
	}
	bool isReRandomizable() const {
		return randomize;
	}

	bool hasOuterZilchBorder() const {
		return has_zilch_outer_border || optional_border;
	}
	bool hasInnerZilchBorder() const {
		return has_zilch_inner_border;
	}
	bool hasOuterBorder() const {
		return has_outer_border || optional_border;
	}
	bool hasInnerBorder() const {
		return has_inner_border;
	}
	bool hasOptionalBorder() const {
		return optional_border != nullptr;
	}
	const std::vector<ItemChanceBlock>& getBorderItems() const {
		return border_items;
	}
	int getTotalChance() const {
		return total_chance;
	}
	const std::vector<std::unique_ptr<BorderBlock>>& getBorders() const {
		return borders;
	}

	[[nodiscard]] bool hasBorderVariants() const {
		return !border_variants.empty();
	}
	[[nodiscard]] const std::vector<BorderVariant>& getBorderVariants() const {
		return border_variants;
	}
	[[nodiscard]] std::optional<size_t> findBorderVariant(std::string_view name) const;
	// The variant's set, or the default set for nullopt or an index out of range.
	[[nodiscard]] const BorderBlocks& getBorderSet(std::optional<size_t> variant) const;
	[[nodiscard]] const BorderVariantIdSets& getBorderVariantIdSets() const {
		return border_variant_ids;
	}
	// Recomputes the item ids of every border set; the loader calls it once per brush.
	void rebuildBorderVariantIds();

protected: // Members
	int32_t z_order;
	bool has_zilch_outer_border;
	bool has_zilch_inner_border;
	bool has_outer_border;
	bool has_inner_border;
	std::unique_ptr<AutoBorder> owned_optional_border;
	AutoBorder* optional_border;
	bool use_only_optional; // If this is true, there will be no normal border under the gravel
	bool randomize;

	struct BorderCluster {
		uint32_t alignment;
		int32_t z;
		const AutoBorder* border;

		bool operator<(const BorderCluster& other) const {
			return other.z > z;
		}
	};

	std::vector<std::unique_ptr<BorderBlock>> borders;
	std::vector<BorderVariant> border_variants;
	BorderVariantIdSets border_variant_ids;
	std::vector<ItemChanceBlock> border_items;
	int total_chance;

public: // Static global members
	static uint32_t border_types[256];
};

#endif
