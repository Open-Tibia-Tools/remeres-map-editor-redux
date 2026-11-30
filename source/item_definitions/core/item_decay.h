//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_ITEM_DEFINITIONS_CORE_ITEM_DECAY_H_
#define RME_ITEM_DEFINITIONS_CORE_ITEM_DECAY_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

enum class ItemDecayState : uint8_t {
	Permanent = 0,
	Transforms,
	Vanishes,
	Loop,
	Invalid,
};

struct ItemDecayInfo {
	bool configured = false;
	bool target_known = false;
	uint32_t target_id = 0;
	bool duration_known = false;
	uint32_t duration_seconds = 0;
};

struct ItemDecayNode {
	uint32_t id = 0;
	ItemDecayInfo info {};
};

enum class ItemDecayAttribute : uint8_t {
	NotDecay = 0,
	Applied,
	DurationOnly,
};

[[nodiscard]] ItemDecayAttribute ApplyItemDecayAttribute(
	std::string_view key,
	std::string_view value,
	std::optional<ItemDecayInfo>& decay
);

[[nodiscard]] std::vector<ItemDecayState> ResolveItemDecayStates(std::span<const ItemDecayNode> nodes);

#endif
