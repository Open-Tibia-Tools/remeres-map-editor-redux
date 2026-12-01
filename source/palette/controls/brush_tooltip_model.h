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

	enum class AttributeTone : uint8_t {
		Neutral = 0,
		Positive,
		Warning,
		Accent,
	};

	enum class FieldTone : uint8_t {
		Default = 0,
		Accent,
	};

	struct RgbColor {
		uint8_t r = 0;
		uint8_t g = 0;
		uint8_t b = 0;
	};

	struct ItemFlagFacts {
		bool unpassable = false;
		bool moveable = false;
		bool pickupable = false;
		bool stackable = false;
		bool block_missiles = false;
		bool block_pathfinder = false;
		// Directional floor-change flags (general floor_change is only a fallback if none of these are set).
		bool floor_change_down = false;
		bool floor_change_north = false;
		bool floor_change_south = false;
		bool floor_change_east = false;
		bool floor_change_west = false;
		bool floor_change = false;
		// Special object roles derived from ItemDefinitionView.
		bool is_container = false;
		bool is_teleport = false;
		bool is_magic_field = false;
		bool is_bed = false;
		bool is_depot = false;
		bool is_mailbox = false;
		bool is_trash_holder = false;
		bool is_fluid_container = false;
		bool is_podium = false;
		bool is_door = false;
		bool is_key = false;
		// Secondary behavior flags.
		bool has_elevation = false;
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

	enum class DecayStatus : uint8_t {
		None = 0,
		Transforms,
		Vanishes,
		Loop,
		Invalid,
		Unknown,
	};

	struct DecaySummary {
		DecayStatus status = DecayStatus::None;
		uint32_t total_duration_seconds = 0;
		std::vector<uint32_t> target_ids;
		bool terminates_empty = false;
		uint32_t source_item_id = 0;
	};

	struct ItemVisualFacts {
		bool has_light = false;
		uint8_t light_intensity = 0;
		uint8_t light_color = 0;
		std::optional<RgbColor> light_swatch;
		bool has_minimap_color = false;
		uint8_t minimap_color = 0;
		std::optional<RgbColor> minimap_swatch;
	};

	// Attribute names of one item in fixed priority order. Every item gets Walkable/Unpassable and
	// Moveable/Unmovable first.
	[[nodiscard]] std::vector<std::string_view> DescribeFlags(const ItemFlagFacts& flags);
	[[nodiscard]] AttributeTone ToneForAttribute(std::string_view label) noexcept;
	[[nodiscard]] std::string FormatTypeSubtitle(std::string_view kind, uint32_t server_id, uint32_t client_id);
	[[nodiscard]] std::string FormatCompactDuration(uint32_t seconds);

	enum class TagAnchor : uint8_t {
		TopLeft = 0,
		TopRight,
		BottomLeft,
		BottomRight,
	};

	struct TileSlot {
		uint32_t item_id = 0;
		std::string_view tag;
		std::string_view empty_label;
		uint16_t overflow_count = 0;
		bool render_empty_slot = false;
		TagAnchor tag_anchor = TagAnchor::TopLeft;

		[[nodiscard]] bool IsEmpty() const noexcept {
			return item_id == 0 && overflow_count == 0 && !render_empty_slot && empty_label.empty();
		}
	};

	struct CompositeCell {
		int x = 0;
		int y = 0;
		uint32_t item_id = 0;
		// Client sprite grid footprint in 32x32 tiles; multi-tile items extend left/up from anchor (x, y).
		int span_x = 1;
		int span_y = 1;
		int z = 0;
		// Client sprite draw offset in 32px tile pixels (subtracted on draw, e.g. 8,8 on counters).
		int offset_x = 0;
		int offset_y = 0;
	};

	struct DoodadCompositeInput {
		int alternative_index = 0;
		std::vector<CompositeCell> cells;
	};

	struct SpriteSpan {
		int x = 1;
		int y = 1;
		int offset_x = 0;
		int offset_y = 0;
	};

	struct SpatialGrid {
		std::string title;
		int cols = 3;
		int rows = 3;
		bool dock_right_of_previous = false;
		bool fit_to_previous_height = false;
		// Row-major entries (trailing empty cells in the final row may be omitted, so slots.size() <= cols * rows).
		// Rendered empty slots keep render_empty_slot == true (!IsEmpty()); entries with IsEmpty() == true are skipped.
		std::vector<TileSlot> slots;
		// Optional animation sequence displayed inside a single-slot grid (e.g. "Decays to").
		std::vector<TileSlot> animated_frames;
	};

	struct BrushFactsInput {
		std::string name;
		std::string kind;
		CardAccent accent = CardAccent::Default;
		uint32_t primary_item_id = 0;
		uint32_t primary_client_id = 0;
		std::vector<uint32_t> variant_ids;
		std::vector<uint32_t> doodad_single_ids;
		std::vector<DoodadCompositeInput> doodad_composites;
		std::optional<ItemFlagFacts> primary_flags;
		std::vector<ItemFlagFacts> flag_items;
		ItemVisualFacts visual {};
		std::vector<uint32_t> rotate_to_ids;
		DecaySummary decay {};
		std::optional<std::array<uint32_t, 13>> default_autoborder;
		bool default_autoborder_outer = true;
		std::optional<std::array<uint32_t, 13>> optional_border;
		std::array<uint32_t, 17> wall_alignments {};
		std::array<SpriteSpan, 17> wall_alignment_spans {};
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
		ItemVisualFacts visual {};
		std::vector<uint32_t> rotate_to_ids;
		DecaySummary decay {};
	};

	struct CardField {
		std::string label;
		std::string value;
		FieldTone tone = FieldTone::Default;
		std::optional<RgbColor> swatch;
	};

	struct AttributeGroup {
		std::string title;
		std::vector<std::string_view> flags;
	};

	struct CardData {
		std::string title;
		std::string subtitle;
		CardAccent accent = CardAccent::Default;
		uint32_t header_item_id = 0;
		std::vector<CardField> left_fields;
		std::vector<AttributeGroup> attribute_groups;
		std::string variants_title = "Tiles";
		int variant_cols = 4;
		std::vector<TileSlot> variant_slots;
		std::vector<SpatialGrid> spatial_grids;
		std::optional<DoodadCompositeInput> wall_layout_composite;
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

	struct PositionedField {
		std::string label;
		std::string value;
		float label_x = 0.0f;
		float value_x = 0.0f;
		float y = 0.0f;
		FieldTone tone = FieldTone::Default;
		std::optional<RectF> swatch_rect;
		std::optional<RgbColor> swatch_color;
	};

	struct PositionedSection {
		std::string title;
		float title_x = 0.0f;
		float title_y = 0.0f;
		std::vector<RectF> group_frames;
		std::vector<PositionedSlot> slots;
		std::vector<TileSlot> animated_frames;
	};

	struct PositionedLabel {
		float x = 0.0f;
		float y = 0.0f;
		std::string text;
	};

	struct PositionedAttribute {
		float dot_cx = 0.0f;
		float dot_cy = 0.0f;
		float dot_r = 0.0f;
		float text_x = 0.0f;
		float y = 0.0f;
		std::string_view label;
		AttributeTone tone = AttributeTone::Neutral;
	};

	struct PositionedAttributeGroup {
		PositionedLabel header;
		std::vector<PositionedAttribute> items;
	};

	struct CardTypography {
		float ui_scale = 1.0f; // dpi_scale * tile_scale
		float title_font = 12.5f;
		float subtitle_font = 10.5f;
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
		std::optional<PositionedLabel> left_fields_header;
		std::vector<PositionedField> left_fields;
		std::optional<RectF> left_divider;
		std::vector<PositionedAttributeGroup> attribute_groups;
		std::vector<PositionedSection> right_sections;
	};

	struct LayoutOptions {
		float tile_size = 32.0f;
	};

	[[nodiscard]] size_t SelectAnimatedFrameIndex(size_t frame_count, uint32_t step) noexcept;

	[[nodiscard]] CardLayout ComputeLayout(
		const CardData& card,
		const TextMeasureFn& measure_text,
		float dpi_scale = 1.0f,
		LayoutOptions options = {}
	);

} // namespace PaletteTooltip

#endif
