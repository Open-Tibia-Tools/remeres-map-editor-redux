#ifndef RME_UTIL_NVG_UTILS_H_
#define RME_UTIL_NVG_UTILS_H_

#include "item_definitions/core/item_definition_store.h"
#include "game/item.h"
#include "game/subtype_pattern.h"
#include "ui/gui.h"
#include "util/composite_bounds.h"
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

	// Creates a composite RGBA buffer from a GameSprite.
	// Returns a unique_ptr to the buffer, or nullptr on failure.
	inline std::unique_ptr<uint8_t[]> CreateCompositeRGBA(
		GameSprite& gs,
		int& outW,
		int& outH,
		std::optional<bool> is_stackable_opt = std::nullopt,
		std::optional<uint16_t> subtype_opt = std::nullopt,
		std::optional<ItemDefinitionView> item_def_opt = std::nullopt,
		bool crop_empty_cells = true
	) {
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
			const auto metrics = gs.getPlainLayoutMetrics(-1, pat_x, pat_y, 0, 0);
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
			constexpr int frame = 0;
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

			const SpriteComposite::OccupiedBounds bounds = crop_empty_cells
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
				const uint8_t* spriteData = part.rgba.get();

				for (int sy = 0; sy < part.dimensions.height; ++sy) {
					for (int sx = 0; sx < part.dimensions.width; ++sx) {
						const int dy = rel_y + sy;
						const int dx = rel_x + sx;

						if (dx < 0 || dx >= outW || dy < 0 || dy >= outH) {
							continue;
						}

						const int src_idx = (sy * part.dimensions.width + sx) * 4;
						const int dst_idx = (dy * outW + dx) * 4;

						const uint8_t sa = spriteData[src_idx + 3];
						if (sa == 0) {
							continue;
						}

						if (sa == 255) {
							composite[dst_idx + 0] = spriteData[src_idx + 0];
							composite[dst_idx + 1] = spriteData[src_idx + 1];
							composite[dst_idx + 2] = spriteData[src_idx + 2];
							composite[dst_idx + 3] = 255;
						} else {
							const float a = sa / 255.0f;
							const float inv_a = 1.0f - a;
							composite[dst_idx + 0] = static_cast<uint8_t>(spriteData[src_idx + 0] * a + composite[dst_idx + 0] * inv_a);
							composite[dst_idx + 1] = static_cast<uint8_t>(spriteData[src_idx + 1] * a + composite[dst_idx + 1] * inv_a);
							composite[dst_idx + 2] = static_cast<uint8_t>(spriteData[src_idx + 2] * a + composite[dst_idx + 2] * inv_a);
							composite[dst_idx + 3] = std::max(composite[dst_idx + 3], sa);
						}
					}
				}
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
	inline int CreateItemTexture(NVGcontext* vg, uint32_t id, std::optional<uint16_t> subtype = std::nullopt) {
		const auto it = g_item_definitions.get(id);
		GameSprite* gs = it ? dynamic_cast<GameSprite*>(g_gui.gfx.getSprite(it.clientId())) : nullptr;
		if (!gs) {
			return 0;
		}

		int w, h;
		auto composite = CreateCompositeRGBA(*gs, w, h, it.hasFlag(ItemFlag::Stackable), subtype, it);
		if (!composite) {
			return 0;
		}

		return nvgCreateImageRGBA(vg, w, h, NVG_IMAGE_NEAREST, composite.get());
	}

	// Draws a NanoVG texture centered inside [x, y, box_w, box_h] while preserving its aspect ratio.
	inline void DrawAspectFitTexture(NVGcontext* vg, int texture, float x, float y, float box_w, float box_h) {
		if (!vg || texture <= 0 || box_w <= 0.0f || box_h <= 0.0f) {
			return;
		}
		int img_w = 0;
		int img_h = 0;
		nvgImageSize(vg, texture, &img_w, &img_h);
		if (img_w <= 0 || img_h <= 0) {
			return;
		}
		const float scale = std::min(box_w / static_cast<float>(img_w), box_h / static_cast<float>(img_h));
		const float dw = static_cast<float>(img_w) * scale;
		const float dh = static_cast<float>(img_h) * scale;
		const float dx = x + (box_w - dw) * 0.5f;
		const float dy = y + (box_h - dh) * 0.5f;

		nvgBeginPath(vg);
		nvgRect(vg, dx, dy, dw, dh);
		nvgFillPaint(vg, nvgImagePattern(vg, dx, dy, dw, dh, 0.0f, texture, 1.0f));
		nvgFill(vg);
	}

} // namespace NvgUtils

#endif
