#ifndef RME_UTIL_NVG_UTILS_H_
#define RME_UTIL_NVG_UTILS_H_

#include "item_definitions/core/item_definition_store.h"
#include "game/item.h"
#include "game/subtype_pattern.h"
#include "ui/gui.h"
#include "ui/icons/ui_sprite_factory.h"
#include "util/composite_bounds.h"
#include "util/rgba_blend.h"
#include "util/ui_tile_animation.h"
#include <nanovg.h>
#include <vector>
#include <algorithm>
#include <memory>
#include <optional>
#include <span>

namespace NvgUtils {

	// Generates RGBA pixel data for a given item ID.
	// Returns a texture ID created in the given NanoVG context.
	// Returns 0 if generation fails.
	inline NVGcolor ToNvColor(const wxColour& c) {
		return nvgRGBA(c.Red(), c.Green(), c.Blue(), c.Alpha());
	}

	// How a subtype selects a sprite pattern.
	using PatternSlot = SubtypePattern::Slot;

	// Slot in the item's pattern grid for a given definition and optional subtype.
	inline PatternSlot GetPatternSlot(const ItemDefinitionView& it, bool is_stackable, std::optional<uint16_t> subtype) {
		if (it && (it.isFluidContainer() || it.isSplash())) {
			return PatternSlot::At(Item::ServerFluidToSpritePattern(subtype.value_or(LIQUID_WATER)));
		}
		if (is_stackable) {
			return subtype.has_value()
				? PatternSlot::At(SubtypePattern::FromCount(*subtype))
				: PatternSlot::Representative();
		}
		return PatternSlot::None();
	}

	// Slot used for the composite image of an item id and optional subtype.
	inline PatternSlot GetCompositeSlot(uint32_t id, std::optional<uint16_t> subtype) {
		const auto it = g_item_definitions.get(id);
		if (!it) {
			return PatternSlot::None();
		}
		return GetPatternSlot(it, it.hasFlag(ItemFlag::Stackable), subtype);
	}

	struct CompositeOptions {
		int frame = 0;
		bool crop_empty_cells = true;
	};

	// Creates a composite RGBA buffer from a GameSprite, for one animation frame.
	// Returns a unique_ptr to the buffer, or nullptr on failure.
	inline std::unique_ptr<uint8_t[]> CreateCompositeRGBA(
		GameSprite& gs,
		int& outW,
		int& outH,
		std::optional<bool> is_stackable_opt = std::nullopt,
		std::optional<uint16_t> subtype_opt = std::nullopt,
		std::optional<ItemDefinitionView> item_def_opt = std::nullopt,
		CompositeOptions options = {}
	) {
		const int frame = (options.frame > 0 && options.frame < gs.frames) ? options.frame : 0;
		ItemDefinitionView it;
		if (item_def_opt.has_value()) {
			it = *item_def_opt;
		} else if (gs.getId() != 0) {
			if (const auto sid = g_item_definitions.findByClientId(gs.getId())) {
				it = g_item_definitions.get(*sid);
			}
		}

		bool is_stackable = false;
		if (is_stackable_opt.has_value()) {
			is_stackable = *is_stackable_opt;
		} else if (it) {
			is_stackable = it.hasFlag(ItemFlag::Stackable);
		}

		int pattern_x = 0;
		int pattern_y = 0;

		const auto slot = GetPatternSlot(it, is_stackable, subtype_opt);
		if (slot.kind == PatternSlot::Kind::Representative) {
			// Palette preview: show a pile only when the sprite has a third pattern column.
			const auto offset = SubtypePattern::Resolve(SubtypePattern::RepresentativeIndex(gs.pattern_x), gs.pattern_x, gs.pattern_y);
			pattern_x = offset.x;
			pattern_y = offset.y;
		} else if (slot.kind == PatternSlot::Kind::Index) {
			const auto offset = SubtypePattern::Resolve(slot.index, gs.pattern_x, gs.pattern_y);
			pattern_x = offset.x;
			pattern_y = offset.y;
		} else if (it && it.hasFlag(ItemFlag::IsHangable) && gs.pattern_x > 1) {
			pattern_x = 1;
		}

		auto buildComposite = [&](int pat_x, int pat_y) -> std::unique_ptr<uint8_t[]> {
			const auto metrics = gs.getPlainLayoutMetrics(-1, pat_x, pat_y, 0, frame);
			const int grid_cols = std::min<int>(gs.width, metrics.num_columns);
			const int grid_rows = std::min<int>(gs.height, metrics.num_rows);
			if (grid_cols <= 0 || grid_rows <= 0 || metrics.total_width <= 0 || metrics.total_height <= 0) {
				outW = 0;
				outH = 0;
				return nullptr;
			}

			struct DecodedPart {
				int w = 0;
				int h = 0;
				ImageDimensions dimensions;
				std::unique_ptr<uint8_t[]> rgba;
			};

			constexpr int pattern_z = 0;
			std::vector<DecodedPart> parts;
			parts.reserve(static_cast<size_t>(gs.layers) * static_cast<size_t>(grid_cols) * static_cast<size_t>(grid_rows));
			std::vector<uint8_t> cell_occupied(static_cast<size_t>(grid_cols) * static_cast<size_t>(grid_rows), 0);

			for (int l = 0; l < gs.layers; ++l) {
				for (int w = 0; w < grid_cols; ++w) {
					for (int h = 0; h < grid_rows; ++h) {
						const int spriteIdx = gs.getIndex(w, h, l, pat_x, pat_y, pattern_z, frame);
						if (spriteIdx < 0 || static_cast<size_t>(spriteIdx) >= gs.spriteList.size() || !gs.spriteList[spriteIdx]) {
							continue;
						}

						auto spriteData = gs.spriteList[spriteIdx]->getRGBAData();
						if (!spriteData) {
							continue;
						}
						const auto dimensions = gs.spriteList[spriteIdx]->getDimensions();
						if (!SpriteComposite::HasVisiblePixels(spriteData.get(), dimensions.pixelCount())) {
							continue;
						}

						cell_occupied[static_cast<size_t>(w) * static_cast<size_t>(grid_rows) + static_cast<size_t>(h)] = 1;
						parts.push_back(DecodedPart {
							.w = w,
							.h = h,
							.dimensions = dimensions,
							.rgba = std::move(spriteData),
						});
					}
				}
			}

			// Multi-tile animated sprites (e.g. energy fields) may leave sub-cells empty on
			// some frames; union cell occupancy across all frames so every frame keeps a
			// consistent crop size instead of shrinking on sparse frames.
			if (options.crop_empty_cells && !parts.empty() && gs.frames > 1 && (grid_cols > 1 || grid_rows > 1)
				&& SpriteComposite::HasEmptyGridCells(grid_cols, grid_rows, cell_occupied)) {
				for (int w = 0; w < grid_cols; ++w) {
					for (int h = 0; h < grid_rows; ++h) {
						const size_t cell_idx = static_cast<size_t>(w) * static_cast<size_t>(grid_rows) + static_cast<size_t>(h);
						if (cell_occupied[cell_idx] != 0) {
							continue;
						}
						for (int f = 0; f < gs.frames && cell_occupied[cell_idx] == 0; ++f) {
							if (f == frame) {
								continue;
							}
							for (int l = 0; l < gs.layers; ++l) {
								const int spriteIdx = gs.getIndex(w, h, l, pat_x, pat_y, pattern_z, f);
								if (spriteIdx < 0 || static_cast<size_t>(spriteIdx) >= gs.spriteList.size() || !gs.spriteList[spriteIdx]) {
									continue;
								}
								auto spriteData = gs.spriteList[spriteIdx]->getRGBAData();
								if (!spriteData) {
									continue;
								}
								const auto dimensions = gs.spriteList[spriteIdx]->getDimensions();
								if (SpriteComposite::HasVisiblePixels(spriteData.get(), dimensions.pixelCount())) {
									cell_occupied[cell_idx] = 1;
									break;
								}
							}
						}
					}
				}
			}

			const SpriteComposite::OccupiedBounds bounds = options.crop_empty_cells
				? SpriteComposite::ComputeOccupiedGridBounds(
					grid_cols, grid_rows, std::span<const int>(metrics.column_widths.data(), static_cast<size_t>(grid_cols)),
					std::span<const int>(metrics.row_heights.data(), static_cast<size_t>(grid_rows)), cell_occupied
				)
				: SpriteComposite::OccupiedBounds {
					.origin_x = 0,
					.origin_y = 0,
					.width = metrics.total_width,
					.height = metrics.total_height,
				};
			if (parts.empty() || bounds.IsEmpty()) {
				outW = 0;
				outH = 0;
				return nullptr;
			}

			outW = bounds.width;
			outH = bounds.height;
			const size_t bufferSize = static_cast<size_t>(outW) * static_cast<size_t>(outH) * 4;
			auto composite = std::make_unique<uint8_t[]>(bufferSize);
			std::fill(composite.get(), composite.get() + bufferSize, 0);

			for (const DecodedPart& part : parts) {
				int part_x = 0;
				for (int column = part.w + 1; column < grid_cols; ++column) {
					part_x += metrics.column_widths[column];
				}
				int part_y = 0;
				for (int row = part.h + 1; row < grid_rows; ++row) {
					part_y += metrics.row_heights[row];
				}
				const int rel_x = part_x - bounds.origin_x;
				const int rel_y = part_y - bounds.origin_y;
				rme::ui::BlendImageOver(
					std::span(composite.get(), bufferSize), outW, outH,
					std::span<const uint8_t>(part.rgba.get(), part.dimensions.pixelCount() * 4),
					part.dimensions.width, part.dimensions.height,
					rel_x, rel_y
				);
			}
			return composite;
		};

		auto result = buildComposite(pattern_x, pattern_y);
		if (!result && (pattern_x != 0 || pattern_y != 0)) {
			result = buildComposite(0, 0);
		}
		return result;
	}

	// Generates RGBA pixel data for a given item ID and optional subtype (fluid / charges / count).
	// Returns a texture ID created in the given NanoVG context.
	// Returns 0 if generation fails.
	// The frame comes from rme::ui::UiSpriteFactory, shared with every UI view.
	inline int CreateItemTexture(NVGcontext* vg, uint32_t id, std::optional<uint16_t> subtype = std::nullopt, int frame = 0) {
		const rme::ui::SpriteFrame& composite = rme::ui::UiSpriteFactory::Item(id, subtype, frame);
		if (!composite || !composite.visible) {
			return 0;
		}
		const int flags = rme::ui::animation::UseSmoothUiSprites() ? 0 : NVG_IMAGE_NEAREST;
		return nvgCreateImageRGBA(vg, composite.width, composite.height, flags, composite.rgba.get());
	}

} // namespace NvgUtils

#endif
