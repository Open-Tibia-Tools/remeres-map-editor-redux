//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "brushes/creator/brush_creator_model.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <limits>
#include <map>
#include <set>

namespace BrushCreator {

	namespace {

		constexpr std::array<Pool, 4> kPools { Pool::UnregisteredBorders, Pool::UnassignedGrounds, Pool::GroundsWithoutBorder, Pool::MountainPieces };

		constexpr std::array<Edge, EdgeCount> kEdges {
			Edge::N, Edge::E, Edge::S, Edge::W, Edge::CNW, Edge::CNE, Edge::CSW, Edge::CSE, Edge::DNW, Edge::DNE, Edge::DSW, Edge::DSE,
		};

		struct KeyLabel {
			std::string_view key;
			std::string_view label;
		};

		constexpr std::array<KeyLabel, EdgeCount> kEdgeInfo { {
			{ "n", "North" },
			{ "e", "East" },
			{ "s", "South" },
			{ "w", "West" },
			{ "cnw", "Corner north-west" },
			{ "cne", "Corner north-east" },
			{ "csw", "Corner south-west" },
			{ "cse", "Corner south-east" },
			{ "dnw", "Diagonal north-west" },
			{ "dne", "Diagonal north-east" },
			{ "dsw", "Diagonal south-west" },
			{ "dse", "Diagonal south-east" },
		} };

		constexpr std::array<WallAlignment, WallAlignmentCount> kWallAlignments {
			WallAlignment::Horizontal,
			WallAlignment::Vertical,
			WallAlignment::Corner,
			WallAlignment::Pole,
			WallAlignment::SouthEnd,
			WallAlignment::EastEnd,
			WallAlignment::NorthEnd,
			WallAlignment::WestEnd,
			WallAlignment::SouthT,
			WallAlignment::EastT,
			WallAlignment::WestT,
			WallAlignment::NorthT,
			WallAlignment::NortheastDiagonal,
			WallAlignment::SouthwestDiagonal,
			WallAlignment::SoutheastDiagonal,
			WallAlignment::Intersection,
			WallAlignment::Untouchable,
		};

		// Keys as the wall loader's alignment map spells them (case matters: "south T").
		constexpr std::array<KeyLabel, WallAlignmentCount> kWallAlignmentInfo { {
			{ "horizontal", "Horizontal" },
			{ "vertical", "Vertical" },
			{ "corner", "Corner (north-west diagonal)" },
			{ "pole", "Pole" },
			{ "south end", "South end" },
			{ "east end", "East end" },
			{ "north end", "North end" },
			{ "west end", "West end" },
			{ "south T", "South T" },
			{ "east T", "East T" },
			{ "west T", "West T" },
			{ "north T", "North T" },
			{ "northeast diagonal", "North-east diagonal" },
			{ "southwest diagonal", "South-west diagonal" },
			{ "southeast diagonal", "South-east diagonal" },
			{ "intersection", "Intersection" },
			{ "untouchable", "Untouchable" },
		} };

		// The editor's grounds give the plain tile most of the weight and each variant a little.
		constexpr int kMainChance = 2500;
		constexpr int kVariantChance = 25;

		std::string Lower(std::string_view text) {
			std::string out(text);
			std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return out;
		}

		std::string_view Trim(std::string_view text) {
			const size_t first = text.find_first_not_of(" \t");
			if (first == std::string_view::npos) {
				return {};
			}
			const size_t last = text.find_last_not_of(" \t");
			return text.substr(first, last - first + 1);
		}

		bool ContainsIgnoreCase(std::span<const std::string> names, std::string_view name) {
			const std::string lowered = Lower(name);
			return std::ranges::any_of(names, [&lowered](const std::string& existing) { return Lower(Trim(existing)) == lowered; });
		}

		// Name rules shared by every brush kind; `kind` is e.g. "ground brush".
		void CheckBrushName(std::vector<std::string>& problems, std::string_view kind, std::string_view name, std::span<const std::string> existing) {
			if (name.empty()) {
				problems.push_back(std::format("The {} needs a name.", kind));
			} else if (ContainsIgnoreCase(existing, name)) {
				problems.push_back(std::format("A brush named \"{}\" already exists.", name));
			}
		}

		void CheckChance(std::vector<std::string>& problems, uint16_t id, const std::optional<int>& chance) {
			if (!chance) {
				problems.push_back(std::format("Item {} needs a whole number as its chance.", id));
			} else if (*chance < 0) {
				problems.push_back(std::format("Item {} has a negative chance.", id));
			}
		}

		// The loaders add a pool's chances up in an int: a larger sum would overflow it.
		template <typename Entry>
		void CheckChanceTotal(std::vector<std::string>& problems, std::string_view pool, std::span<const Entry> entries) {
			int64_t total = 0;
			for (const Entry& entry : entries) {
				total += std::max(entry.chance.value_or(0), 0);
			}
			if (total > std::numeric_limits<int>::max()) {
				problems.push_back(std::format("The chances of {} add up to more than {}.", pool, std::numeric_limits<int>::max()));
			}
		}

		void CheckGround(std::vector<std::string>& problems, const ExportInput& input) {
			const GroundDraft& ground = input.ground;
			CheckBrushName(problems, "ground brush", Trim(ground.name), input.existing_brush_names);
			if (ground.variants.empty()) {
				problems.emplace_back("The ground brush has no items: add at least one.");
			} else {
				std::set<uint16_t> seen;
				for (const GroundVariant& variant : ground.variants) {
					if (!seen.insert(variant.id).second) {
						problems.push_back(std::format("Item {} is listed twice in the ground brush.", variant.id));
					}
					CheckChance(problems, variant.id, variant.chance);
					if (!variant.is_ground) {
						problems.push_back(std::format("Item {} is not a ground item.", variant.id));
					}
					if (variant.in_other_brush) {
						problems.push_back(std::format("Item {} already belongs to another brush.", variant.id));
					}
				}
				if (std::ranges::none_of(ground.variants, [](const GroundVariant& variant) { return variant.chance.value_or(0) > 0; })) {
					problems.emplace_back("At least one ground item needs a chance above 0.");
				}
				CheckChanceTotal(problems, "the ground brush", std::span<const GroundVariant>(ground.variants));
			}
			if (ground.z_order < 0) {
				problems.emplace_back("The z-order cannot be negative.");
			}
			if (ground.use_border && !input.export_border) {
				problems.emplace_back("\"Use the border\" needs the border to be exported together with the ground.");
			}
		}

		void CheckWall(std::vector<std::string>& problems, const ExportInput& input) {
			const WallDraft& wall = input.wall;
			CheckBrushName(problems, "wall brush", Trim(wall.name), input.existing_brush_names);
			if (wall.empty()) {
				problems.emplace_back("The wall brush has no items: add at least one.");
				return;
			}
			// One item has one alignment: the loader stores it on the item, so a second one would win.
			std::set<uint16_t> seen;
			for (const WallAlignment alignment : AllWallAlignments()) {
				const std::vector<WallItem>& items = wall.at(alignment);
				for (const WallItem& item : items) {
					if (!seen.insert(item.id).second) {
						problems.push_back(std::format("Item {} is listed twice in the wall brush.", item.id));
					}
					CheckChance(problems, item.id, item.chance);
					if (item.is_ground) {
						problems.push_back(std::format("Item {} is a ground item, not a wall piece.", item.id));
					}
					if (item.in_other_brush) {
						problems.push_back(std::format("Item {} already belongs to another brush.", item.id));
					}
				}
				if (!items.empty() && std::ranges::none_of(items, [](const WallItem& item) { return item.chance.value_or(0) > 0; })) {
					problems.push_back(std::format("The \"{}\" alignment needs an item with a chance above 0.", WallAlignmentKey(alignment)));
				}
				CheckChanceTotal(problems, std::format("the \"{}\" alignment", WallAlignmentKey(alignment)), std::span<const WallItem>(items));
			}
		}

		void CheckDoodad(std::vector<std::string>& problems, const ExportInput& input) {
			const DoodadDraft& doodad = input.doodad;
			CheckBrushName(problems, "doodad brush", Trim(doodad.name), input.existing_brush_names);
			if (doodad.items.empty()) {
				problems.emplace_back("The doodad brush has no items: add at least one.");
			} else {
				std::set<uint16_t> seen;
				for (const DoodadItem& item : doodad.items) {
					if (!seen.insert(item.id).second) {
						problems.push_back(std::format("Item {} is listed twice in the doodad brush.", item.id));
					}
					CheckChance(problems, item.id, item.chance);
				}
				if (std::ranges::none_of(doodad.items, [](const DoodadItem& item) { return item.chance.value_or(0) > 0; })) {
					problems.emplace_back("At least one doodad item needs a chance above 0.");
				}
				CheckChanceTotal(problems, "the doodad brush", std::span<const DoodadItem>(doodad.items));
			}
			if (doodad.thickness < 1 || doodad.thickness_ceiling > kMaxThickness || doodad.thickness > doodad.thickness_ceiling) {
				problems.push_back(std::format("The thickness must be a/b with 1 <= a <= b <= {}.", kMaxThickness));
			}
		}

		void CheckTileset(std::vector<std::string>& problems, std::string_view kind, const TilesetTarget& target, TilesetPalette palette, std::span<const std::string> existing) {
			const std::string_view name = Trim(target.name);
			switch (target.mode) {
				case TilesetTarget::Mode::None:
					return;
				case TilesetTarget::Mode::Existing:
					if (!ContainsIgnoreCase(existing, name)) {
						problems.push_back(std::format("The {} tileset \"{}\" does not exist.", PaletteName(palette), name));
					}
					return;
				case TilesetTarget::Mode::New:
					if (name.empty()) {
						problems.push_back(std::format("The new tileset of the {} needs a name.", kind));
					} else if (ContainsIgnoreCase(existing, name)) {
						problems.push_back(std::format("A {} tileset named \"{}\" already exists: choose it from the list instead.", PaletteName(palette), name));
					}
					return;
			}
		}

	} // namespace

	std::span<const Pool> AllPools() noexcept {
		return kPools;
	}

	std::string_view Label(Pool pool) noexcept {
		switch (pool) {
			case Pool::UnregisteredBorders:
				return "Unregistered borders";
			case Pool::UnassignedGrounds:
				return "Unassigned grounds";
			case Pool::GroundsWithoutBorder:
				return "Grounds without a border";
			case Pool::MountainPieces:
				return "Mountain pieces";
		}
		return {};
	}

	bool InPool(Pool pool, const ItemFacts& facts) noexcept {
		const bool unused = !facts.registered_border && !facts.in_brush && !facts.in_doodad_brush;
		switch (pool) {
			case Pool::UnregisteredBorders:
				return facts.border_like && !facts.ground && unused;
			case Pool::UnassignedGrounds:
				// A doodad brush may place a ground too; only a ground brush makes it "assigned".
				return facts.ground && !facts.in_brush;
			case Pool::GroundsWithoutBorder:
				return facts.ground && facts.in_borderless_ground_brush && !facts.unpassable;
			case Pool::MountainPieces:
				return facts.unpassable && facts.blocks_missiles && (facts.ground || facts.border_like) && unused;
		}
		return false;
	}

	std::vector<std::vector<uint16_t>> GroupConsecutive(std::vector<uint16_t> ids) {
		std::ranges::sort(ids);
		const auto [first_duplicate, end] = std::ranges::unique(ids);
		ids.erase(first_duplicate, end);

		std::vector<std::vector<uint16_t>> groups;
		for (const uint16_t id : ids) {
			if (groups.empty() || groups.back().back() + 1 != id) {
				groups.emplace_back();
			}
			groups.back().push_back(id);
		}
		return groups;
	}

	std::vector<std::vector<uint16_t>> GroupByName(std::span<const NamedItem> items) {
		std::map<std::string, std::set<uint16_t>> by_name;
		std::set<uint16_t> unnamed;
		for (const NamedItem& item : items) {
			const std::string key = Lower(Trim(item.name));
			if (key.empty()) {
				unnamed.insert(item.id);
			} else {
				by_name[key].insert(item.id);
			}
		}

		std::vector<std::vector<uint16_t>> groups;
		groups.reserve(by_name.size() + unnamed.size());
		for (const auto& [name, ids] : by_name) {
			groups.emplace_back(ids.begin(), ids.end());
		}
		for (const uint16_t id : unnamed) {
			groups.push_back({ id });
		}
		std::ranges::sort(groups, [](const std::vector<uint16_t>& a, const std::vector<uint16_t>& b) { return a.front() < b.front(); });
		return groups;
	}

	std::span<const Edge> AllEdges() noexcept {
		return kEdges;
	}

	std::string_view EdgeKey(Edge edge) noexcept {
		return kEdgeInfo[static_cast<size_t>(edge)].key;
	}

	std::string_view EdgeLabel(Edge edge) noexcept {
		return kEdgeInfo[static_cast<size_t>(edge)].label;
	}

	EdgeCell PreviewCell(Edge edge) noexcept {
		// Follows GroundBrush's border table: the edge names the neighbour that holds the ground.
		switch (edge) {
			case Edge::N:
				return { .row = 2, .column = 1 };
			case Edge::E:
				return { .row = 1, .column = 0 };
			case Edge::S:
				return { .row = 0, .column = 1 };
			case Edge::W:
				return { .row = 1, .column = 2 };
			case Edge::CNW:
				return { .row = 2, .column = 2 };
			case Edge::CNE:
				return { .row = 2, .column = 0 };
			case Edge::CSW:
				return { .row = 0, .column = 2 };
			case Edge::CSE:
				return { .row = 0, .column = 0 };
			case Edge::DNW:
				return { .inner = true, .row = 0, .column = 0 };
			case Edge::DNE:
				return { .inner = true, .row = 0, .column = 1 };
			case Edge::DSW:
				return { .inner = true, .row = 1, .column = 0 };
			case Edge::DSE:
				return { .inner = true, .row = 1, .column = 1 };
		}
		return {};
	}

	std::string_view PreviewLabel(Edge edge) noexcept {
		switch (edge) {
			case Edge::N:
				return EdgeKey(Edge::S);
			case Edge::S:
				return EdgeKey(Edge::N);
			case Edge::E:
				return EdgeKey(Edge::W);
			case Edge::W:
				return EdgeKey(Edge::E);
			case Edge::CNW:
				return EdgeKey(Edge::CSE);
			case Edge::CSE:
				return EdgeKey(Edge::CNW);
			case Edge::CNE:
				return EdgeKey(Edge::CSW);
			case Edge::CSW:
				return EdgeKey(Edge::CNE);
			default:
				return EdgeKey(edge); // inner corners
		}
	}

	bool BorderDraft::empty() const noexcept {
		return std::ranges::none_of(edges, [](const std::optional<uint16_t>& id) { return id.has_value(); });
	}

	BorderDraft SuggestBorder(std::span<const uint16_t> group) {
		BorderDraft draft;
		for (size_t index = 0; index < EdgeCount && index < group.size(); ++index) {
			draft.edges[index] = group[index];
		}
		return draft;
	}

	namespace {

		// A side counts as covered when most of its length has pixels near it.
		constexpr double kCoveredSide = 0.6;

		bool At(const PieceMask& mask, int x, int y) {
			return mask.opaque[static_cast<size_t>(y) * static_cast<size_t>(mask.width) + static_cast<size_t>(x)];
		}

		// Share of the positions along a side that have an opaque pixel within `band` of it.
		double SideCoverage(const PieceMask& mask, int band, bool horizontal, bool far_side) {
			const int length = horizontal ? mask.width : mask.height;
			const int depth = horizontal ? mask.height : mask.width;
			int covered = 0;
			for (int along = 0; along < length; ++along) {
				for (int in = 0; in < band; ++in) {
					const int across = far_side ? depth - 1 - in : in;
					const bool hit = horizontal ? At(mask, along, across) : At(mask, across, along);
					if (hit) {
						++covered;
						break;
					}
				}
			}
			return length > 0 ? static_cast<double>(covered) / length : 0.0;
		}

		int CornerCount(const PieceMask& mask, int band, bool right, bool bottom) {
			int count = 0;
			for (int dy = 0; dy < band; ++dy) {
				for (int dx = 0; dx < band; ++dx) {
					const int x = right ? mask.width - 1 - dx : dx;
					const int y = bottom ? mask.height - 1 - dy : dy;
					count += At(mask, x, y) ? 1 : 0;
				}
			}
			return count;
		}

	} // namespace

	std::optional<Edge> ClassifyBorderPiece(const PieceMask& mask) {
		if (mask.width <= 0 || mask.height <= 0 || mask.opaque.size() != static_cast<size_t>(mask.width) * static_cast<size_t>(mask.height)) {
			return std::nullopt;
		}
		const int band = std::max(1, std::min(mask.width, mask.height) / 4);
		const bool top = SideCoverage(mask, band, true, false) >= kCoveredSide;
		const bool bottom = SideCoverage(mask, band, true, true) >= kCoveredSide;
		const bool left = SideCoverage(mask, band, false, false) >= kCoveredSide;
		const bool right = SideCoverage(mask, band, false, true) >= kCoveredSide;
		const int sides = static_cast<int>(top) + static_cast<int>(bottom) + static_cast<int>(left) + static_cast<int>(right);

		if (sides == 1) {
			return top ? Edge::N : bottom ? Edge::S : left ? Edge::W : Edge::E;
		}
		if (sides == 2 && top != bottom && left != right) {
			return top ? (left ? Edge::DNW : Edge::DNE) : (left ? Edge::DSW : Edge::DSE);
		}
		if (sides != 0) {
			return std::nullopt; // opposite sides or more: not a border piece shape
		}

		// No covered side: a patch in one corner, and only there.
		const std::array<int, 4> corners {
			CornerCount(mask, band, false, false),
			CornerCount(mask, band, true, false),
			CornerCount(mask, band, false, true),
			CornerCount(mask, band, true, true),
		};
		const size_t best = static_cast<size_t>(std::ranges::max_element(corners) - corners.begin());
		if (corners[best] == 0) {
			return std::nullopt;
		}
		for (size_t index = 0; index < corners.size(); ++index) {
			if (index != best && corners[index] * 2 > corners[best]) {
				return std::nullopt; // two corners about as full: unclear
			}
		}
		static constexpr std::array<Edge, 4> kCornerEdges { Edge::CNW, Edge::CNE, Edge::CSW, Edge::CSE };
		return kCornerEdges[best];
	}

	BorderSuggestion SuggestBorderByShape(std::span<const uint16_t> group, std::span<const std::optional<PieceMask>> masks) {
		BorderSuggestion suggestion;
		std::vector<uint16_t> leftover;
		for (size_t index = 0; index < group.size(); ++index) {
			const std::optional<Edge> edge = index < masks.size() && masks[index] ? ClassifyBorderPiece(*masks[index]) : std::nullopt;
			if (edge && !suggestion.draft.at(*edge)) {
				suggestion.draft.set(*edge, group[index]);
			} else {
				leftover.push_back(group[index]);
			}
		}
		size_t next = 0;
		for (const Edge edge : AllEdges()) {
			if (next < leftover.size() && !suggestion.draft.at(edge)) {
				suggestion.draft.set(edge, leftover[next]);
				suggestion.unsure.push_back(leftover[next]);
				++next;
			}
		}
		return suggestion;
	}

	CandidateClick DecideCandidateClick(std::optional<size_t> hit, std::optional<size_t> selected) noexcept {
		if (!hit) {
			return CandidateClick::None;
		}
		return hit == selected ? CandidateClick::PickSelected : CandidateClick::Select;
	}

	std::optional<uint16_t> BrushItemId(uint32_t server_id) noexcept {
		if (server_id > std::numeric_limits<uint16_t>::max()) {
			return std::nullopt;
		}
		return static_cast<uint16_t>(server_id);
	}

	int ChanceForNewItem(bool first_item) noexcept {
		return first_item ? kMainChance : kVariantChance;
	}

	std::vector<GroundVariant> SuggestVariants(std::span<const uint16_t> group) {
		std::vector<GroundVariant> variants;
		variants.reserve(group.size());
		for (const uint16_t id : group) {
			variants.push_back({ .id = id, .chance = ChanceForNewItem(variants.empty()) });
		}
		return variants;
	}

	std::optional<int> ParseChance(std::string_view text) noexcept {
		text = Trim(text);
		int value = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
		if (text.empty() || error != std::errc() || end != text.data() + text.size()) {
			return std::nullopt;
		}
		return value;
	}

	std::span<const WallAlignment> AllWallAlignments() noexcept {
		return kWallAlignments;
	}

	std::string_view WallAlignmentKey(WallAlignment alignment) noexcept {
		return kWallAlignmentInfo[static_cast<size_t>(alignment)].key;
	}

	std::string_view WallAlignmentLabel(WallAlignment alignment) noexcept {
		return kWallAlignmentInfo[static_cast<size_t>(alignment)].label;
	}

	bool WallDraft::empty() const noexcept {
		return std::ranges::all_of(alignments, [](const std::vector<WallItem>& items) { return items.empty(); });
	}

	std::optional<uint16_t> WallDraft::LookId() const noexcept {
		for (const std::vector<WallItem>& items : alignments) {
			if (!items.empty()) {
				return items.front().id;
			}
		}
		return std::nullopt;
	}

	std::vector<DoodadItem> SuggestDoodadItems(std::span<const uint16_t> group) {
		std::vector<DoodadItem> items;
		items.reserve(group.size());
		for (const uint16_t id : group) {
			items.push_back({ .id = id, .chance = kDoodadItemChance });
		}
		return items;
	}

	std::string_view PaletteName(TilesetPalette palette) noexcept {
		switch (palette) {
			case TilesetPalette::Terrain:
				return "Terrain";
			case TilesetPalette::Doodad:
				return "Doodad";
		}
		return {};
	}

	std::vector<std::string> Validate(const ExportInput& input) {
		std::vector<std::string> problems;
		if (!input.export_border && !input.export_ground && !input.export_wall && !input.export_doodad) {
			problems.emplace_back("Choose what to export: a border, a ground, a wall or a doodad brush.");
			return problems;
		}

		if (input.export_border && input.border.empty()) {
			problems.emplace_back("The border has no edges: assign at least one item.");
		}
		if (input.export_ground) {
			CheckGround(problems, input);
			CheckTileset(problems, "ground brush", input.ground_tileset, TilesetPalette::Terrain, input.existing_terrain_tilesets);
		}
		if (input.export_wall) {
			CheckWall(problems, input);
			CheckTileset(problems, "wall brush", input.wall_tileset, TilesetPalette::Terrain, input.existing_terrain_tilesets);
		}
		if (input.export_doodad) {
			CheckDoodad(problems, input);
			CheckTileset(problems, "doodad brush", input.doodad_tileset, TilesetPalette::Doodad, input.existing_doodad_tilesets);
		}

		// The brushes of one export share the brush name space with each other too.
		std::vector<std::string> names;
		const auto add = [&](bool exported, const std::string& name) {
			if (!exported || Trim(name).empty()) {
				return;
			}
			if (ContainsIgnoreCase(names, Trim(name))) {
				problems.push_back(std::format("Two brushes in this export are named \"{}\".", Trim(name)));
			}
			names.emplace_back(Trim(name));
		};
		add(input.export_ground, input.ground.name);
		add(input.export_wall, input.wall.name);
		add(input.export_doodad, input.doodad.name);
		return problems;
	}

	std::optional<uint32_t> NextBorderId(std::span<const uint32_t> existing_border_ids) noexcept {
		const auto highest = std::ranges::max_element(existing_border_ids);
		if (highest == existing_border_ids.end()) {
			return 1;
		}
		if (*highest == std::numeric_limits<uint32_t>::max()) {
			return std::nullopt; // no id is above it
		}
		return *highest + 1;
	}

	std::string ExportSummary(const ExportInput& input, std::optional<uint32_t> border_id) {
		std::vector<std::string> parts;
		if (border_id) {
			parts.push_back(std::format("border {}", *border_id));
		}
		if (input.export_ground) {
			parts.push_back(std::format("ground brush \"{}\"", Trim(input.ground.name)));
		}
		if (input.export_wall) {
			parts.push_back(std::format("wall brush \"{}\"", Trim(input.wall.name)));
		}
		if (input.export_doodad) {
			parts.push_back(std::format("doodad brush \"{}\"", Trim(input.doodad.name)));
		}
		std::string text;
		for (size_t index = 0; index < parts.size(); ++index) {
			if (index > 0) {
				text += index + 1 == parts.size() ? " and " : ", ";
			}
			text += parts[index];
		}
		return text;
	}

} // namespace BrushCreator
