//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_CONTROLS_BRUSH_TOOLTIP_MODEL_H_
#define RME_PALETTE_CONTROLS_BRUSH_TOOLTIP_MODEL_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Pure model and layout calculator for NanoVG brush and item tooltip cards.
// Zero wxWidgets, Brush*, or ItemDefinitionStore dependencies so Catch2 tests link standalone.
namespace PaletteTooltip {

	enum class CardAccent : uint8_t {
		Default = 0,
		Ground,
		Wall,
		WallDecoration,
		Door,
		Doodad,
		Table,
		Carpet,
	};

	struct ItemFlagFacts {
		bool unpassable = false;
		bool moveable = false;
		bool pickupable = false;
		bool stackable = false;
		bool block_missiles = false;
		bool block_pathfinder = false;
		bool has_elevation = false;
		bool floor_change = false;
		bool full_tile = false;
		bool readable = false;
		bool writeable = false;
		bool force_use = false;
		bool dist_read = false;
		bool rotatable = false;
		bool hangable = false;
		bool hook_south = false;
		bool hook_east = false;
		bool decays = false;
	};

	// Flag names of one item in fixed priority order. Every item gets Walkable/Unpassable and
	// Moveable/Unmovable first.
	[[nodiscard]] std::vector<std::string_view> DescribeFlags(const ItemFlagFacts& flags);

	enum class TagAnchor : uint8_t {
		TopLeft = 0,
		TopRight,
		BottomLeft,
		BottomRight,
	};

	struct TileSlot {
		uint32_t item_id = 0;
		std::string_view tag;
		uint16_t overflow_count = 0;
		bool render_empty_slot = false;
		TagAnchor tag_anchor = TagAnchor::TopLeft;

		[[nodiscard]] bool IsEmpty() const noexcept {
			return item_id == 0 && overflow_count == 0 && !render_empty_slot;
		}
	};

	struct CompositeCell {
		int x = 0;
		int y = 0;
		uint32_t item_id = 0;
		// Client sprite grid footprint in 32x32 tiles; multi-tile items extend left/up from anchor (x, y).
		int span_x = 1;
		int span_y = 1;
	};

	struct DoodadCompositeInput {
		int alternative_index = 0;
		std::vector<CompositeCell> cells;
	};

	struct SpatialGrid {
		std::string title;
		int cols = 3;
		int rows = 3;
		bool dock_right_of_previous = false;
		// Row-major entries (size == cols * rows). Empty cells have IsEmpty() == true.
		std::vector<TileSlot> slots;
	};

	struct BrushFactsInput {
		std::string name;
		std::string kind;
		CardAccent accent = CardAccent::Default;
		uint32_t primary_item_id = 0;
		std::vector<uint32_t> variant_ids;
		std::vector<uint32_t> doodad_single_ids;
		std::vector<DoodadCompositeInput> doodad_composites;
		std::vector<ItemFlagFacts> flag_items;
		std::optional<std::array<uint32_t, 13>> default_autoborder;
		std::optional<std::array<uint32_t, 13>> optional_border;
		size_t extra_border_count = 0;
		std::array<uint32_t, 17> wall_alignments {};
		std::vector<uint32_t> wall_doors;
		std::array<uint32_t, 14> carpet_alignments {};
		std::array<uint32_t, 7> table_alignments {};
	};

	struct ItemFactsInput {
		uint32_t server_id = 0;
		uint32_t client_id = 0;
		std::string name;
		std::string kind = "Item";
		ItemFlagFacts flags {};
		float weight_oz = 0.0f;
		int attack = 0;
		int defense = 0;
		int armor = 0;
		int volume = 0;
		int speed = 0;
		uint32_t charges = 0;
	};

	struct CardData {
		std::string title;
		std::string subtitle;
		CardAccent accent = CardAccent::Default;
		uint32_t header_item_id = 0;
		std::vector<std::string_view> flags;
		std::string decay_text;
		std::vector<std::string> stat_lines;
		std::string variants_title = "Tiles";
		int variant_cols = 4;
		std::vector<TileSlot> variant_slots;
		std::vector<SpatialGrid> spatial_grids;
		std::string composites_title = "Composites";
		std::vector<DoodadCompositeInput> composites;
		bool two_column = false;
	};

	[[nodiscard]] CardData BuildBrushCardData(const BrushFactsInput& input);
	[[nodiscard]] CardData BuildItemCardData(const ItemFactsInput& input);

	// Text measurement callback: returns width in pixels for `(text, font_size_px)`.
	using TextMeasureFn = std::function<float(std::string_view text, float font_size)>;

	struct RectF {
		float x = 0.0f;
		float y = 0.0f;
		float w = 0.0f;
		float h = 0.0f;
	};

	struct PositionedSlot {
		RectF slot_rect;
		TileSlot slot;
		bool flush_in_group = false;
	};

	struct PositionedBadge {
		RectF rect;
		std::string_view label;
	};

	struct PositionedSection {
		std::string title;
		float title_x = 0.0f;
		float title_y = 0.0f;
		std::vector<RectF> group_frames;
		std::vector<PositionedSlot> slots;
	};

	struct PositionedText {
		float x = 0.0f;
		float y = 0.0f;
		std::string text;
	};

	struct CardTypography {
		float ui_scale = 1.0f; // dpi_scale * tile_scale
		float title_font = 12.5f;
		float subtitle_font = 10.5f;
		float badge_font = 10.0f;
		float body_font = 10.5f;
		float section_font = 10.5f;
		float overflow_font = 11.0f;
	};

	struct CardLayout {
		CardTypography typo;
		float width = 0.0f;
		float height = 0.0f;
		float padding = 0.0f;
		RectF header_slot;
		float title_x = 0.0f;
		float title_y = 0.0f;
		float subtitle_y = 0.0f;
		float divider_y = 0.0f;
		float col_divider_x = 0.0f;
		float col_divider_top = 0.0f;
		float col_divider_bottom = 0.0f;
		std::vector<PositionedBadge> flag_badges;
		std::optional<PositionedText> decay_line;
		std::vector<PositionedText> stat_lines;
		std::vector<PositionedSection> right_sections;
	};

	struct LayoutOptions {
		float tile_size = 32.0f;
	};

	[[nodiscard]] CardLayout ComputeLayout(
		const CardData& card,
		const TextMeasureFn& measure_text,
		float dpi_scale = 1.0f,
		LayoutOptions options = {}
	);

} // namespace PaletteTooltip

#endif
