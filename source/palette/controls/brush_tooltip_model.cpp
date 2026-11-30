//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "palette/controls/brush_tooltip_model.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace PaletteTooltip {

	namespace {

		constexpr size_t kMaxGroundVariantsShown = 3;
		constexpr size_t kMaxDoodadVariantSlots = 16; // 2 rows x 8 columns max
		constexpr size_t kMaxDoodadComposites = 12;
		constexpr size_t kMaxDoorSlots = 4;
		constexpr size_t kMaxRotateSlots = 8;
		constexpr size_t kMaxFlags = 14;

		[[nodiscard]] std::string_view DecayStatusLabel(DecayStatus status) noexcept {
			switch (status) {
				case DecayStatus::Transforms: return "Transforms";
				case DecayStatus::Vanishes: return "Vanishes";
				case DecayStatus::Loop: return "Loop";
				case DecayStatus::Invalid: return "Invalid";
				case DecayStatus::Unknown:
				case DecayStatus::None:
				default:
					return {};
			}
		}

		[[nodiscard]] std::string FormatDecayFieldValue(
			const DecaySummary& decay,
			size_t decaying_count,
			size_t total_flag_items
		) {
			const std::string_view status_text = DecayStatusLabel(decay.status);
			const std::string duration = FormatCompactDuration(decay.total_duration_seconds);
			if (!status_text.empty()) {
				if (total_flag_items > 1 && decaying_count > 0 && decaying_count < total_flag_items) {
					return std::format("{} ({}/{})", status_text, decaying_count, total_flag_items);
				}
				if (!duration.empty()) {
					return std::format("{} ({})", status_text, duration);
				}
				return std::string(status_text);
			}
			if (total_flag_items <= 1) {
				return duration.empty() ? std::string("Yes") : duration;
			}
			return std::format("{} of {}", decaying_count, total_flag_items);
		}

		void AppendVisualAndDecayFields(
			const ItemVisualFacts& visual,
			const DecaySummary& decay,
			size_t decaying_count,
			size_t total_flag_items,
			std::vector<CardField>& out
		) {
			if (visual.has_light) {
				out.push_back(CardField {
					.label = "Light",
					.value = visual.light_swatch.has_value() ? std::string {} : std::format("Lvl {}", visual.light_intensity),
					.tone = FieldTone::Default,
					.swatch = visual.light_swatch,
				});
			}
			if (visual.has_minimap_color && visual.minimap_color != 0) {
				out.push_back(CardField {
					.label = "Minimap",
					.value = visual.minimap_swatch.has_value() ? std::string {} : std::format("#{}", visual.minimap_color),
					.tone = FieldTone::Default,
					.swatch = visual.minimap_swatch,
				});
			}
			if (decay.status != DecayStatus::None || decaying_count > 0) {
				out.push_back(CardField {
					.label = "Decays",
					.value = FormatDecayFieldValue(decay, decaying_count, total_flag_items),
					.tone = FieldTone::Accent,
				});
			}
		}

		void BuildBrushAttributeGroups(
			const std::optional<ItemFlagFacts>& primary_flags,
			std::span<const ItemFlagFacts> flag_items,
			std::vector<AttributeGroup>& out_groups,
			size_t& out_decaying,
			size_t& out_total_items
		) {
			out_groups.clear();
			out_decaying = 0;
			out_total_items = 0;

			const ItemFlagFacts* main_src = nullptr;
			std::span<const ItemFlagFacts> other_srcs {};
			if (primary_flags.has_value()) {
				main_src = &*primary_flags;
				other_srcs = flag_items;
			} else if (!flag_items.empty()) {
				main_src = &flag_items.front();
				other_srcs = flag_items.subspan(1);
			} else {
				return;
			}

			out_total_items = 1 + other_srcs.size();
			out_decaying = main_src->decays ? 1 : 0;

			const std::vector<std::string_view> all_main = DescribeFlags(*main_src);
			std::vector<std::string_view> main_capped = all_main;
			if (main_capped.size() > kMaxFlags) {
				main_capped.resize(kMaxFlags);
			}

			std::vector<std::string_view> other_flags;
			for (const ItemFlagFacts& item : other_srcs) {
				out_decaying += item.decays ? 1 : 0;
				for (const std::string_view name : DescribeFlags(item)) {
					if (std::ranges::find(all_main, name) == all_main.end()
						&& std::ranges::find(other_flags, name) == other_flags.end()
						&& other_flags.size() < kMaxFlags) {
						other_flags.push_back(name);
					}
				}
			}

			if (other_flags.empty()) {
				out_groups.push_back(AttributeGroup {
					.title = "Attributes",
					.flags = std::move(main_capped),
				});
			} else {
				out_groups.push_back(AttributeGroup {
					.title = "Main brush",
					.flags = std::move(main_capped),
				});
				out_groups.push_back(AttributeGroup {
					.title = "Others",
					.flags = std::move(other_flags),
				});
			}
		}

		void AppendCappedSlots(
			std::span<const uint32_t> ids,
			size_t max_slots,
			std::vector<TileSlot>& out
		) {
			out.clear();
			if (ids.empty() || max_slots == 0) {
				return;
			}
			if (ids.size() <= max_slots) {
				out.reserve(ids.size());
				for (const uint32_t id : ids) {
					out.push_back(TileSlot { .item_id = id });
				}
				return;
			}
			const size_t shown = max_slots - 1;
			out.reserve(max_slots);
			for (size_t i = 0; i < shown; ++i) {
				out.push_back(TileSlot { .item_id = ids[i] });
			}
			out.push_back(TileSlot { .overflow_count = static_cast<uint16_t>(ids.size() - shown) });
		}

		[[nodiscard]] std::optional<SpatialGrid> FinalizeLinearGrid(std::string title, std::vector<TileSlot> slots) {
			if (slots.empty()) {
				return std::nullopt;
			}
			SpatialGrid grid;
			grid.title = std::move(title);
			grid.slots = std::move(slots);
			grid.cols = static_cast<int>(std::min<size_t>(grid.slots.size(), 4));
			grid.rows = (static_cast<int>(grid.slots.size()) + grid.cols - 1) / grid.cols;
			return grid;
		}

		[[nodiscard]] std::optional<SpatialGrid> BuildRotateToGrid(std::span<const uint32_t> rotate_to_ids) {
			if (rotate_to_ids.empty()) {
				return std::nullopt;
			}
			std::vector<TileSlot> slots;
			AppendCappedSlots(rotate_to_ids, kMaxRotateSlots, slots);
			return FinalizeLinearGrid("Rotate to", std::move(slots));
		}

		[[nodiscard]] std::optional<SpatialGrid> BuildDecayToGrid(const DecaySummary& decay) {
			const size_t target_count = decay.target_ids.size() + (decay.terminates_empty ? 1 : 0);
			if (target_count == 0) {
				return std::nullopt;
			}
			std::vector<TileSlot> frames;
			frames.reserve(target_count + (decay.source_item_id != 0 ? 1 : 0));
			if (decay.source_item_id != 0) {
				frames.push_back(TileSlot { .item_id = decay.source_item_id });
			}
			for (const uint32_t id : decay.target_ids) {
				frames.push_back(TileSlot { .item_id = id });
			}
			if (decay.terminates_empty) {
				frames.push_back(TileSlot { .empty_label = "empty" });
			}
			std::vector<TileSlot> preview_slot;
			preview_slot.push_back(frames.front());
			std::optional<SpatialGrid> grid = FinalizeLinearGrid("Decays to", std::move(preview_slot));
			if (grid) {
				grid->animated_frames = std::move(frames);
			}
			return grid;
		}

		void AppendGroundVariantsRow(std::span<const uint32_t> ids, std::vector<TileSlot>& out) {
			out.clear();
			if (ids.empty()) {
				return;
			}
			out.reserve(kMaxGroundVariantsShown + 1);
			for (size_t i = 0; i < kMaxGroundVariantsShown; ++i) {
				if (i < ids.size()) {
					out.push_back(TileSlot { .item_id = ids[i] });
				} else {
					out.push_back(TileSlot { .render_empty_slot = true });
				}
			}
			if (ids.size() > kMaxGroundVariantsShown) {
				out.push_back(TileSlot { .overflow_count = static_cast<uint16_t>(ids.size() - kMaxGroundVariantsShown) });
			} else {
				out.push_back(TileSlot { .render_empty_slot = true });
			}
		}

		[[nodiscard]] int ComputeDoodadItemColumns(size_t count) noexcept {
			if (count <= 2) {
				return 2;
			}
			if (count <= 4) {
				return 4;
			}
			if (count <= 6) {
				return 6;
			}
			return 8;
		}

		void AppendDoodadItemsGrid(std::span<const uint32_t> ids, int& out_cols, std::vector<TileSlot>& out) {
			out.clear();
			out_cols = 2;
			if (ids.empty()) {
				return;
			}
			out_cols = ComputeDoodadItemColumns(ids.size());
			const size_t cols = static_cast<size_t>(out_cols);
			if (ids.size() <= kMaxDoodadVariantSlots) {
				const size_t rows = (ids.size() + cols - 1) / cols;
				const size_t total = rows * cols;
				out.reserve(total);
				for (const uint32_t id : ids) {
					out.push_back(TileSlot { .item_id = id });
				}
				while (out.size() < total) {
					out.push_back(TileSlot { .render_empty_slot = true });
				}
				return;
			}

			const size_t shown = kMaxDoodadVariantSlots - 1;
			out.reserve(kMaxDoodadVariantSlots);
			for (size_t i = 0; i < shown; ++i) {
				out.push_back(TileSlot { .item_id = ids[i] });
			}
			out.push_back(TileSlot { .overflow_count = static_cast<uint16_t>(ids.size() - shown) });
		}

		struct CompositeBoundsF {
			float min_x = 0.0f;
			float min_y = 0.0f;
			float width = 1.0f;
			float height = 1.0f;
		};

		[[nodiscard]] CompositeBoundsF ComputeCompositeBoundsF(const DoodadCompositeInput& comp) noexcept {
			bool has_any = false;
			float min_x = 0.0f;
			float min_y = 0.0f;
			float max_x = 1.0f;
			float max_y = 1.0f;
			for (const CompositeCell& cell : comp.cells) {
				if (cell.item_id == 0) {
					continue;
				}
				const float sx = static_cast<float>(std::max(1, cell.span_x));
				const float sy = static_cast<float>(std::max(1, cell.span_y));
				const float left = static_cast<float>(cell.x) - (sx - 1.0f) - static_cast<float>(cell.offset_x) / 32.0f;
				const float top = static_cast<float>(cell.y) - (sy - 1.0f) - static_cast<float>(cell.offset_y) / 32.0f;
				const float right = left + sx;
				const float bottom = top + sy;
				if (!has_any) {
					min_x = left;
					min_y = top;
					max_x = right;
					max_y = bottom;
					has_any = true;
				} else {
					min_x = std::min(min_x, left);
					min_y = std::min(min_y, top);
					max_x = std::max(max_x, right);
					max_y = std::max(max_y, bottom);
				}
			}
			if (!has_any) {
				return {};
			}
			return CompositeBoundsF {
				.min_x = min_x,
				.min_y = min_y,
				.width = std::max(1.0f, max_x - min_x),
				.height = std::max(1.0f, max_y - min_y),
			};
		}

		[[nodiscard]] std::pair<int, int> ComputeCompositeSize(const DoodadCompositeInput& comp) noexcept {
			const CompositeBoundsF b = ComputeCompositeBoundsF(comp);
			return {
				std::max(1, static_cast<int>(std::ceil(b.width))),
				std::max(1, static_cast<int>(std::ceil(b.height))),
			};
		}

		[[nodiscard]] DoodadCompositeInput NormalizeCompositeCells(const DoodadCompositeInput& comp) {
			DoodadCompositeInput norm;
			norm.alternative_index = comp.alternative_index;
			int min_x = 0;
			int min_y = 0;
			bool has_valid = false;
			for (const CompositeCell& c : comp.cells) {
				if (c.item_id == 0) {
					continue;
				}
				const int sx = std::max(1, c.span_x);
				const int sy = std::max(1, c.span_y);
				// Upper floors (z < 0) project upward-left by (-z, -z) in Tibia screen space.
				const int proj_x = c.x + c.z;
				const int proj_y = c.y + c.z;
				const int left = proj_x - (sx - 1);
				const int top = proj_y - (sy - 1);
				if (!has_valid) {
					min_x = left;
					min_y = top;
					has_valid = true;
				} else {
					min_x = std::min(min_x, left);
					min_y = std::min(min_y, top);
				}
			}
			if (!has_valid) {
				return norm;
			}
			norm.cells.reserve(comp.cells.size());
			for (const CompositeCell& c : comp.cells) {
				if (c.item_id != 0) {
					norm.cells.push_back(CompositeCell {
						.x = (c.x + c.z) - min_x,
						.y = (c.y + c.z) - min_y,
						.item_id = c.item_id,
						.span_x = std::max(1, c.span_x),
						.span_y = std::max(1, c.span_y),
						.z = c.z,
						.offset_x = c.offset_x,
						.offset_y = c.offset_y,
					});
				}
			}
			// Draw lower floors (larger z) first, then NW-to-SE Painter's diagonal order within each floor.
			std::ranges::stable_sort(norm.cells, [](const CompositeCell& a, const CompositeCell& b) {
				if (a.z != b.z) {
					return a.z > b.z;
				}
				const int da = a.x + a.y;
				const int db = b.x + b.y;
				if (da != db) {
					return da < db;
				}
				if (a.y != b.y) {
					return a.y < b.y;
				}
				return a.x < b.x;
			});
			return norm;
		}

		bool AnyNonZero(std::span<const uint32_t> ids) noexcept {
			return std::ranges::any_of(ids, [](uint32_t id) { return id != 0; });
		}

		[[nodiscard]] bool HasDiagCorners(const std::array<uint32_t, 13>& tiles) noexcept {
			return tiles[9] != 0 || tiles[10] != 0 || tiles[11] != 0 || tiles[12] != 0;
		}

		[[nodiscard]] bool HasInnerCorners(const std::array<uint32_t, 13>& tiles) noexcept {
			return tiles[5] != 0 || tiles[6] != 0 || tiles[7] != 0 || tiles[8] != 0;
		}

		[[nodiscard]] TileSlot MakeBorderSlot(uint32_t item_id, std::string_view tag, TagAnchor anchor, bool render_empty = true) noexcept {
			if (item_id == 0) {
				return TileSlot { .render_empty_slot = render_empty };
			}
			return TileSlot { .item_id = item_id, .tag = tag, .tag_anchor = anchor };
		}

		SpatialGrid Build3x3BorderGrid(
			std::string title,
			const std::array<uint32_t, 13>& tiles,
			uint32_t center_item_id,
			std::string_view center_tag,
			bool render_empty_center,
			bool prefer_inner_corners,
			bool align_outer = true
		) {
			SpatialGrid grid;
			grid.title = std::move(title);
			grid.cols = 3;
			grid.rows = 3;
			const TileSlot center_slot = MakeBorderSlot(
				center_item_id,
				center_item_id != 0 ? center_tag : std::string_view {},
				TagAnchor::TopLeft,
				render_empty_center
			);

			if (!align_outer) {
				// Inner borders (align="inner") sit along the brush island's own perimeter: [NW,N,NE / W,Base,E / SW,S,SE].
				const bool use_inner = !HasDiagCorners(tiles) && HasInnerCorners(tiles);
				grid.slots = {
					use_inner ? MakeBorderSlot(tiles[5], "CNW", TagAnchor::TopLeft) : MakeBorderSlot(tiles[9], "NW", TagAnchor::TopLeft),
					MakeBorderSlot(tiles[1], "N", TagAnchor::TopLeft),
					use_inner ? MakeBorderSlot(tiles[6], "CNE", TagAnchor::TopRight) : MakeBorderSlot(tiles[10], "NE", TagAnchor::TopRight),
					MakeBorderSlot(tiles[4], "W", TagAnchor::TopLeft),
					center_slot,
					MakeBorderSlot(tiles[2], "E", TagAnchor::TopRight),
					use_inner ? MakeBorderSlot(tiles[7], "CSW", TagAnchor::BottomLeft) : MakeBorderSlot(tiles[12], "SW", TagAnchor::BottomLeft),
					MakeBorderSlot(tiles[3], "S", TagAnchor::BottomLeft),
					use_inner ? MakeBorderSlot(tiles[8], "CSE", TagAnchor::BottomRight) : MakeBorderSlot(tiles[11], "SE", TagAnchor::BottomRight),
				};
				return grid;
			}

			// Outer borders (align="outer") extend onto neighbor tiles facing Base (SE/S/SW on top, E/Base/W middle, NE/N/NW bottom).
			// For ground/carpet brushes, C** corners form the compact rounded perimeter; Optional Border prefers D** diagonals.
			const bool use_inner = prefer_inner_corners
				? (HasInnerCorners(tiles) || !HasDiagCorners(tiles))
				: (!HasDiagCorners(tiles) && HasInnerCorners(tiles));
			const TileSlot tl = use_inner
				? MakeBorderSlot(tiles[8], "CSE", TagAnchor::TopLeft)
				: MakeBorderSlot(tiles[11], "SE", TagAnchor::TopLeft);
			const TileSlot tr = use_inner
				? MakeBorderSlot(tiles[7], "CSW", TagAnchor::TopRight)
				: MakeBorderSlot(tiles[12], "SW", TagAnchor::TopRight);
			const TileSlot bl = use_inner
				? MakeBorderSlot(tiles[6], "CNE", TagAnchor::BottomLeft)
				: MakeBorderSlot(tiles[10], "NE", TagAnchor::BottomLeft);
			const TileSlot br = use_inner
				? MakeBorderSlot(tiles[5], "CNW", TagAnchor::BottomRight)
				: MakeBorderSlot(tiles[9], "NW", TagAnchor::BottomRight);

			grid.slots = {
				tl,
				MakeBorderSlot(tiles[3], "S", TagAnchor::TopLeft),
				tr,
				MakeBorderSlot(tiles[2], "E", TagAnchor::TopLeft),
				center_slot,
				MakeBorderSlot(tiles[4], "W", TagAnchor::TopRight),
				bl,
				MakeBorderSlot(tiles[1], "N", TagAnchor::BottomLeft),
				br,
			};
			return grid;
		}

		std::optional<SpatialGrid> BuildSideCornersGrid(const std::array<uint32_t, 13>& tiles, bool align_outer = true) {
			struct CornerSpec {
				size_t index;
				std::string_view tag;
				TagAnchor anchor;
			};
			static constexpr std::array<CornerSpec, 4> diag_corners { {
				{ 11, "SE", TagAnchor::TopLeft },
				{ 12, "SW", TagAnchor::TopRight },
				{ 10, "NE", TagAnchor::BottomLeft },
				{ 9, "NW", TagAnchor::BottomRight },
			} };
			static constexpr std::array<CornerSpec, 4> inner_corners { {
				{ 5, "CNW", TagAnchor::TopLeft },
				{ 6, "CNE", TagAnchor::TopRight },
				{ 7, "CSW", TagAnchor::BottomLeft },
				{ 8, "CSE", TagAnchor::BottomRight },
			} };
			if (!HasInnerCorners(tiles)) {
				return std::nullopt;
			}

			SpatialGrid grid;
			grid.cols = 1;
			grid.rows = 4;
			grid.dock_right_of_previous = true;
			grid.fit_to_previous_height = true;
			if (!HasDiagCorners(tiles)) {
				// Only C** corners exist and already sit in the 3x3 perimeter; show 4 empty wells in the side column.
				grid.slots.assign(4, TileSlot { .render_empty_slot = true });
				return grid;
			}

			const auto& specs = align_outer ? diag_corners : inner_corners;
			for (const auto& c : specs) {
				grid.slots.push_back(MakeBorderSlot(tiles[c.index], c.tag, c.anchor));
			}
			return grid;
		}

		[[nodiscard]] bool HasWallCornerOrPole(const std::array<uint32_t, 17>& wall_alignments) noexcept {
			return wall_alignments[0] != 0 || wall_alignments[3] != 0 || wall_alignments[5] != 0
				|| wall_alignments[10] != 0 || wall_alignments[12] != 0;
		}

		[[nodiscard]] std::optional<DoodadCompositeInput> BuildWallLayoutComposite(
			const std::array<uint32_t, 17>& wall_alignments,
			const std::array<SpriteSpan, 17>& spans
		) {
			if (!HasWallCornerOrPole(wall_alignments)) {
				return std::nullopt;
			}
			// Perimeter of a hollow 3x3 closed room following WallBrush full_border_table -> half_border_table fallback.
			struct RoomSlotSpec {
				int x;
				int y;
				size_t primary;
				size_t fallback;
			};
			static constexpr std::array<RoomSlotSpec, 8> kRoomPerimeter { {
				{ 0, 0, 12, 0 }, // E|S -> SE diagonal, fallback Pole
				{ 1, 0, 6, 6 },  // W|E -> H
				{ 2, 0, 10, 6 }, // W|S -> SW diagonal, fallback H
				{ 0, 1, 9, 9 },  // N|S -> V
				{ 2, 1, 9, 9 },  // N|S -> V
				{ 0, 2, 5, 9 },  // N|E -> NE diagonal, fallback V
				{ 1, 2, 6, 6 },  // W|E -> H
				{ 2, 2, 3, 3 },  // N|W -> NW diagonal
			} };

			DoodadCompositeInput raw;
			for (const RoomSlotSpec& spec : kRoomPerimeter) {
				const size_t chosen = (wall_alignments[spec.primary] != 0) ? spec.primary : spec.fallback;
				const uint32_t item_id = wall_alignments[chosen];
				if (item_id == 0) {
					continue;
				}
				raw.cells.push_back(CompositeCell {
					.x = spec.x,
					.y = spec.y,
					.item_id = item_id,
					.span_x = std::max(1, spans[chosen].x),
					.span_y = std::max(1, spans[chosen].y),
					.offset_x = spans[chosen].offset_x,
					.offset_y = spans[chosen].offset_y,
				});
			}
			if (raw.cells.empty()) {
				return std::nullopt;
			}
			return NormalizeCompositeCells(raw);
		}

		[[nodiscard]] std::optional<SpatialGrid> BuildWallLinearGrid(const std::array<uint32_t, 17>& wall_alignments) {
			struct AlignmentSpec {
				size_t index;
				std::string_view tag;
			};
			static constexpr std::array<AlignmentSpec, 3> kLinearSpecs { {
				{ 6, "H" },
				{ 9, "V" },
				{ 16, "" },
			} };

			std::vector<TileSlot> slots;
			for (const AlignmentSpec& spec : kLinearSpecs) {
				if (wall_alignments[spec.index] != 0) {
					slots.push_back(MakeBorderSlot(wall_alignments[spec.index], spec.tag, TagAnchor::TopLeft));
				}
			}
			return FinalizeLinearGrid("Wall Pieces", std::move(slots));
		}

		std::optional<SpatialGrid> BuildCarpetGrid(const std::array<uint32_t, 14>& carpet) {
			if (!AnyNonZero(carpet)) {
				return std::nullopt;
			}
			std::array<uint32_t, 13> border_part {};
			std::copy_n(carpet.begin(), 13, border_part.begin());

			const bool has_ns = (carpet[1] != 0 || carpet[3] != 0);
			const bool has_ew = (carpet[2] != 0 || carpet[4] != 0);
			if (!HasDiagCorners(border_part) && HasInnerCorners(border_part)) {
				if (has_ns && !has_ew) {
					// Horizontal 3x2 strip carpet (e.g. horizontal table-carpets) without dummy center.
					SpatialGrid grid;
					grid.title = "Carpet Layout";
					grid.cols = 3;
					grid.rows = 2;
					grid.slots = {
						MakeBorderSlot(carpet[8], "CSE", TagAnchor::TopLeft),  MakeBorderSlot(carpet[3], "S", TagAnchor::TopLeft),
						MakeBorderSlot(carpet[7], "CSW", TagAnchor::TopRight), MakeBorderSlot(carpet[6], "CNE", TagAnchor::BottomLeft),
						MakeBorderSlot(carpet[1], "N", TagAnchor::BottomLeft), MakeBorderSlot(carpet[5], "CNW", TagAnchor::BottomRight),
					};
					return grid;
				}
				if (has_ew && !has_ns) {
					// Vertical 2x3 strip carpet (e.g. vertical table-carpets) without dummy center.
					SpatialGrid grid;
					grid.title = "Carpet Layout";
					grid.cols = 2;
					grid.rows = 3;
					grid.slots = {
						MakeBorderSlot(carpet[8], "CSE", TagAnchor::TopLeft),    MakeBorderSlot(carpet[7], "CSW", TagAnchor::TopRight),
						MakeBorderSlot(carpet[2], "E", TagAnchor::TopLeft),      MakeBorderSlot(carpet[4], "W", TagAnchor::TopRight),
						MakeBorderSlot(carpet[6], "CNE", TagAnchor::BottomLeft), MakeBorderSlot(carpet[5], "CNW", TagAnchor::BottomRight),
					};
					return grid;
				}
			}
			return Build3x3BorderGrid("Carpet Layout", border_part, carpet[13], "Ctr", true, true);
		}

		std::optional<SpatialGrid> BuildTableHorizontalGrid(const std::array<uint32_t, 7>& table) {
			if (table[3] == 0 && table[4] == 0 && table[2] == 0) {
				return std::nullopt;
			}
			SpatialGrid grid;
			grid.title = "Table Layout";
			grid.cols = 3;
			grid.rows = 1;
			grid.slots = {
				MakeBorderSlot(table[3], "W", TagAnchor::TopLeft),
				MakeBorderSlot(table[4], "H", TagAnchor::TopLeft),
				MakeBorderSlot(table[2], "E", TagAnchor::TopLeft),
			};
			return grid;
		}

		std::optional<SpatialGrid> BuildTableVerticalGrid(const std::array<uint32_t, 7>& table, bool dock_right) {
			if (table[0] == 0 && table[5] == 0 && table[1] == 0) {
				return std::nullopt;
			}
			SpatialGrid grid;
			if (!dock_right) {
				grid.title = "Table Layout";
			}
			grid.cols = 1;
			grid.rows = 3;
			grid.dock_right_of_previous = dock_right;
			grid.fit_to_previous_height = false;
			grid.slots = {
				MakeBorderSlot(table[0], "N", TagAnchor::TopLeft),
				MakeBorderSlot(table[5], "V", TagAnchor::TopLeft),
				MakeBorderSlot(table[1], "S", TagAnchor::TopLeft),
			};
			return grid;
		}

	} // namespace

	std::string FormatCompactDuration(uint32_t seconds) {
		if (seconds == 0) {
			return {};
		}
		if (seconds < 60) {
			return std::format("{}s", seconds);
		}
		if (seconds < 3600) {
			const uint32_t mins = seconds / 60;
			const uint32_t rem_s = seconds % 60;
			return (rem_s == 0) ? std::format("{}m", mins) : std::format("{}m {}s", mins, rem_s);
		}
		const uint32_t hours = seconds / 3600;
		const uint32_t rem_m = (seconds % 3600) / 60;
		return (rem_m == 0) ? std::format("{}h", hours) : std::format("{}h {}m", hours, rem_m);
	}

	std::string FormatTypeSubtitle(std::string_view kind, uint32_t server_id, uint32_t client_id) {
		std::string id_part;
		if (server_id != 0 && client_id != 0) {
			id_part = std::format("SID {} / CID {}", server_id, client_id);
		} else if (server_id != 0) {
			id_part = std::format("#{}", server_id);
		} else if (client_id != 0) {
			id_part = std::format("CID {}", client_id);
		}
		if (!kind.empty() && !id_part.empty()) {
			return std::format("{}  |  {}", kind, id_part);
		}
		if (!kind.empty()) {
			return std::string(kind);
		}
		return id_part;
	}

	AttributeTone ToneForAttribute(std::string_view label) noexcept {
		if (label == "Walkable" || label == "Moveable") {
			return AttributeTone::Positive;
		}
		if (label == "Unpassable" || label == "Unmovable" || label == "Blocks missiles" || label == "Blocks pathfinder") {
			return AttributeTone::Warning;
		}
		if (label.starts_with("Floor change") || label == "Teleport" || label == "Magic field" || label == "Depot"
			|| label == "Mailbox" || label == "Trash holder" || label == "Bed" || label == "Door"
			|| label == "Podium" || label == "Fluid container" || label == "Container" || label == "Key") {
			return AttributeTone::Accent;
		}
		return AttributeTone::Neutral;
	}

	std::vector<std::string_view> DescribeFlags(const ItemFlagFacts& flags) {
		std::vector<std::string_view> names;
		names.reserve(20);
		names.push_back(flags.unpassable ? "Unpassable" : "Walkable");
		names.push_back(flags.moveable ? "Moveable" : "Unmovable");
		const bool has_directional_floor_change = flags.floor_change_down || flags.floor_change_north
			|| flags.floor_change_south || flags.floor_change_east || flags.floor_change_west;
		const std::pair<bool, std::string_view> prioritized_flags[] = {
			{ flags.pickupable, "Pickupable" },
			{ flags.stackable, "Stackable" },
			{ flags.block_missiles, "Blocks missiles" },
			{ flags.block_pathfinder, "Blocks pathfinder" },
			{ flags.floor_change_down, "Floor change: Down" },
			{ flags.floor_change_north, "Floor change: North" },
			{ flags.floor_change_south, "Floor change: South" },
			{ flags.floor_change_east, "Floor change: East" },
			{ flags.floor_change_west, "Floor change: West" },
			{ !has_directional_floor_change && flags.floor_change, "Floor change" },
			{ flags.is_teleport, "Teleport" },
			{ flags.is_magic_field, "Magic field" },
			{ flags.is_depot, "Depot" },
			{ flags.is_mailbox, "Mailbox" },
			{ flags.is_trash_holder, "Trash holder" },
			{ flags.is_bed, "Bed" },
			{ flags.is_door, "Door" },
			{ flags.is_podium, "Podium" },
			{ flags.is_fluid_container, "Fluid container" },
			{ flags.is_container, "Container" },
			{ flags.is_key, "Key" },
			{ flags.has_elevation, "Has elevation" },
			{ flags.full_tile, "Full tile" },
			{ flags.readable, "Readable" },
			{ flags.writeable, "Writeable" },
			{ flags.force_use, "Force use" },
			{ flags.dist_read, "Distance read" },
			{ flags.rotatable, "Rotatable" },
			{ flags.hangable, "Hangable" },
			{ flags.hook_south, "Hook south" },
			{ flags.hook_east, "Hook east" },
		};
		for (const auto& [set, name] : prioritized_flags) {
			if (set) {
				names.push_back(name);
			}
		}
		return names;
	}

	CardData BuildBrushCardData(const BrushFactsInput& input) {
		CardData card;
		card.title = input.name;
		card.accent = input.accent;
		card.header_item_id = input.primary_item_id;
		card.subtitle = FormatTypeSubtitle(input.kind, input.primary_item_id, input.primary_client_id);

		size_t decaying = 0;
		size_t total_items = 0;
		BuildBrushAttributeGroups(input.primary_flags, input.flag_items, card.attribute_groups, decaying, total_items);
		AppendVisualAndDecayFields(input.visual, input.decay, decaying, total_items, card.left_fields);

		// Spatial grids (auto-detected by populated directional arrays).
		if (input.default_autoborder.has_value()) {
			card.spatial_grids.push_back(Build3x3BorderGrid(
				"Default Autoborder", *input.default_autoborder, input.primary_item_id, "Base", true, true, input.default_autoborder_outer
			));
			if (auto corners = BuildSideCornersGrid(*input.default_autoborder, input.default_autoborder_outer)) {
				card.spatial_grids.push_back(std::move(*corners));
			}
		}
		if (input.optional_border.has_value() && AnyNonZero(*input.optional_border)) {
			card.spatial_grids.push_back(Build3x3BorderGrid("Optional Border", *input.optional_border, 0, {}, false, false));
		}
		if (auto wall_comp = BuildWallLayoutComposite(input.wall_alignments, input.wall_alignment_spans)) {
			card.wall_layout_composite = std::move(wall_comp);
		} else if (auto wall_grid = BuildWallLinearGrid(input.wall_alignments)) {
			card.spatial_grids.push_back(std::move(*wall_grid));
		}
		if (!input.wall_doors.empty()) {
			SpatialGrid doors;
			doors.title = "Doors";
			AppendCappedSlots(input.wall_doors, kMaxDoorSlots, doors.slots);
			doors.cols = static_cast<int>(doors.slots.size());
			doors.rows = 1;
			card.spatial_grids.push_back(std::move(doors));
		}
		if (auto carpet_grid = BuildCarpetGrid(input.carpet_alignments)) {
			const bool strip_carpet = (carpet_grid->cols != 3 || carpet_grid->rows != 3);
			card.spatial_grids.push_back(std::move(*carpet_grid));
			if (!strip_carpet) {
				std::array<uint32_t, 13> carpet_corners {};
				std::copy_n(input.carpet_alignments.begin(), 13, carpet_corners.begin());
				if (auto corners = BuildSideCornersGrid(carpet_corners)) {
					card.spatial_grids.push_back(std::move(*corners));
				}
			}
		}
		auto table_h = BuildTableHorizontalGrid(input.table_alignments);
		const bool has_table_h = table_h.has_value();
		if (table_h) {
			card.spatial_grids.push_back(std::move(*table_h));
		}
		if (auto table_v = BuildTableVerticalGrid(input.table_alignments, has_table_h)) {
			card.spatial_grids.push_back(std::move(*table_v));
		}

		// Variant & doodad composition tiles.
		const bool has_directional_grids = !card.spatial_grids.empty() || card.wall_layout_composite.has_value();
		if (has_directional_grids) {
			if (input.variant_ids.size() > 1) {
				card.variants_title = (input.accent == CardAccent::Ground) ? "Ground Variants" : "Variants";
				AppendGroundVariantsRow(input.variant_ids, card.variant_slots);
				card.variant_cols = 4;
			}
		} else if (!input.doodad_composites.empty()) {
			if (!input.doodad_single_ids.empty()) {
				card.variants_title = "Items";
				AppendDoodadItemsGrid(input.doodad_single_ids, card.variant_cols, card.variant_slots);
			}

			// Deduplicate identical compositions (ignoring XML tile ordering) while preserving order.
			std::vector<DoodadCompositeInput> unique_comps;
			for (const DoodadCompositeInput& comp : input.doodad_composites) {
				DoodadCompositeInput norm = NormalizeCompositeCells(comp);
				if (norm.cells.empty()) {
					continue;
				}
				const bool seen = std::ranges::any_of(unique_comps, [&](const DoodadCompositeInput& existing) {
					if (existing.cells.size() != norm.cells.size()) {
						return false;
					}
					for (size_t i = 0; i < existing.cells.size(); ++i) {
						if (existing.cells[i].x != norm.cells[i].x || existing.cells[i].y != norm.cells[i].y
							|| existing.cells[i].z != norm.cells[i].z || existing.cells[i].item_id != norm.cells[i].item_id
							|| existing.cells[i].span_x != norm.cells[i].span_x || existing.cells[i].span_y != norm.cells[i].span_y) {
							return false;
						}
					}
					return true;
				});
				if (!seen) {
					unique_comps.push_back(std::move(norm));
				}
			}

			// Pack larger multi-tile footprints (e.g. 2x2) ahead of 2x1/1x2 strips so rows align cleanly.
			std::ranges::stable_sort(unique_comps, [](const DoodadCompositeInput& a, const DoodadCompositeInput& b) {
				const auto [aw, ah] = ComputeCompositeSize(a);
				const auto [bw, bh] = ComputeCompositeSize(b);
				return (aw * ah) > (bw * bh);
			});

			const size_t total_comps = unique_comps.size();
			const size_t shown_comps = std::min(total_comps, kMaxDoodadComposites);
			card.composites_title = (shown_comps > 1) ? "Composites" : "Composite";
			card.composites.reserve(shown_comps);
			for (size_t i = 0; i < shown_comps; ++i) {
				card.composites.push_back(std::move(unique_comps[i]));
			}
		} else if (input.variant_ids.size() > 1 || (!input.variant_ids.empty() && input.variant_ids.front() != input.primary_item_id)) {
			card.variants_title = "Items";
			AppendDoodadItemsGrid(input.variant_ids, card.variant_cols, card.variant_slots);
		}

		// Appended after variant/composite detection so it doesn't alter has_directional_grids.
		if (auto rotate_grid = BuildRotateToGrid(input.rotate_to_ids)) {
			card.spatial_grids.push_back(std::move(*rotate_grid));
		}
		if (auto decay_grid = BuildDecayToGrid(input.decay)) {
			card.spatial_grids.push_back(std::move(*decay_grid));
		}

		card.two_column = !card.variant_slots.empty() || card.wall_layout_composite.has_value()
			|| !card.spatial_grids.empty() || !card.composites.empty();
		return card;
	}

	CardData BuildItemCardData(const ItemFactsInput& input) {
		CardData card;
		card.title = input.name.empty() ? std::format("Item {}", input.server_id) : input.name;
		card.subtitle = FormatTypeSubtitle(input.kind, input.server_id, input.client_id);
		card.header_item_id = input.server_id;
		std::vector<std::string_view> flags = DescribeFlags(input.flags);
		if (flags.size() > kMaxFlags) {
			flags.resize(kMaxFlags);
		}
		if (!flags.empty()) {
			card.attribute_groups.push_back(AttributeGroup {
				.title = "Attributes",
				.flags = std::move(flags),
			});
		}
		AppendVisualAndDecayFields(input.visual, input.decay, input.flags.decays ? 1u : 0u, 1u, card.left_fields);
		if (auto rotate_grid = BuildRotateToGrid(input.rotate_to_ids)) {
			card.spatial_grids.push_back(std::move(*rotate_grid));
		}
		if (auto decay_grid = BuildDecayToGrid(input.decay)) {
			card.spatial_grids.push_back(std::move(*decay_grid));
		}
		card.two_column = !card.spatial_grids.empty();
		return card;
	}

	size_t SelectAnimatedFrameIndex(size_t frame_count, uint32_t step) noexcept {
		if (frame_count <= 1) {
			return 0;
		}
		return static_cast<size_t>(step) % frame_count;
	}

	CardLayout ComputeLayout(
		const CardData& card,
		const TextMeasureFn& measure_text,
		float dpi_scale,
		LayoutOptions options
	) {
		const float s = std::max(0.5f, dpi_scale);
		const float tile_px = std::clamp(options.tile_size, 16.0f, 128.0f);
		const float tile_scale = std::clamp(tile_px / 32.0f, 0.85f, 3.0f);
		const float k = s * tile_scale;

		CardTypography typo;
		typo.ui_scale = k;
		typo.title_font = 12.5f * k;
		typo.subtitle_font = 10.5f * k;
		typo.body_font = 10.5f * k;
		typo.section_font = 10.5f * k;
		typo.overflow_font = 11.0f * k;

		const float pad = 10.0f * k;
		const float header_slot_sz = (tile_px + 2.0f) * s;
		const float header_gap = 8.0f * k;

		const float slot_sz = (tile_px + 4.0f) * s;
		const float slot_gap_x = 2.0f * k;
		const float slot_gap_y = 2.0f * k;
		const float tile_cell_h = slot_sz;

		const float header_text_h = card.subtitle.empty() ? (16.0f * k) : (32.0f * k);
		const float header_band_h = std::max(header_slot_sz, header_text_h);
		const float header_slot_y = pad + (header_band_h - header_slot_sz) * 0.5f;
		const float text_top = pad + (header_band_h - header_text_h) * 0.5f;

		CardLayout layout;
		layout.typo = typo;
		layout.padding = pad;
		layout.header_slot = RectF { pad, header_slot_y, header_slot_sz, header_slot_sz };
		layout.title_x = pad + header_slot_sz + header_gap;
		layout.title_y = card.subtitle.empty() ? (pad + header_band_h * 0.5f) : (text_top + 1.0f * k);
		layout.subtitle_y = text_top + 17.0f * k;

		const float title_w = measure_text(card.title, typo.title_font);
		const float sub_w = card.subtitle.empty() ? 0.0f : measure_text(card.subtitle, typo.subtitle_font);
		const float header_w = pad + header_slot_sz + header_gap + std::max(title_w, sub_w) + pad;

		const float swatch_sz = 10.0f * k;
		const float swatch_gap = 5.0f * k;
		const float field_col_gap = 10.0f * k;
		float max_label_w = 0.0f;
		for (const CardField& field : card.left_fields) {
			max_label_w = std::max(max_label_w, measure_text(field.label, typo.body_font));
		}
		const float value_col_offset = max_label_w + field_col_gap;

		float left_content_w = card.two_column ? 0.0f : std::max(0.0f, header_w - pad * 2.0f);
		if (!card.left_fields.empty()) {
			left_content_w = std::max(left_content_w, measure_text("Properties", typo.section_font));
		}
		for (const CardField& field : card.left_fields) {
			const float swatch_w = field.swatch.has_value()
				? (field.value.empty() ? swatch_sz : (swatch_sz + swatch_gap))
				: 0.0f;
			const float value_w = field.value.empty() ? 0.0f : measure_text(field.value, typo.body_font);
			const float row_w = value_col_offset + swatch_w + value_w;
			left_content_w = std::max(left_content_w, row_w);
		}
		const float dot_r = 2.5f * k;
		const float attr_text_indent = 12.0f * k;
		for (const AttributeGroup& group : card.attribute_groups) {
			if (group.flags.empty()) {
				continue;
			}
			left_content_w = std::max(left_content_w, measure_text(group.title, typo.section_font));
			for (const std::string_view flag : group.flags) {
				left_content_w = std::max(left_content_w, attr_text_indent + measure_text(flag, typo.body_font));
			}
		}

		const float min_left_w = card.two_column ? (105.0f * k) : (135.0f * k);
		const float max_left_w = std::max(270.0f * k, pad * 2.0f + header_slot_sz + header_gap + 160.0f * k);
		const float left_col_w = std::clamp(left_content_w, min_left_w, max_left_w);
		layout.divider_y = pad + header_band_h + 8.0f * k;

		// Left Band 1: Properties header + key-value table (Light / Minimap / Decays)
		float left_y = layout.divider_y + 8.0f * k;
		const float value_start_x = pad + value_col_offset;
		if (!card.left_fields.empty()) {
			layout.left_fields_header = PositionedLabel {
				.x = pad,
				.y = left_y,
				.text = "Properties",
			};
			left_y += 16.0f * k;
		}
		for (const CardField& field : card.left_fields) {
			std::optional<RectF> swatch_rect;
			float value_x = value_start_x;
			if (field.swatch.has_value()) {
				swatch_rect = RectF { value_start_x, left_y + 1.5f * k, swatch_sz, swatch_sz };
				value_x = field.value.empty() ? value_start_x : (value_start_x + swatch_sz + swatch_gap);
			}
			layout.left_fields.push_back(PositionedField {
				.label = field.label,
				.value = field.value,
				.label_x = pad,
				.value_x = value_x,
				.y = left_y,
				.tone = field.tone,
				.swatch_rect = swatch_rect,
				.swatch_color = field.swatch,
			});
			left_y += 16.0f * k;
		}

		const float left_after_fields_y = left_y;
		const bool has_nonempty_groups = std::ranges::any_of(card.attribute_groups, [](const AttributeGroup& g) {
			return !g.flags.empty();
		});
		const float band1_left_bottom = card.left_fields.empty()
			? left_after_fields_y
			: (left_after_fields_y + 2.0f * k + 7.0f * k);
		float left_divider_y = left_after_fields_y + 2.0f * k;
		float attr_start_y = has_nonempty_groups ? band1_left_bottom : left_after_fields_y;

		// Right column (auto-detected)
		float right_col_w = 0.0f;
		float right_y = layout.divider_y + 8.0f * k;
		const float col_gap = 20.0f * k;
		const float right_x = pad + left_col_w + col_gap;

		bool has_prev_grid = false;
		float prev_grid_title_y = 0.0f;
		float prev_grid_top_y = 0.0f;
		float prev_grid_w = 0.0f;
		float prev_grid_h = 0.0f;

		auto append_grid_section = [&](
			std::string title,
			int cols,
			std::span<const TileSlot> slots,
			std::span<const TileSlot> animated_frames = {}
		) {
			if (cols <= 0 || slots.empty()) {
				return;
			}
			PositionedSection sec;
			sec.title = std::move(title);
			sec.title_x = right_x;
			sec.title_y = right_y;
			if (!animated_frames.empty()) {
				sec.animated_frames.assign(animated_frames.begin(), animated_frames.end());
			}
			right_y += 16.0f * k;

			const float title_needed_w = sec.title.empty() ? 0.0f : measure_text(sec.title, typo.section_font);
			const int rows = (static_cast<int>(slots.size()) + cols - 1) / cols;
			const float grid_top_y = right_y;
			const float grid_w = cols * slot_sz + std::max(0, cols - 1) * slot_gap_x;
			const float grid_h = rows * tile_cell_h + std::max(0, rows - 1) * slot_gap_y;
			for (size_t i = 0; i < slots.size(); ++i) {
				if (slots[i].IsEmpty()) {
					continue;
				}
				const int col = static_cast<int>(i) % cols;
				const int row = static_cast<int>(i) / cols;
				const float sx = right_x + col * (slot_sz + slot_gap_x);
				const float sy = grid_top_y + row * (tile_cell_h + slot_gap_y);
				sec.slots.push_back(PositionedSlot {
					.slot_rect = RectF { sx, sy, slot_sz, slot_sz },
					.slot = slots[i],
				});
			}
			right_col_w = std::max({right_col_w, title_needed_w, grid_w});

			has_prev_grid = true;
			prev_grid_title_y = sec.title_y;
			prev_grid_top_y = grid_top_y;
			prev_grid_w = grid_w;
			prev_grid_h = grid_h;

			right_y += grid_h + 8.0f * k;
			layout.right_sections.push_back(std::move(sec));
		};

		auto append_docked_side_column = [&](std::string title, std::span<const TileSlot> slots, bool fit_to_previous_height) {
			if (slots.empty() || !has_prev_grid) {
				append_grid_section(std::move(title), 1, slots);
				return;
			}
			const float side_gap = 6.0f * k;
			const float col4_x = right_x + prev_grid_w + side_gap;

			PositionedSection sec;
			sec.title = std::move(title);
			sec.title_x = col4_x;
			sec.title_y = prev_grid_title_y;
			const float title_needed_w = sec.title.empty() ? 0.0f : measure_text(sec.title, typo.section_font);

			if (fit_to_previous_height) {
				const float corner_gap = 2.0f * k;
				const float count_f = static_cast<float>(slots.size());
				const float gaps_total = std::max(0.0f, count_f - 1.0f) * corner_gap;
				const float corner_sz = std::max(12.0f * k, (prev_grid_h - gaps_total) / count_f);
				for (size_t i = 0; i < slots.size(); ++i) {
					if (slots[i].IsEmpty()) {
						continue;
					}
					const float sy = prev_grid_top_y + static_cast<float>(i) * (corner_sz + corner_gap);
					sec.slots.push_back(PositionedSlot {
						.slot_rect = RectF { col4_x, sy, corner_sz, corner_sz },
						.slot = slots[i],
					});
				}
				const float col_h = count_f * corner_sz + gaps_total;
				right_col_w = std::max(right_col_w, (col4_x - right_x) + std::max(corner_sz, title_needed_w));
				right_y = std::max(right_y, prev_grid_top_y + col_h + 8.0f * k);
			} else {
				for (size_t i = 0; i < slots.size(); ++i) {
					if (slots[i].IsEmpty()) {
						continue;
					}
					const float sy = prev_grid_top_y + static_cast<float>(i) * (tile_cell_h + slot_gap_y);
					sec.slots.push_back(PositionedSlot {
						.slot_rect = RectF { col4_x, sy, slot_sz, slot_sz },
						.slot = slots[i],
					});
				}
				const float count_f = static_cast<float>(slots.size());
				const float col_h = count_f * tile_cell_h + std::max(0.0f, count_f - 1.0f) * slot_gap_y;
				right_col_w = std::max(right_col_w, (col4_x - right_x) + std::max(slot_sz, title_needed_w));
				right_y = std::max(right_y, prev_grid_top_y + col_h + 8.0f * k);
			}
			layout.right_sections.push_back(std::move(sec));
		};

		auto append_packed_composites = [&](std::string title, std::span<const DoodadCompositeInput> comps) {
			if (comps.empty()) {
				return;
			}
			PositionedSection sec;
			sec.title = std::move(title);
			sec.title_x = right_x;
			sec.title_y = right_y;
			right_y += 16.0f * k;

			const float sprite_sz = tile_px * s;
			const float frame_inset = 2.0f * s;
			const float comp_gap = 6.0f * k;

			struct PackedBox {
				int c = 0;
				int r = 0;
				int w = 1;
				int h = 1;
				CompositeBoundsF bounds;
				RectF frame;
			};

			int max_w = 1;
			std::vector<PackedBox> packed;
			packed.reserve(comps.size());
			for (const auto& comp : comps) {
				const CompositeBoundsF bounds = ComputeCompositeBoundsF(comp);
				const auto [w, h] = ComputeCompositeSize(comp);
				max_w = std::max(max_w, w);
				packed.push_back(PackedBox { .w = w, .h = h, .bounds = bounds });
			}

			int min_cols = 4;
			if (comps.size() >= 6 && max_w <= 2) {
				min_cols = 8;
			} else if ((comps.size() == 5 && max_w <= 2) || (max_w >= 3 && comps.size() > 1)) {
				min_cols = 6;
			}
			const int pack_cols = std::max(max_w, std::clamp(std::max(min_cols, card.variant_cols), 4, 8));
			std::vector<std::vector<bool>> occupied;
			auto ensure_rows = [&](int needed) {
				while (static_cast<int>(occupied.size()) < needed) {
					occupied.emplace_back(static_cast<size_t>(pack_cols), false);
				}
			};

			for (size_t idx = 0; idx < packed.size(); ++idx) {
				PackedBox& box = packed[idx];
				bool placed = false;
				for (int r = 0; !placed; ++r) {
					ensure_rows(r + box.h);
					for (int c = 0; c <= pack_cols - box.w; ++c) {
						bool free = true;
						for (int dr = 0; dr < box.h && free; ++dr) {
							for (int dc = 0; dc < box.w; ++dc) {
								if (occupied[static_cast<size_t>(r + dr)][static_cast<size_t>(c + dc)]) {
									free = false;
									break;
								}
							}
						}
						if (!free) {
							continue;
						}
						for (int dr = 0; dr < box.h; ++dr) {
							for (int dc = 0; dc < box.w; ++dc) {
								occupied[static_cast<size_t>(r + dr)][static_cast<size_t>(c + dc)] = true;
							}
						}
						box.c = c;
						box.r = r;
						placed = true;
						break;
					}
				}

				const float bw = box.bounds.width * sprite_sz + frame_inset * 2.0f;
				const float bh = box.bounds.height * sprite_sz + frame_inset * 2.0f;
				float bx = right_x;
				float by = right_y;
				for (size_t prev = 0; prev < idx; ++prev) {
					const PackedBox& o = packed[prev];
					const bool rows_overlap = (o.r < box.r + box.h) && (box.r < o.r + o.h);
					const bool cols_overlap = (o.c < box.c + box.w) && (box.c < o.c + o.w);
					if (rows_overlap && (o.c + o.w <= box.c)) {
						bx = std::max(bx, o.frame.x + o.frame.w + comp_gap);
					}
					if (cols_overlap && (o.r + o.h <= box.r)) {
						by = std::max(by, o.frame.y + o.frame.h + comp_gap);
					}
				}
				box.frame = RectF { bx, by, bw, bh };
				sec.group_frames.push_back(box.frame);
			}

			float max_right = right_x + measure_text(sec.title, typo.section_font);
			float max_bottom = right_y;
			for (size_t idx = 0; idx < comps.size(); ++idx) {
				const PackedBox& box = packed[idx];
				const RectF& f = box.frame;
				max_right = std::max(max_right, f.x + f.w);
				max_bottom = std::max(max_bottom, f.y + f.h);
				for (const CompositeCell& cell : comps[idx].cells) {
					if (cell.item_id == 0) {
						continue;
					}
					const float span_x_f = static_cast<float>(std::max(1, cell.span_x));
					const float span_y_f = static_cast<float>(std::max(1, cell.span_y));
					const float rel_x = static_cast<float>(cell.x) - (span_x_f - 1.0f) - static_cast<float>(cell.offset_x) / 32.0f - box.bounds.min_x;
					const float rel_y = static_cast<float>(cell.y) - (span_y_f - 1.0f) - static_cast<float>(cell.offset_y) / 32.0f - box.bounds.min_y;
					const float sx = f.x + frame_inset + rel_x * sprite_sz;
					const float sy = f.y + frame_inset + rel_y * sprite_sz;
					const float sw = span_x_f * sprite_sz;
					const float sh = span_y_f * sprite_sz;
					sec.slots.push_back(PositionedSlot {
						.slot_rect = RectF { sx, sy, sw, sh },
						.slot = TileSlot { .item_id = cell.item_id },
						.flush_in_group = true,
					});
				}
			}

			right_col_w = std::max(right_col_w, max_right - right_x);
			right_y = max_bottom + 8.0f * k;
			layout.right_sections.push_back(std::move(sec));
		};

		if (card.two_column) {
			layout.col_divider_x = pad + left_col_w + col_gap * 0.5f;
			layout.col_divider_top = layout.divider_y + 6.0f * k;

			size_t sg_idx = 0;
			bool band1_is_compact = false;

			if (!card.variant_slots.empty()) {
				const int variant_rows = (card.variant_cols > 0)
					? ((static_cast<int>(card.variant_slots.size()) + card.variant_cols - 1) / card.variant_cols)
					: 0;
				append_grid_section(card.variants_title, card.variant_cols, card.variant_slots);
				band1_is_compact = (variant_rows == 1);
			} else if (card.wall_layout_composite.has_value()) {
				append_packed_composites("Wall Layout", std::span(&*card.wall_layout_composite, 1));
				band1_is_compact = false;
			} else if (!card.spatial_grids.empty()) {
				const SpatialGrid& first = card.spatial_grids[sg_idx++];
				if (first.dock_right_of_previous) {
					append_docked_side_column(first.title, first.slots, first.fit_to_previous_height);
				} else {
					append_grid_section(first.title, first.cols, first.slots, first.animated_frames);
				}
				int band1_max_rows = first.rows;
				while (sg_idx < card.spatial_grids.size() && card.spatial_grids[sg_idx].dock_right_of_previous) {
					const SpatialGrid& docked = card.spatial_grids[sg_idx++];
					append_docked_side_column(docked.title, docked.slots, docked.fit_to_previous_height);
					if (!docked.fit_to_previous_height && static_cast<int>(docked.slots.size()) > 1) {
						band1_max_rows = std::max(band1_max_rows, static_cast<int>(docked.slots.size()));
					}
				}
				band1_is_compact = (band1_max_rows == 1);
			}

			// Keep left Band 2 (divider + Attributes / Main brush) below any single-row Band 1
			// even when the right column ends after that section, matching Band-2 split alignment.
			if (!card.left_fields.empty() && has_nonempty_groups && band1_is_compact) {
				const float band2_y = std::max(band1_left_bottom, right_y);
				right_y = band2_y;
				left_divider_y = band2_y - 7.0f * k;
				attr_start_y = band2_y;
			}

			if (!card.variant_slots.empty() && card.wall_layout_composite.has_value()) {
				append_packed_composites("Wall Layout", std::span(&*card.wall_layout_composite, 1));
			}

			for (; sg_idx < card.spatial_grids.size(); ++sg_idx) {
				const SpatialGrid& sg = card.spatial_grids[sg_idx];
				if (sg.dock_right_of_previous) {
					append_docked_side_column(sg.title, sg.slots, sg.fit_to_previous_height);
				} else {
					append_grid_section(sg.title, sg.cols, sg.slots, sg.animated_frames);
				}
			}
			if (!card.composites.empty()) {
				append_packed_composites(card.composites_title, card.composites);
			}
		}

		// Left Band 2: sunken divider + Attribute groups (positioned after Band-2 alignment)
		if (!card.left_fields.empty() && has_nonempty_groups) {
			layout.left_divider = RectF { pad, left_divider_y, left_col_w, 1.0f };
		}
		left_y = attr_start_y;
		for (size_t gi = 0; gi < card.attribute_groups.size(); ++gi) {
			const AttributeGroup& group = card.attribute_groups[gi];
			if (group.flags.empty()) {
				continue;
			}
			if (gi > 0) {
				left_y += 6.0f * k;
			}
			PositionedAttributeGroup positioned;
			positioned.header = PositionedLabel {
				.x = pad,
				.y = left_y,
				.text = group.title,
			};
			left_y += 16.0f * k;

			positioned.items.reserve(group.flags.size());
			for (const std::string_view flag : group.flags) {
				positioned.items.push_back(PositionedAttribute {
					.dot_cx = pad + 4.0f * k,
					.dot_cy = left_y + 6.0f * k,
					.dot_r = dot_r,
					.text_x = pad + attr_text_indent,
					.y = left_y,
					.label = flag,
					.tone = ToneForAttribute(flag),
				});
				left_y += 14.5f * k;
			}
			layout.attribute_groups.push_back(std::move(positioned));
		}

		const float body_bottom = card.two_column ? std::max(left_y, right_y) : left_y;
		layout.col_divider_bottom = body_bottom - 4.0f * k;

		if (card.two_column) {
			const float natural_w = pad + left_col_w + col_gap + right_col_w + pad;
			layout.width = std::max(header_w, natural_w);
			if (header_w > natural_w) {
				const float shift = (header_w - natural_w) * 0.5f;
				layout.col_divider_x += shift;
				if (layout.left_divider.has_value()) {
					layout.left_divider->w += shift;
				}
				for (PositionedSection& sec : layout.right_sections) {
					sec.title_x += shift;
					for (RectF& frame : sec.group_frames) {
						frame.x += shift;
					}
					for (PositionedSlot& ps : sec.slots) {
						ps.slot_rect.x += shift;
					}
				}
			}
		} else {
			layout.width = std::max(header_w, pad + left_col_w + pad);
			if (layout.left_divider.has_value()) {
				layout.left_divider->w = std::max(left_col_w, layout.width - pad * 2.0f);
			}
		}
		layout.height = std::max(layout.divider_y + 12.0f * k, body_bottom + pad - 2.0f * k);
		return layout;
	}

} // namespace PaletteTooltip
