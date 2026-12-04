//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_BRUSHES_CREATOR_BRUSH_CREATOR_MODEL_H_
#define RME_BRUSHES_CREATOR_BRUSH_CREATOR_MODEL_H_

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Brush Creator (issue #1150, part 2): the decisions behind the authoring window, without item data,
// wx or files. Candidate pools find items no brush or border uses yet; a border draft holds the 12
// edges of an autoborder, a ground draft the variants of a ground brush, a wall draft the items of
// each wall alignment and a doodad draft the single items of a doodad brush.
namespace BrushCreator {

	// What an item is, read from its definition and editor data.
	struct ItemFacts {
		uint16_t id = 0;
		bool ground = false;
		// Drawn on the ground like a border (client "ground border" flag: always on bottom, order 1).
		bool border_like = false;
		bool registered_border = false; // part of a loaded <border>
		bool in_brush = false; // owned by a ground, wall, table, carpet or door brush
		bool in_doodad_brush = false;
		// Owned by a ground brush without a <border> block and without an optional border.
		bool in_borderless_ground_brush = false;
		bool unpassable = false;
		bool blocks_missiles = false;
	};

	enum class Pool : uint8_t {
		UnregisteredBorders, // border-like items no <border> uses
		UnassignedGrounds, // grounds no ground brush uses
		GroundsWithoutBorder, // walkable grounds of a ground brush that has no border
		MountainPieces, // unpassable, missile-blocking grounds or border pieces no brush uses
	};

	[[nodiscard]] std::span<const Pool> AllPools() noexcept;
	[[nodiscard]] std::string_view Label(Pool pool) noexcept;
	[[nodiscard]] bool InPool(Pool pool, const ItemFacts& facts) noexcept;

	// Runs of consecutive ids: border sets and ground variants are usually added to a client together,
	// so a run is a good first guess for one border or one ground. Input in any order; groups ascending.
	[[nodiscard]] std::vector<std::vector<uint16_t>> GroupConsecutive(std::vector<uint16_t> ids);

	// How the candidate panel groups a pool.
	enum class Grouping : uint8_t {
		ConsecutiveIds,
		Name,
	};

	struct NamedItem {
		uint16_t id = 0;
		std::string name;
	};

	// Items with the same name (case-insensitive, surrounding spaces ignored): the pieces of one wall or
	// one mountain usually share a name. An unnamed item is a group of its own. Groups are ordered by
	// their first id, ids ascending inside; a repeated item is listed once.
	[[nodiscard]] std::vector<std::vector<uint16_t>> GroupByName(std::span<const NamedItem> items);

	// The 12 autoborder edges, in the order the editor's own data lists them (grass border).
	enum class Edge : uint8_t {
		N,
		E,
		S,
		W,
		CNW,
		CNE,
		CSW,
		CSE,
		DNW,
		DNE,
		DSW,
		DSE,
	};
	inline constexpr size_t EdgeCount = 12;

	[[nodiscard]] std::span<const Edge> AllEdges() noexcept;
	// XML value of <borderitem edge="...">.
	[[nodiscard]] std::string_view EdgeKey(Edge edge) noexcept;
	// Short description for the UI ("North", "Corner north-west", "Diagonal north-west").
	[[nodiscard]] std::string_view EdgeLabel(Edge edge) noexcept;

	// Where an edge's piece lies around a ground tile once the border is painted, so the editor can lay
	// the edges out as the border will look. A tile whose north neighbour is the ground takes the "n"
	// piece, so "n" lies south of the ground, "w" east of it, "cnw" south-east, and so on. Sides and outer
	// corners form a 3x3 block around the ground (row and column 0..2, the ground at 1/1); the inner
	// (diagonal) corners form a 2x2 block, each on the side of the hole its ground sides face.
	struct EdgeCell {
		bool inner = false;
		int row = 0;
		int column = 0;
	};
	[[nodiscard]] EdgeCell PreviewCell(Edge edge) noexcept;
	// The name a cell shows, as in BME: the cell above the ground is "n" (it shows the "s" piece, which
	// lies there), the top-left one "cnw" (it shows "cse"), and so on. Inner corners keep their key.
	[[nodiscard]] std::string_view PreviewLabel(Edge edge) noexcept;

	struct BorderDraft {
		std::array<std::optional<uint16_t>, EdgeCount> edges {}; // nullopt: the edge has no item

		[[nodiscard]] std::optional<uint16_t> at(Edge edge) const noexcept {
			return edges[static_cast<size_t>(edge)];
		}
		void set(Edge edge, std::optional<uint16_t> id) noexcept {
			edges[static_cast<size_t>(edge)] = id;
		}
		[[nodiscard]] bool empty() const noexcept;
	};

	// What a click in the candidate grid does. Every click on an item is a pick, also a second click on
	// the item already selected (it can go into several edges): a selection change picks through the
	// grid's selection event, an unchanged selection is picked directly.
	enum class CandidateClick : uint8_t {
		None, // the click hit no item
		PickSelected, // the item is already selected: pick it again
		Select, // select the item; the selection change picks it
	};
	[[nodiscard]] CandidateClick DecideCandidateClick(std::optional<size_t> hit, std::optional<size_t> selected) noexcept;

	// The id as a brush stores it: brush and border XML hold 16-bit item ids (the loaders read them with
	// as_ushort), so a wider server id has no brush id and is not offered as a candidate.
	[[nodiscard]] std::optional<uint16_t> BrushItemId(uint32_t server_id) noexcept;

	// Fills the edges with the first 12 ids of `group` in edge order; a shorter group fills what it can.
	[[nodiscard]] BorderDraft SuggestBorder(std::span<const uint16_t> group);

	// The opaque pixels of a border piece's sprite, row by row.
	struct PieceMask {
		int width = 0;
		int height = 0;
		std::vector<bool> opaque; // width * height
	};

	// The edge a border piece is drawn for, read from where its pixels sit: a strip along one side of the
	// tile is that side ("n" along the top), an L along two sides an inner corner ("dnw" along top and
	// left), a small patch in one corner an outer corner ("cnw" top-left). Empty when the shape says
	// neither (a full tile, an empty sprite, pixels spread out).
	[[nodiscard]] std::optional<Edge> ClassifyBorderPiece(const PieceMask& mask);

	struct BorderSuggestion {
		BorderDraft draft;
		std::vector<uint16_t> unsure; // items placed in a free edge because their shape did not say which
	};

	// Like SuggestBorder, but each piece goes to the edge its shape shows; pieces without a clear shape
	// (or a second piece for an edge already taken) fill the free edges in edge order and are listed as
	// unsure. `masks` matches `group`; nullopt when the sprite could not be read.
	[[nodiscard]] BorderSuggestion SuggestBorderByShape(std::span<const uint16_t> group, std::span<const std::optional<PieceMask>> masks);

	struct GroundVariant {
		uint16_t id = 0;
		std::optional<int> chance; // nullopt: the author typed something that is not a whole number
		bool is_ground = true; // the loader rejects a ground brush item that is not a ground
		bool in_other_brush = false; // the loader rejects the whole brush then (e.g. a ground of a brush without a border)
	};

	struct GroundDraft {
		std::string name;
		std::vector<GroundVariant> variants;
		int z_order = 0;
		bool use_border = false; // the border draft becomes the brush's outer border
	};

	// Chance of an item added to a ground brush or a wall alignment: the first (plain) item gets most of
	// the weight and each further variant a little, as in the editor's own grounds.
	[[nodiscard]] int ChanceForNewItem(bool first_item) noexcept;

	// The group as ground items with ChanceForNewItem chances. `is_ground` stays true: the caller marks
	// the items that are not grounds.
	[[nodiscard]] std::vector<GroundVariant> SuggestVariants(std::span<const uint16_t> group);

	// A chance typed by the author: a whole number that fits an int, surrounding spaces allowed.
	[[nodiscard]] std::optional<int> ParseChance(std::string_view text) noexcept;

	// Wall alignments the wall loader accepts (<wall type="...">). "corner" is the stock data's name
	// for the north-west diagonal, so "northwest diagonal" is not offered a second time.
	enum class WallAlignment : uint8_t {
		Horizontal,
		Vertical,
		Corner,
		Pole,
		SouthEnd,
		EastEnd,
		NorthEnd,
		WestEnd,
		SouthT,
		EastT,
		WestT,
		NorthT,
		NortheastDiagonal,
		SouthwestDiagonal,
		SoutheastDiagonal,
		Intersection,
		Untouchable,
	};
	inline constexpr size_t WallAlignmentCount = 17;

	[[nodiscard]] std::span<const WallAlignment> AllWallAlignments() noexcept;
	// XML value of <wall type="...">.
	[[nodiscard]] std::string_view WallAlignmentKey(WallAlignment alignment) noexcept;
	// Short description for the UI ("Horizontal", "South end", "North T").
	[[nodiscard]] std::string_view WallAlignmentLabel(WallAlignment alignment) noexcept;

	struct WallItem {
		uint16_t id = 0;
		std::optional<int> chance; // nullopt: not a whole number
		bool is_ground = false; // a ground cannot be a wall piece
		bool in_other_brush = false; // the wall loader rejects the whole brush then
	};

	struct WallDraft {
		std::string name;
		std::array<std::vector<WallItem>, WallAlignmentCount> alignments {};

		[[nodiscard]] const std::vector<WallItem>& at(WallAlignment alignment) const noexcept {
			return alignments[static_cast<size_t>(alignment)];
		}
		[[nodiscard]] std::vector<WallItem>& at(WallAlignment alignment) noexcept {
			return alignments[static_cast<size_t>(alignment)];
		}
		[[nodiscard]] bool empty() const noexcept;
		// The first item of the first alignment that has one (the brush's look); nullopt when empty.
		[[nodiscard]] std::optional<uint16_t> LookId() const noexcept;
	};

	// Doodad thickness "a/b": how densely a drag places the doodad. Both numbers 1..kMaxThickness and
	// a <= b (the loader raises b to a otherwise).
	inline constexpr int kMaxThickness = 100;
	// Chance of an item added to a doodad brush (the editor's own doodads use 10 for each item).
	inline constexpr int kDoodadItemChance = 10;

	struct DoodadItem {
		uint16_t id = 0;
		std::optional<int> chance; // nullopt: not a whole number
	};

	// A doodad brush of single items; composites and alternates are not built here.
	struct DoodadDraft {
		std::string name;
		std::vector<DoodadItem> items;
		bool draggable = true;
		bool on_blocking = false;
		bool one_size = false;
		bool redo_borders = false;
		int thickness = kMaxThickness;
		int thickness_ceiling = kMaxThickness;
	};

	// The group as doodad items, each with kDoodadItemChance.
	[[nodiscard]] std::vector<DoodadItem> SuggestDoodadItems(std::span<const uint16_t> group);

	// The palette whose tilesets a brush can be added to: grounds and walls go to Terrain, doodads to Doodad.
	enum class TilesetPalette : uint8_t {
		Terrain,
		Doodad,
	};
	// Palette name in palettes.xml.
	[[nodiscard]] std::string_view PaletteName(TilesetPalette palette) noexcept;

	// Where an exported brush is listed: nowhere, an existing tileset of its palette, or a new one.
	struct TilesetTarget {
		enum class Mode : uint8_t {
			None,
			Existing,
			New,
		};
		Mode mode = Mode::None;
		std::string name;
	};

	struct ExportInput {
		BorderDraft border;
		GroundDraft ground;
		WallDraft wall;
		DoodadDraft doodad;
		bool export_border = false;
		bool export_ground = false;
		bool export_wall = false;
		bool export_doodad = false;
		TilesetTarget ground_tileset;
		TilesetTarget wall_tileset;
		TilesetTarget doodad_tileset;
		// Names of brushes already loaded (case-insensitive check), ids of loaded borders.
		std::span<const std::string> existing_brush_names;
		std::span<const uint32_t> existing_border_ids;
		// Tilesets of the Terrain and Doodad palettes (case-insensitive check).
		std::span<const std::string> existing_terrain_tilesets;
		std::span<const std::string> existing_doodad_tilesets;
	};

	// Problems that block the export, in the order the window shows them; empty when it can go ahead.
	[[nodiscard]] std::vector<std::string> Validate(const ExportInput& input);

	// The lowest id above every existing border (1 when there are none); nullopt when the highest id is
	// already the largest uint32_t.
	[[nodiscard]] std::optional<uint32_t> NextBorderId(std::span<const uint32_t> existing_border_ids) noexcept;

	// What a successful export added, for the window's message, e.g. `border 9, ground brush "x" and
	// wall brush "y"`. `border_id` is the id the export gave the border.
	[[nodiscard]] std::string ExportSummary(const ExportInput& input, std::optional<uint32_t> border_id);

} // namespace BrushCreator

#endif
