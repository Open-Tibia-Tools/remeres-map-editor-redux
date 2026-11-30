//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "palette/controls/brush_tooltip_model.h"

#include <algorithm>
#include <format>
#include <utility>

namespace PaletteTooltip {

	namespace {

		constexpr size_t kMaxGroundVariantsShown = 3;
		constexpr size_t kMaxDoodadVariantSlots = 16; // 2 rows x 8 columns max
		constexpr size_t kMaxDoodadComposites = 12;
		constexpr size_t kMaxDoorSlots = 4;
		constexpr size_t kMaxFlags = 14;

		void AppendUniqueFlagUnion(std::span<const ItemFlagFacts> items, std::vector<std::string_view>& out, size_t& out_decaying) {
			out.clear();
			out_decaying = 0;
			for (const ItemFlagFacts& item : items) {
				for (const std::string_view name : DescribeFlags(item)) {
					if (std::ranges::find(out, name) == out.end()) {
						if (out.size() < kMaxFlags) {
							out.push_back(name);
						}
					}
				}
				out_decaying += item.decays ? 1 : 0;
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

		[[nodiscard]] std::pair<int, int> ComputeCompositeSize(const DoodadCompositeInput& comp) noexcept {
			int w = 1;
			int h = 1;
			for (const CompositeCell& cell : comp.cells) {
				if (cell.item_id == 0) {
					continue;
				}
				w = std::max(w, cell.x + 1);
				h = std::max(h, cell.y + 1);
			}
			return { w, h };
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
				const int left = c.x - (sx - 1);
				const int top = c.y - (sy - 1);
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
						.x = c.x - min_x,
						.y = c.y - min_y,
						.item_id = c.item_id,
						.span_x = std::max(1, c.span_x),
						.span_y = std::max(1, c.span_y),
					});
				}
			}
			// Preserve NW-to-SE Painter's draw order (diagonal x+y, then y, x) and same-tile stack order.
			std::ranges::stable_sort(norm.cells, [](const CompositeCell& a, const CompositeCell& b) {
				const int da = a.x + a.y;
				const int db = b.x + b.y;
				if (da != db) return da < db;
				if (a.y != b.y) return a.y < b.y;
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

		SpatialGrid Build3x3BorderGrid(
			std::string title,
			const std::array<uint32_t, 13>& tiles,
			uint32_t center_item_id,
			std::string_view center_tag
		) {
			const bool fallback_to_inner = !HasDiagCorners(tiles) && HasInnerCorners(tiles);
			const TileSlot nw = fallback_to_inner
				? TileSlot { .item_id = tiles[5], .tag = "CNW", .tag_anchor = TagAnchor::BottomRight }
				: TileSlot { .item_id = tiles[9], .tag = "NW" };
			const TileSlot ne = fallback_to_inner
				? TileSlot { .item_id = tiles[6], .tag = "CNE", .tag_anchor = TagAnchor::BottomLeft }
				: TileSlot { .item_id = tiles[10], .tag = "NE" };
			const TileSlot sw = fallback_to_inner
				? TileSlot { .item_id = tiles[7], .tag = "CSW", .tag_anchor = TagAnchor::TopRight }
				: TileSlot { .item_id = tiles[12], .tag = "SW" };
			const TileSlot se = fallback_to_inner
				? TileSlot { .item_id = tiles[8], .tag = "CSE", .tag_anchor = TagAnchor::TopLeft }
				: TileSlot { .item_id = tiles[11], .tag = "SE" };

			SpatialGrid grid;
			grid.title = std::move(title);
			grid.cols = 3;
			grid.rows = 3;
			grid.slots = {
				nw,
				TileSlot { .item_id = tiles[1], .tag = "N" },
				ne,
				TileSlot { .item_id = tiles[4], .tag = "W" },
				TileSlot { .item_id = center_item_id, .tag = center_item_id != 0 ? center_tag : std::string_view {} },
				TileSlot { .item_id = tiles[2], .tag = "E" },
				sw,
				TileSlot { .item_id = tiles[3], .tag = "S" },
				se,
			};
			return grid;
		}

		std::optional<SpatialGrid> BuildInnerCornersGrid(const std::array<uint32_t, 13>& tiles) {
			struct CornerSpec {
				size_t index;
				std::string_view tag;
				TagAnchor anchor;
			};
			static constexpr std::array<CornerSpec, 4> corners { {
				{ 5, "CNW", TagAnchor::BottomRight },
				{ 6, "CNE", TagAnchor::BottomLeft },
				{ 7, "CSW", TagAnchor::TopRight },
				{ 8, "CSE", TagAnchor::TopLeft },
			} };
			if (!HasInnerCorners(tiles)) {
				return std::nullopt;
			}

			SpatialGrid grid;
			grid.title = "Corners";
			grid.cols = 1;
			grid.dock_right_of_previous = true;
			if (!HasDiagCorners(tiles)) {
				// Single-corner carpets/borders promote CNW..CSE into the 3x3 grid and leave 4 empty slots here.
				grid.slots.assign(4, TileSlot { .render_empty_slot = true });
				grid.rows = 4;
				return grid;
			}

			for (const auto& c : corners) {
				if (tiles[c.index] != 0) {
					grid.slots.push_back(TileSlot { .item_id = tiles[c.index], .tag = c.tag, .tag_anchor = c.anchor });
				}
			}
			grid.rows = static_cast<int>(grid.slots.size());
			return grid;
		}

		std::optional<SpatialGrid> BuildWallAlignmentsGrid(const std::array<uint32_t, 17>& wall_alignments) {
			struct AlignmentSpec {
				size_t index;
				std::string_view tag;
			};
			static constexpr std::array<AlignmentSpec, 17> kOrder { {
				{ 6, "H" },
				{ 9, "V" },
				{ 0, "Pole" },
				{ 8, "N" },
				{ 2, "E" },
				{ 1, "S" },
				{ 4, "W" },
				{ 3, "NW" },
				{ 5, "NE" },
				{ 10, "SW" },
				{ 12, "SE" },
				{ 14, "NT" },
				{ 11, "ET" },
				{ 7, "ST" },
				{ 13, "WT" },
				{ 15, "+" },
				{ 16, "U" },
			} };

			SpatialGrid grid;
			grid.title = "Wall Pieces";
			for (const auto& spec : kOrder) {
				if (wall_alignments[spec.index] != 0) {
					grid.slots.push_back(TileSlot { .item_id = wall_alignments[spec.index], .tag = spec.tag });
				}
			}
			if (grid.slots.empty()) {
				return std::nullopt;
			}
			grid.cols = std::min(4, static_cast<int>(grid.slots.size()));
			grid.rows = (static_cast<int>(grid.slots.size()) + grid.cols - 1) / grid.cols;
			grid.slots.resize(static_cast<size_t>(grid.cols * grid.rows));
			return grid;
		}

		std::optional<SpatialGrid> BuildCarpetGrid(const std::array<uint32_t, 14>& carpet) {
			if (!AnyNonZero(carpet)) {
				return std::nullopt;
			}
			std::array<uint32_t, 13> border_part {};
			std::copy_n(carpet.begin(), 13, border_part.begin());
			return Build3x3BorderGrid("Carpet Layout", border_part, carpet[13], "Ctr");
		}

		std::optional<SpatialGrid> BuildTableCrossGrid(const std::array<uint32_t, 7>& table) {
			if (!AnyNonZero(table)) {
				return std::nullopt;
			}
			SpatialGrid grid;
			grid.title = "Table Layout";
			grid.cols = 3;
			grid.rows = 3;
			grid.slots = {
				TileSlot {},
				TileSlot { .item_id = table[0], .tag = "N" },
				TileSlot {},
				TileSlot { .item_id = table[3], .tag = "W" },
				TileSlot { .item_id = table[4], .tag = "H" },
				TileSlot { .item_id = table[2], .tag = "E" },
				TileSlot {},
				TileSlot { .item_id = table[1], .tag = "S" },
				TileSlot {},
			};
			// Avoid blank cross if only Vertical/Alone exist.
			const bool has_cross = std::ranges::any_of(grid.slots, [](const TileSlot& s) { return !s.IsEmpty(); });
			if (!has_cross) {
				return std::nullopt;
			}
			return grid;
		}

		std::optional<SpatialGrid> BuildTableExtrasGrid(const std::array<uint32_t, 7>& table) {
			SpatialGrid grid;
			grid.title = "Vertical & Alone";
			if (table[5] != 0) {
				grid.slots.push_back(TileSlot { .item_id = table[5], .tag = "V" });
			}
			if (table[6] != 0) {
				grid.slots.push_back(TileSlot { .item_id = table[6], .tag = "Alone" });
			}
			if (grid.slots.empty()) {
				return std::nullopt;
			}
			grid.cols = static_cast<int>(grid.slots.size());
			grid.rows = 1;
			return grid;
		}

		float MeasureBadgeWidth(std::string_view label, const TextMeasureFn& measure_text, float font_size, float pad_x) {
			return measure_text(label, font_size) + pad_x * 2.0f;
		}

	} // namespace

	std::vector<std::string_view> DescribeFlags(const ItemFlagFacts& flags) {
		std::vector<std::string_view> names;
		names.reserve(16);
		names.push_back(flags.unpassable ? "Unpassable" : "Walkable");
		names.push_back(flags.moveable ? "Moveable" : "Unmovable");
		const std::pair<bool, std::string_view> optional_flags[] = {
			{ flags.pickupable, "Pickupable" },
			{ flags.stackable, "Stackable" },
			{ flags.block_missiles, "Blocks missiles" },
			{ flags.block_pathfinder, "Blocks pathfinder" },
			{ flags.has_elevation, "Has elevation" },
			{ flags.floor_change, "Floor change" },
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
		for (const auto& [set, name] : optional_flags) {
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

		if (!input.kind.empty() && input.primary_item_id != 0) {
			card.subtitle = std::format("{}  |  #{}", input.kind, input.primary_item_id);
		} else if (!input.kind.empty()) {
			card.subtitle = input.kind;
		} else if (input.primary_item_id != 0) {
			card.subtitle = std::format("#{}", input.primary_item_id);
		}

		size_t decaying = 0;
		AppendUniqueFlagUnion(input.flag_items, card.flags, decaying);
		if (decaying > 0) {
			card.decay_text = input.flag_items.size() <= 1
				? std::string("Decays")
				: std::format("Decays: {} of {} items", decaying, input.flag_items.size());
		}

		// Spatial grids (auto-detected by populated directional arrays).
		if (input.default_autoborder.has_value()) {
			card.spatial_grids.push_back(Build3x3BorderGrid("Default Autoborder", *input.default_autoborder, input.primary_item_id, "Base"));
			if (auto corners = BuildInnerCornersGrid(*input.default_autoborder)) {
				card.spatial_grids.push_back(std::move(*corners));
			}
		}
		if (input.optional_border.has_value() && AnyNonZero(*input.optional_border)) {
			card.spatial_grids.push_back(Build3x3BorderGrid("Optional Border", *input.optional_border, 0, {}));
		}
		if (auto wall_grid = BuildWallAlignmentsGrid(input.wall_alignments)) {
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
			card.spatial_grids.push_back(std::move(*carpet_grid));
			std::array<uint32_t, 13> carpet_corners {};
			std::copy_n(input.carpet_alignments.begin(), 13, carpet_corners.begin());
			if (auto corners = BuildInnerCornersGrid(carpet_corners)) {
				card.spatial_grids.push_back(std::move(*corners));
			}
		}
		if (auto table_cross = BuildTableCrossGrid(input.table_alignments)) {
			card.spatial_grids.push_back(std::move(*table_cross));
		}
		if (auto table_extras = BuildTableExtrasGrid(input.table_alignments)) {
			card.spatial_grids.push_back(std::move(*table_extras));
		}

		// Variant & doodad composition tiles.
		const bool has_directional_grids = !card.spatial_grids.empty();
		if (has_directional_grids) {
			if (input.variant_ids.size() > 1) {
				card.variants_title = "Ground Variants";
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
					if (existing.cells.size() != norm.cells.size()) return false;
					for (size_t i = 0; i < existing.cells.size(); ++i) {
						if (existing.cells[i].x != norm.cells[i].x ||
						    existing.cells[i].y != norm.cells[i].y ||
						    existing.cells[i].item_id != norm.cells[i].item_id ||
						    existing.cells[i].span_x != norm.cells[i].span_x ||
						    existing.cells[i].span_y != norm.cells[i].span_y) {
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
			if (total_comps > 1) {
				card.stat_lines.push_back(std::format("Composites: {}", total_comps));
			}
		} else if (input.variant_ids.size() > 1 || (!input.variant_ids.empty() && input.variant_ids.front() != input.primary_item_id)) {
			card.variants_title = "Items";
			AppendDoodadItemsGrid(input.variant_ids, card.variant_cols, card.variant_slots);
		}

		if (input.variant_ids.size() > 1) {
			card.stat_lines.push_back(std::format("Variants: {}", input.variant_ids.size()));
		}
		if (input.extra_border_count > 0) {
			card.stat_lines.push_back(std::format("Extra borders: +{}", input.extra_border_count));
		}
		if (!input.wall_doors.empty()) {
			card.stat_lines.push_back(std::format("Linked doors: {}", input.wall_doors.size()));
		}

		card.two_column = !card.variant_slots.empty() || !card.spatial_grids.empty() || !card.composites.empty();
		return card;
	}

	CardData BuildItemCardData(const ItemFactsInput& input) {
		CardData card;
		card.title = input.name.empty() ? std::format("Item {}", input.server_id) : input.name;
		card.subtitle = input.client_id != 0
			? std::format("{}  |  SID {} / CID {}", input.kind, input.server_id, input.client_id)
			: std::format("{}  |  SID {}", input.kind, input.server_id);
		card.header_item_id = input.server_id;
		card.flags = DescribeFlags(input.flags);
		if (card.flags.size() > kMaxFlags) {
			card.flags.resize(kMaxFlags);
		}
		if (input.flags.decays) {
			card.decay_text = "Decays";
		}
		if (input.volume > 0) {
			card.stat_lines.push_back(std::format("Capacity: {} slots", input.volume));
		}
		if (input.speed > 0) {
			card.stat_lines.push_back(std::format("Speed: {}", input.speed));
		}
		if (input.armor > 0) {
			card.stat_lines.push_back(std::format("Armor: {}", input.armor));
		}
		if (input.attack > 0) {
			card.stat_lines.push_back(std::format("Attack: {}", input.attack));
		}
		if (input.defense > 0) {
			card.stat_lines.push_back(std::format("Defense: {}", input.defense));
		}
		if (input.charges > 0) {
			card.stat_lines.push_back(std::format("Charges: {}", input.charges));
		}
		if (input.weight_oz > 0.0f) {
			card.stat_lines.push_back(std::format("Weight: {:.2f} oz", input.weight_oz));
		}
		card.two_column = false;
		return card;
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
		typo.badge_font = 10.0f * k;
		typo.body_font = 10.5f * k;
		typo.section_font = 10.5f * k;
		typo.overflow_font = 11.0f * k;

		const float pad = 10.0f * k;
		const float header_slot_sz = (tile_px + 2.0f) * s;
		const float header_gap = 8.0f * k;

		const float min_left_w = 210.0f * k;
		const float max_left_w = std::max(270.0f * k, pad * 2.0f + header_slot_sz + header_gap + 160.0f * k);
		const float slot_sz = (tile_px + 4.0f) * s;
		const float slot_gap_x = 4.0f * k;
		const float slot_gap_y = 4.5f * k;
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

		const float left_col_w = std::clamp(std::max(min_left_w, header_w - pad * 2.0f), min_left_w, max_left_w);
		layout.divider_y = pad + header_band_h + 8.0f * k;

		// Left column: flag pills + decay + stat lines
		float left_y = layout.divider_y + 8.0f * k;
		const float badge_pad_x = 6.0f * k;
		const float badge_h = 18.0f * k;
		const float badge_gap = 4.0f * k;
		float bx = pad;

		for (const std::string_view flag : card.flags) {
			const float bw = std::min(left_col_w, MeasureBadgeWidth(flag, measure_text, typo.badge_font, badge_pad_x));
			if (bx > pad && (bx - pad + bw) > left_col_w) {
				bx = pad;
				left_y += badge_h + badge_gap;
			}
			layout.flag_badges.push_back(PositionedBadge {
				.rect = RectF { bx, left_y, bw, badge_h },
				.label = flag,
			});
			bx += bw + badge_gap;
		}
		if (!card.flags.empty()) {
			left_y += badge_h + 6.0f * k;
		}

		if (!card.decay_text.empty()) {
			layout.decay_line = PositionedText { .x = pad, .y = left_y, .text = card.decay_text };
			left_y += 16.0f * k;
		}
		for (const std::string& stat : card.stat_lines) {
			layout.stat_lines.push_back(PositionedText { .x = pad, .y = left_y, .text = stat });
			left_y += 15.0f * k;
		}

		// Right column (auto-detected)
		float right_col_w = 0.0f;
		float right_y = layout.divider_y + 8.0f * k;
		const float col_gap = 12.0f * k;
		const float right_x = pad + left_col_w + col_gap;

		bool has_prev_grid = false;
		float prev_grid_title_y = 0.0f;
		float prev_grid_top_y = 0.0f;
		float prev_grid_h = 0.0f;
		int prev_grid_cols = 0;

		auto append_grid_section = [&](std::string title, int cols, std::span<const TileSlot> slots) {
			if (cols <= 0 || slots.empty()) {
				return;
			}
			PositionedSection sec;
			sec.title = std::move(title);
			sec.title_x = right_x;
			sec.title_y = right_y;
			right_y += 16.0f * k;

			const float title_needed_w = measure_text(sec.title, typo.section_font);
			const float grid_w = cols * slot_sz + std::max(0, cols - 1) * slot_gap_x;
			right_col_w = std::max({ right_col_w, title_needed_w, grid_w });

			const float grid_top_y = right_y;
			const int rows = (static_cast<int>(slots.size()) + cols - 1) / cols;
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
			const float grid_h = rows * tile_cell_h + std::max(0, rows - 1) * slot_gap_y;
			has_prev_grid = true;
			prev_grid_title_y = sec.title_y;
			prev_grid_top_y = grid_top_y;
			prev_grid_h = grid_h;
			prev_grid_cols = cols;

			right_y += grid_h + 8.0f * k;
			layout.right_sections.push_back(std::move(sec));
		};

		auto append_docked_side_column = [&](std::string title, std::span<const TileSlot> slots) {
			if (slots.empty() || !has_prev_grid) {
				append_grid_section(std::move(title), 1, slots);
				return;
			}
			const float col4_x = right_x + prev_grid_cols * (slot_sz + slot_gap_x);
			const float corner_gap = 3.0f * k;
			const float corner_sz = std::max(12.0f * k, (prev_grid_h - 3.0f * corner_gap) * 0.25f);
			const float corner_x = col4_x + std::max(0.0f, (slot_sz - corner_sz) * 0.5f);

			PositionedSection sec;
			sec.title = std::move(title);
			sec.title_x = col4_x;
			sec.title_y = prev_grid_title_y;

			const float title_needed_w = measure_text(sec.title, typo.section_font);
			right_col_w = std::max(right_col_w, (col4_x - right_x) + std::max(slot_sz, title_needed_w));

			for (size_t i = 0; i < slots.size(); ++i) {
				if (slots[i].IsEmpty()) {
					continue;
				}
				const float sy = prev_grid_top_y + static_cast<float>(i) * (corner_sz + corner_gap);
				sec.slots.push_back(PositionedSlot {
					.slot_rect = RectF { corner_x, sy, corner_sz, corner_sz },
					.slot = slots[i],
				});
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
				RectF frame;
			};

			int max_w = 1;
			std::vector<PackedBox> packed;
			packed.reserve(comps.size());
			for (const auto& comp : comps) {
				const auto [w, h] = ComputeCompositeSize(comp);
				max_w = std::max(max_w, w);
				packed.push_back(PackedBox { .w = w, .h = h });
			}

			const int min_cols = (max_w >= 3 && comps.size() > 1) ? 6 : 4;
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

				const float bw = static_cast<float>(box.w) * sprite_sz + frame_inset * 2.0f;
				const float bh = static_cast<float>(box.h) * sprite_sz + frame_inset * 2.0f;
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
				const RectF& f = packed[idx].frame;
				max_right = std::max(max_right, f.x + f.w);
				max_bottom = std::max(max_bottom, f.y + f.h);
				for (const CompositeCell& cell : comps[idx].cells) {
					if (cell.item_id == 0) {
						continue;
					}
					const int span_x = std::max(1, cell.span_x);
					const int span_y = std::max(1, cell.span_y);
					const float sx = f.x + frame_inset + static_cast<float>(cell.x - (span_x - 1)) * sprite_sz;
					const float sy = f.y + frame_inset + static_cast<float>(cell.y - (span_y - 1)) * sprite_sz;
					const float sw = static_cast<float>(span_x) * sprite_sz;
					const float sh = static_cast<float>(span_y) * sprite_sz;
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

			if (!card.variant_slots.empty()) {
				append_grid_section(card.variants_title, card.variant_cols, card.variant_slots);
			}
			for (const SpatialGrid& sg : card.spatial_grids) {
				if (sg.dock_right_of_previous) {
					append_docked_side_column(sg.title, sg.slots);
				} else {
					append_grid_section(sg.title, sg.cols, sg.slots);
				}
			}
			if (!card.composites.empty()) {
				append_packed_composites(card.composites_title, card.composites);
			}
		}

		const float body_bottom = card.two_column ? std::max(left_y, right_y) : left_y;
		layout.col_divider_bottom = body_bottom - 4.0f * k;

		if (card.two_column) {
			layout.width = std::max(header_w, pad + left_col_w + col_gap + right_col_w + pad);
		} else {
			layout.width = std::max(header_w, pad + left_col_w + pad);
		}
		layout.height = std::max(layout.divider_y + 12.0f * k, body_bottom + pad - 2.0f * k);
		return layout;
	}

} // namespace PaletteTooltip
