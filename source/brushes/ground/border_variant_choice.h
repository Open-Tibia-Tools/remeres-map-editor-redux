//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_BRUSHES_GROUND_BORDER_VARIANT_CHOICE_H_
#define RME_BRUSHES_GROUND_BORDER_VARIANT_CHOICE_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

class GroundBrush;

// Ground border variants (<alternate_border name="..."> in grounds.xml, as in BME): a ground brush
// can carry other border sets besides its default one. Pure decisions, no map or wx access.

// The item ids each border set of a brush uses (autoborder pieces and specific-case items),
// sorted and unique. Built once when the brush loads.
struct BorderVariantIdSets {
	std::vector<uint32_t> default_ids;
	std::vector<std::vector<uint32_t>> variant_ids;
};

// Which variant to keep for a tile whose borders are recalculated without an explicit choice.
// Every observed border item (the 3x3 around the tile) that belongs to exactly one variant and
// not to the default set scores a point for that variant. The highest score wins; no score or a
// tie keeps the default set (nullopt).
[[nodiscard]] std::optional<std::size_t> ChooseBorderVariant(
	const BorderVariantIdSets& sets, std::span<const uint32_t> observed_border_ids
);

// Sorts and removes duplicates, so the sets can be searched with binary_search.
void NormalizeBorderIds(std::vector<uint32_t>& ids);

// The border set the user picked for one ground brush (the tool options, the palette picker or the
// menu): a variant index, or nullopt for the default set. Only painting with that brush uses it;
// every other recalculation infers variants from the map.
struct GroundBorderVariantSelection {
	const GroundBrush* brush = nullptr;
	std::optional<std::size_t> variant;
};

#endif
