//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "brushes/creator/brush_creator_model.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <set>

namespace BrushCreator {

	namespace {

		constexpr std::array<Pool, 2> kPools { Pool::UnregisteredBorders, Pool::UnassignedGrounds };

		constexpr std::array<Edge, EdgeCount> kEdges {
			Edge::N, Edge::E, Edge::S, Edge::W, Edge::CNW, Edge::CNE, Edge::CSW, Edge::CSE, Edge::DNW, Edge::DNE, Edge::DSW, Edge::DSE,
		};

		struct EdgeInfo {
			std::string_view key;
			std::string_view label;
		};

		constexpr std::array<EdgeInfo, EdgeCount> kEdgeInfo { {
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
		}
		return {};
	}

	bool InPool(Pool pool, const ItemFacts& facts) noexcept {
		switch (pool) {
			case Pool::UnregisteredBorders:
				return facts.border_like && !facts.ground && !facts.registered_border && !facts.in_brush && !facts.in_doodad_brush;
			case Pool::UnassignedGrounds:
				// A doodad brush may place a ground too; only a ground brush makes it "assigned".
				return facts.ground && !facts.in_brush;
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

	std::vector<std::string> Validate(const ExportInput& input) {
		std::vector<std::string> problems;
		if (!input.export_border && !input.export_ground) {
			problems.emplace_back("Choose what to export: the border, the ground brush or both.");
			return problems;
		}

		if (input.export_border && input.border.empty()) {
			problems.emplace_back("The border has no edges: assign at least one item.");
		}

		if (input.export_ground) {
			const GroundDraft& ground = input.ground;
			const std::string_view name = Trim(ground.name);
			if (name.empty()) {
				problems.emplace_back("The ground brush needs a name.");
			} else {
				const std::string lowered = Lower(name);
				if (std::ranges::any_of(input.existing_brush_names, [&lowered](const std::string& existing) { return Lower(existing) == lowered; })) {
					problems.push_back(std::format("A brush named \"{}\" already exists.", name));
				}
			}
			if (ground.variants.empty()) {
				problems.emplace_back("The ground brush has no items: add at least one.");
			} else {
				std::set<uint16_t> seen;
				for (const GroundVariant& variant : ground.variants) {
					if (!seen.insert(variant.id).second) {
						problems.push_back(std::format("Item {} is listed twice in the ground brush.", variant.id));
					}
					if (!variant.chance) {
						problems.push_back(std::format("Item {} needs a whole number as its chance.", variant.id));
					} else if (*variant.chance < 0) {
						problems.push_back(std::format("Item {} has a negative chance.", variant.id));
					}
					if (!variant.is_ground) {
						problems.push_back(std::format("Item {} is not a ground item.", variant.id));
					}
				}
				if (std::ranges::none_of(ground.variants, [](const GroundVariant& variant) { return variant.chance.value_or(0) > 0; })) {
					problems.emplace_back("At least one ground item needs a chance above 0.");
				}
			}
			if (ground.z_order < 0) {
				problems.emplace_back("The z-order cannot be negative.");
			}
			if (ground.use_border && !input.export_border) {
				problems.emplace_back("\"Use the border\" needs the border to be exported together with the ground.");
			}
		}
		return problems;
	}

	uint32_t NextBorderId(std::span<const uint32_t> existing_border_ids) noexcept {
		const auto highest = std::ranges::max_element(existing_border_ids);
		return highest == existing_border_ids.end() ? 1 : *highest + 1;
	}

} // namespace BrushCreator
