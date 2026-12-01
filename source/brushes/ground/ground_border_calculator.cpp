//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "brushes/ground/ground_border_calculator.h"
#include "brushes/ground/ground_border_placement.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/ground/auto_border.h"
#include "map/basemap.h"
#include "map/tile.h"
#include "map/tile_operations.h"
#include "game/item.h"
#include "item_definitions/core/item_definition_store.h"
#include <array>
#include <algorithm>
#include <initializer_list>
#include <optional>

namespace {

	[[nodiscard]] bool matchesSpecificCandidate(const Item& candidate, const GroundBrush::SpecificCaseBlock& block) {
		if (block.match_group > 0 &&
			candidate.getBorderGroup() == block.match_group &&
			candidate.getBorderAlignment() == block.group_match_alignment) {
			return true;
		}
		return std::ranges::find(block.items_to_match, candidate.getID()) != block.items_to_match.end();
	}

	[[nodiscard]] uint32_t countSpecificMatches(const Tile& tile, const GroundBrush::SpecificCaseBlock& block) {
		uint32_t matches = 0;
		if (tile.ground && tile.ground->isBorder() && !tile.ground->isInvalidOTBMItem()) {
			if (matchesSpecificCandidate(*tile.ground, block)) {
				++matches;
			}
		}
		for (const auto& item : tile.items) {
			if (!item->isBorder()) {
				break;
			}
			if (matchesSpecificCandidate(*item, block)) {
				++matches;
			}
		}
		return matches;
	}

	void applySpecificCase(Tile* tile, const GroundBrush::SpecificCaseBlock& specificCaseBlock) {
		auto& tileItems = tile->items;
		auto it = tileItems.begin();

		// if delete_all mode, consider the border replaced
		bool replaced = specificCaseBlock.delete_all;
		std::optional<uint16_t> pending_overlay_border;

		if (tile->ground && tile->ground->isBorder() && !tile->ground->isInvalidOTBMItem()) {
			const uint16_t ground_id = tile->ground->getID();
			const uint16_t ground_base_id = tile->ground->borderBaseGroundId();
			const bool ground_matched = matchesSpecificCandidate(*tile->ground, specificCaseBlock);
			const ItemDefinitionView with_def = g_item_definitions.get(specificCaseBlock.with_id);
			const auto action = rme::brushes::ground::DecideSpecificGroundBorderAction(
				ground_matched,
				replaced,
				ground_id == specificCaseBlock.to_replace_id,
				with_def && with_def.isGroundTile(),
				specificCaseBlock.delete_all,
				specificCaseBlock.keepBorder,
				ground_base_id
			);

			switch (action) {
				case rme::brushes::ground::SpecificGroundAction::ReplaceGroundId:
					tile->ground->setID(specificCaseBlock.with_id);
					replaced = true;
					break;
				case rme::brushes::ground::SpecificGroundAction::RestoreBaseAndInsertOverlay: {
					if (ground_base_id != 0) {
						tile->ground->setID(ground_base_id);
					}
					const bool already_present = std::ranges::any_of(tileItems, [&](const auto& existing) {
						return existing && existing->getID() == specificCaseBlock.with_id;
					});
					if (!already_present) {
						pending_overlay_border = specificCaseBlock.with_id;
					}
					replaced = true;
					break;
				}
				case rme::brushes::ground::SpecificGroundAction::RestoreBaseGround:
					tile->ground->setID(ground_base_id);
					break;
				case rme::brushes::ground::SpecificGroundAction::None:
					break;
			}
		}

		while (it != tileItems.end()) {
			Item* item = it->get();
			if (!item->isBorder()) {
				++it;
				continue;
			}

			bool inc = true;
			for (uint16_t matchId : specificCaseBlock.items_to_match) {
				if (item->getID() == matchId) {
					if (!replaced && item->getID() == specificCaseBlock.to_replace_id) {
						// replace the matching border, delete everything else
						item->setID(specificCaseBlock.with_id);
						replaced = true;
					} else {
						if (specificCaseBlock.delete_all || !specificCaseBlock.keepBorder) {
							it = tileItems.erase(it);
							inc = false;
							break;
						}
					}
				}
			}

			if (inc) {
				++it;
			}
		}

		if (pending_overlay_border) {
			TileOperations::addBorderItem(tile, Item::Create(*pending_overlay_border));
		}
		TileOperations::update(tile);
	}

} // namespace

void GroundBorderCalculator::calculate(BaseMap* map, Tile* tile) {
	static const auto extractGroundBrushFromTile = [](BaseMap* map, int x, int y, int z) -> GroundBrush* {
		Tile* tile = map->getTile(x, y, z);
		if (tile) {
			return tile->getGroundBrush();
		}
		return nullptr;
	};

	ASSERT(tile);

	GroundBrush* borderBrush;
	if (tile->ground) {
		borderBrush = tile->ground->getGroundBrush();
	} else {
		borderBrush = nullptr;
	}

	const Position& position = tile->getPosition();
	int x = position.x;
	int y = position.y;
	int z = position.z;

	// Pair of visited / what border type
	std::pair<bool, GroundBrush*> neighbours[8] = {
		{ false, nullptr }, { false, nullptr }, { false, nullptr }, { false, nullptr }, { false, nullptr }, { false, nullptr }, { false, nullptr }, { false, nullptr }
	};

	static constexpr std::array<std::pair<int32_t, int32_t>, 8> offsets = { { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } } };

	for (size_t i = 0; i < offsets.size(); ++i) {
		const auto& [dx, dy] = offsets[i];

		int nx = x + dx;
		int ny = y + dy;

		neighbours[i] = { false, extractGroundBrushFromTile(map, nx, ny, z) };
	}

	static std::vector<const GroundBrush::BorderBlock*> specificList;
	specificList.clear();

	std::vector<GroundBrush::BorderCluster> borderList;
	for (int32_t i = 0; i < 8; ++i) {
		auto& [visited, other] = neighbours[i];
		if (visited) {
			continue;
		}

		if (borderBrush) {
			if (other) {
				if (other->getID() == borderBrush->getID()) {
					continue;
				}

				if (other->hasOuterBorder() || borderBrush->hasInnerBorder()) {
					bool only_mountain = false;
					if (/*!borderBrush->hasInnerBorder() && */ (other->friendOf(borderBrush) || borderBrush->friendOf(other))) {
						if (!other->hasOptionalBorder()) {
							continue;
						}
						only_mountain = true;
					}

					uint32_t tiledata = 0;
					for (int32_t j = i; j < 8; ++j) {
						auto& [other_visited, other_brush] = neighbours[j];
						if (!other_visited && other_brush && other_brush->getID() == other->getID()) {
							other_visited = true;
							tiledata |= 1 << j;
						}
					}

					if (tiledata != 0) {
						// Add mountain if appropriate!
						if (other->hasOptionalBorder() && tile->hasOptionalBorder()) {
							GroundBrush::BorderCluster borderCluster;
							borderCluster.alignment = tiledata;
							borderCluster.z = 0x7FFFFFFF; // Above all other borders
							borderCluster.border = other->optional_border;

							borderList.push_back(borderCluster);
							if (other->useSoloOptionalBorder()) {
								only_mountain = true;
							}
						}

						if (!only_mountain) {
							const GroundBrush::BorderBlock* borderBlock = GroundBrush::getBrushTo(borderBrush, other);
							if (borderBlock) {
								bool found = false;
								for (GroundBrush::BorderCluster& borderCluster : borderList) {
									if (borderCluster.border == borderBlock->autoborder) {
										borderCluster.alignment |= tiledata;
										if (borderCluster.z < other->getZ()) {
											borderCluster.z = other->getZ();
										}

										if (!borderBlock->specific_cases.empty()) {
											specificList.push_back(borderBlock);
										}

										found = true;
										break;
									}
								}

								if (!found) {
									GroundBrush::BorderCluster borderCluster;
									borderCluster.alignment = tiledata;
									borderCluster.z = other->getZ();
									borderCluster.border = borderBlock->autoborder;

									borderList.push_back(borderCluster);
									if (!borderBlock->specific_cases.empty()) {
										specificList.push_back(borderBlock);
									}
								}
							}
						}
					}
				}
				// Border against nothing (or undefined tile)
				uint32_t tiledata = 0;
				for (int32_t j = i; j < 8; ++j) {
					auto& [other_visited, other_brush] = neighbours[j];
					if (!other_visited && !other_brush) {
						other_visited = true;
						tiledata |= 1 << j;
					}
				}

				if (tiledata != 0) {
					const GroundBrush::BorderBlock* borderBlock = GroundBrush::getBrushTo(borderBrush, nullptr);
					if (borderBlock) {
						if (borderBlock->autoborder) {
							bool found = false;
							for (GroundBrush::BorderCluster& borderCluster : borderList) {
								if (borderCluster.border == borderBlock->autoborder) {
									borderCluster.alignment |= tiledata;
									borderCluster.z = -1000;
									found = true;
									break;
								}
							}

							if (!found) {
								GroundBrush::BorderCluster borderCluster;
								borderCluster.alignment = tiledata;
								borderCluster.z = -1000;
								borderCluster.border = borderBlock->autoborder;
								borderList.push_back(borderCluster);
							}
						}

						if (!borderBlock->specific_cases.empty()) {
							specificList.push_back(borderBlock);
						}
					}
				}
				continue;
			} else {
				// Border against nothing (or undefined tile)
				uint32_t tiledata = 0;
				for (int32_t j = i; j < 8; ++j) {
					auto& [other_visited, other_brush] = neighbours[j];
					if (!other_visited && !other_brush) {
						other_visited = true;
						tiledata |= 1 << j;
					}
				}

				if (tiledata != 0) {
					const GroundBrush::BorderBlock* borderBlock = GroundBrush::getBrushTo(borderBrush, nullptr);
					if (borderBlock) {
						if (borderBlock->autoborder) {
							bool found = false;
							for (GroundBrush::BorderCluster& borderCluster : borderList) {
								if (borderCluster.border == borderBlock->autoborder) {
									borderCluster.alignment |= tiledata;
									borderCluster.z = -1000;
									found = true;
									break;
								}
							}

							if (!found) {
								GroundBrush::BorderCluster borderCluster;
								borderCluster.alignment = tiledata;
								borderCluster.z = -1000;
								borderCluster.border = borderBlock->autoborder;
								borderList.push_back(borderCluster);
							}
						}

						if (!borderBlock->specific_cases.empty()) {
							specificList.push_back(borderBlock);
						}
					}
				}
				continue;
			}
		} else if (other && other->hasOuterZilchBorder()) {
			uint32_t tiledata = 0;
			for (int32_t j = i; j < 8; ++j) {
				auto& [other_visited, other_brush] = neighbours[j];
				if (!other_visited && other_brush && other_brush->getID() == other->getID()) {
					other_visited = true;
					tiledata |= 1 << j;
				}
			}

			if (tiledata != 0) {
				const GroundBrush::BorderBlock* borderBlock = GroundBrush::getBrushTo(nullptr, other);
				if (borderBlock) {
					if (borderBlock->autoborder) {
						bool found = false;
						for (GroundBrush::BorderCluster& borderCluster : borderList) {
							if (borderCluster.border == borderBlock->autoborder) {
								borderCluster.alignment |= tiledata;
								if (borderCluster.z < other->getZ()) {
									borderCluster.z = other->getZ();
								}
								found = true;
								break;
							}
						}

						if (!found) {
							GroundBrush::BorderCluster borderCluster;
							borderCluster.alignment = tiledata;
							borderCluster.z = other->getZ();
							borderCluster.border = borderBlock->autoborder;
							borderList.push_back(borderCluster);
						}
					}

					if (!borderBlock->specific_cases.empty()) {
						specificList.push_back(borderBlock);
					}
				}

				// Add mountain if appropriate!
				if (other->hasOptionalBorder() && tile->hasOptionalBorder()) {
					GroundBrush::BorderCluster borderCluster;
					borderCluster.alignment = tiledata;
					borderCluster.z = 0x7FFFFFFF; // Above all other borders
					borderCluster.border = other->optional_border;

					borderList.push_back(borderCluster);
				} else {
					tile->setOptionalBorder(false);
				}
			}
		}
		// Check tile as done
		visited = true;
	}

	// Clean current borders
	std::erase_if(tile->items, [](const std::unique_ptr<Item>& item) {
		return item->isBorder();
	});

	// Sort borders based on z-order
	std::ranges::sort(borderList, [](const GroundBrush::BorderCluster& a, const GroundBrush::BorderCluster& b) {
		return a.z < b.z;
	});

	std::ranges::sort(specificList);
	auto [first, last] = std::ranges::unique(specificList);
	specificList.erase(first, last);

	TileOperations::cleanBorders(tile);

	while (!borderList.empty()) {
		GroundBrush::BorderCluster& borderCluster = borderList.back();
		if (!borderCluster.border) {
			borderList.pop_back();
			continue;
		}

		uint32_t border_alignment = borderCluster.alignment;

		BorderType directions[4] = {
			static_cast<BorderType>((GroundBrush::border_types[border_alignment] & 0x000000FF) >> 0),
			static_cast<BorderType>((GroundBrush::border_types[border_alignment] & 0x0000FF00) >> 8),
			static_cast<BorderType>((GroundBrush::border_types[border_alignment] & 0x00FF0000) >> 16),
			static_cast<BorderType>((GroundBrush::border_types[border_alignment] & 0xFF000000) >> 24)
		};

		for (int32_t i = 0; i < 4; ++i) {
			BorderType direction = directions[i];
			if (direction == BORDER_NONE) {
				break;
			}

			if (borderCluster.border->tiles[direction] != 0) {
				TileOperations::addBorderItem(tile, Item::Create(borderCluster.border->tiles[direction]));
			} else {
				struct DiagonalComponent {
					BorderType diagonal;
					BorderType h1;
					BorderType h2;
				};
				static constexpr std::array<DiagonalComponent, 4> diagonal_map = { {
					{ NORTHWEST_DIAGONAL, WEST_HORIZONTAL, NORTH_HORIZONTAL },
					{ NORTHEAST_DIAGONAL, EAST_HORIZONTAL, NORTH_HORIZONTAL },
					{ SOUTHWEST_DIAGONAL, SOUTH_HORIZONTAL, WEST_HORIZONTAL },
					{ SOUTHEAST_DIAGONAL, SOUTH_HORIZONTAL, EAST_HORIZONTAL },
				} };

				if (auto it = std::ranges::find_if(diagonal_map, [direction](const auto& d) { return d.diagonal == direction; }); it != diagonal_map.end()) {
					// A border without this diagonal falls back to its two straight
					// pieces, each one if defined (classic RME behaviour). Borders that
					// only define e/s, like the mountain wall, still get a piece at their
					// ne/sw ends instead of nothing.
					for (const BorderType side : { it->h1, it->h2 }) {
						if (borderCluster.border->tiles[side] != 0) {
							TileOperations::addBorderItem(tile, Item::Create(borderCluster.border->tiles[side]));
						}
					}
				}
			}
		}

		borderList.pop_back();
	}

	for (const GroundBrush::BorderBlock* borderBlock : specificList) {
		for (const auto& specificCaseBlockPtr : borderBlock->specific_cases) {
			const GroundBrush::SpecificCaseBlock* specificCaseBlock = specificCaseBlockPtr.get();
			if (countSpecificMatches(*tile, *specificCaseBlock) >= specificCaseBlock->items_to_match.size()) {
				applySpecificCase(tile, *specificCaseBlock);
			}
		}
	}
}
