//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "brushes/ground/border_variant_choice.h"

#include <algorithm>

namespace {

	bool Contains(const std::vector<uint32_t>& sorted_ids, uint32_t id) {
		return std::binary_search(sorted_ids.begin(), sorted_ids.end(), id);
	}

} // namespace

void NormalizeBorderIds(std::vector<uint32_t>& ids) {
	std::sort(ids.begin(), ids.end());
	ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
}

std::optional<std::size_t> ChooseBorderVariant(const BorderVariantIdSets& sets, std::span<const uint32_t> observed_border_ids) {
	if (sets.variant_ids.empty()) {
		return std::nullopt;
	}
	std::vector<std::size_t> scores(sets.variant_ids.size(), 0);
	for (const uint32_t id : observed_border_ids) {
		if (id == 0 || Contains(sets.default_ids, id)) {
			continue;
		}
		std::optional<std::size_t> owner;
		bool ambiguous = false;
		for (std::size_t index = 0; index < sets.variant_ids.size(); ++index) {
			if (!Contains(sets.variant_ids[index], id)) {
				continue;
			}
			if (owner) {
				ambiguous = true;
				break;
			}
			owner = index;
		}
		if (owner && !ambiguous) {
			++scores[*owner];
		}
	}

	std::optional<std::size_t> best;
	std::size_t best_score = 0;
	bool tied = false;
	for (std::size_t index = 0; index < scores.size(); ++index) {
		if (scores[index] == 0) {
			continue;
		}
		if (scores[index] > best_score) {
			best = index;
			best_score = scores[index];
			tied = false;
		} else if (scores[index] == best_score) {
			tied = true;
		}
	}
	return tied ? std::nullopt : best;
}
