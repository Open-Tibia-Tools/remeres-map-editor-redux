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

#include "app/main.h"

#include <algorithm>
#include "brushes/ground/ground_brush.h"
#include "brushes/ground/auto_border.h"
#include "brushes/ground/ground_brush_loader.h"
#include "brushes/ground/ground_border_calculator.h"
#include "brushes/ground/terrain_placement.h"
#include "map/basemap.h"

uint32_t GroundBrush::border_types[256];

GroundBrush::GroundBrush() :
	z_order(0),
	has_zilch_outer_border(false),
	has_zilch_inner_border(false),
	has_outer_border(false),
	has_inner_border(false),
	optional_border(nullptr),
	use_only_optional(false),
	randomize(true),
	total_chance(0) {
	////
}

GroundBrush::~GroundBrush() {
}

bool GroundBrush::load(pugi::xml_node node, std::vector<std::string>& warnings) {
	return GroundBrushLoader::load(*this, node, warnings);
}

void GroundBrush::undraw(BaseMap* map, Tile* tile) {
	ASSERT(tile);
	if (tile->hasGround() && tile->ground->getGroundBrush() == this) {
		tile->ground = nullptr;
	}
}

void GroundBrush::draw(BaseMap* map, Tile* tile, void* parameter) {
	ASSERT(tile);
	if (border_items.empty()) {
		return;
	}

	if (parameter != nullptr) {
		std::pair<bool, GroundBrush*>& param = *reinterpret_cast<std::pair<bool, GroundBrush*>*>(parameter);
		GroundBrush* other = tile->getGroundBrush();
		if (param.first) { // Volatile? :)
			if (other != nullptr) {
				return;
			}
		} else if (other != param.second) {
			return;
		}
	}
	int chance = random(1, total_chance);
	uint16_t id = 0;
	for (const auto& item_block : border_items) {
		if (chance < item_block.chance) {
			id = item_block.id;
			break;
		}
	}
	if (id == 0) {
		id = border_items.front().id;
	}

	TerrainPlacement::placeBrushItem(*tile, id);
}

const GroundBrush::BorderBlock* GroundBrush::getBrushTo(GroundBrush* first, GroundBrush* second) {
	return getBrushTo(first, second, first ? &first->borders : nullptr, second ? &second->borders : nullptr);
}

const GroundBrush::BorderBlock* GroundBrush::getBrushTo(
	GroundBrush* first, GroundBrush* second, const BorderBlocks* first_blocks, const BorderBlocks* second_blocks
) {
	if (first) {
		if (second) {
			if (first->getZ() < second->getZ() && second->hasOuterBorder()) {
				if (first->hasInnerBorder()) {
					for (const auto& bb : *first_blocks) {
						if (!bb->outer && bb->matches(second->getID())) {
							return bb.get();
						}
					}
				}
				for (const auto& bb : *second_blocks) {
					if (bb->outer && bb->matches(first->getID())) {
						return bb.get();
					}
				}
			} else if (first->hasInnerBorder()) {
				for (const auto& bb : *first_blocks) {
					if (!bb->outer && bb->matches(second->getID())) {
						return bb.get();
					}
				}
			}
		} else if (first->hasInnerZilchBorder()) {
			for (const auto& bb : *first_blocks) {
				if (bb->outer) {
					continue;
				} else if (bb->to == 0) {
					return bb.get();
				}
			}
		}
	} else if (second && second->hasOuterZilchBorder()) {
		for (const auto& bb : *second_blocks) {
			if (!bb->outer) {
				continue;
			} else if (bb->to == 0) {
				return bb.get();
			}
		}
	}
	return nullptr;
}

inline GroundBrush* extractGroundBrushFromTile(BaseMap* map, uint32_t x, uint32_t y, uint32_t z) {
	Tile* t = map->getTile(x, y, z);
	return t ? t->getGroundBrush() : nullptr;
}

void GroundBrush::doBorders(BaseMap* map, Tile* tile, const GroundBorderVariantSelection* variant) {
	GroundBorderCalculator::calculate(map, tile, variant);
}

std::optional<size_t> GroundBrush::findBorderVariant(std::string_view name) const {
	const auto found = std::ranges::find(border_variants, name, &BorderVariant::name);
	if (found == border_variants.end()) {
		return std::nullopt;
	}
	return static_cast<size_t>(std::ranges::distance(border_variants.begin(), found));
}

const GroundBrush::BorderBlocks& GroundBrush::getBorderSet(std::optional<size_t> variant) const {
	if (variant && *variant < border_variants.size()) {
		return border_variants[*variant].borders;
	}
	return borders;
}

void GroundBrush::rebuildBorderVariantIds() {
	// `replaced`: also the items specific cases replace. A variant's replacement targets mark it
	// (the variant emits them); the default set's do not, or a variant piece the default set only
	// replaces would never count for that variant.
	const auto collect = [](const BorderBlocks& blocks, bool replaced) {
		std::vector<uint32_t> ids;
		for (const auto& block : blocks) {
			if (block->autoborder) {
				for (const uint32_t id : block->autoborder->tiles) {
					if (id != 0) {
						ids.push_back(id);
					}
				}
			}
			for (const auto& specific : block->specific_cases) {
				if (replaced && specific->to_replace_id != 0) {
					ids.push_back(specific->to_replace_id);
				}
				if (specific->with_id != 0) {
					ids.push_back(specific->with_id);
				}
			}
		}
		NormalizeBorderIds(ids);
		return ids;
	};
	border_variant_ids.default_ids = collect(borders, false);
	border_variant_ids.variant_ids.clear();
	for (const BorderVariant& variant : border_variants) {
		border_variant_ids.variant_ids.push_back(collect(variant.borders, true));
	}
}
void GroundBrush::getRelatedItems(std::vector<uint16_t>& items) {
	for (const auto& item_block : border_items) {
		if (item_block.id != 0) {
			items.push_back(item_block.id);
		}
	}

	const auto add_blocks = [&items](const BorderBlocks& blocks) {
		for (const auto& bb : blocks) {
			if (bb->autoborder) {
				for (uint32_t tile_id : bb->autoborder->tiles) {
					if (tile_id != 0) {
						items.push_back(static_cast<uint16_t>(tile_id));
					}
				}
			}
			for (const auto& sc : bb->specific_cases) {
				if (sc->to_replace_id != 0) {
					items.push_back(sc->to_replace_id);
				}
				if (sc->with_id != 0) {
					items.push_back(sc->with_id);
				}
			}
		}
	};
	add_blocks(borders);
	for (const BorderVariant& variant : border_variants) {
		add_blocks(variant.borders);
	}
}

bool GroundBrush::ownsBorderItem(uint32_t item_id) const {
	if (item_id == 0) {
		return false;
	}
	const auto in_border = [item_id](const AutoBorder* border) {
		return border && std::ranges::find(border->tiles, item_id) != border->tiles.end();
	};
	if (in_border(optional_border)) {
		return true;
	}
	const auto in_blocks = [&in_border, item_id](const BorderBlocks& blocks) {
		for (const auto& block : blocks) {
			if (in_border(block->autoborder)) {
				return true;
			}
			for (const auto& specific : block->specific_cases) {
				if (specific->to_replace_id == item_id || specific->with_id == item_id) {
					return true;
				}
			}
		}
		return false;
	};
	if (in_blocks(borders)) {
		return true;
	}
	for (const BorderVariant& variant : border_variants) {
		if (in_blocks(variant.borders)) {
			return true;
		}
	}
	return false;
}
