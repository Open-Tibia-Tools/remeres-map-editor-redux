//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_ITEM_DEFINITIONS_CORE_ITEM_DECAY_H_
#define RME_ITEM_DEFINITIONS_CORE_ITEM_DECAY_H_

#include "item_definitions/core/item_definition_types.h"

#include <optional>
#include <span>
#include <string_view>
#include <vector>

// Pure decay-chain resolution: what eventually happens to an item that decays. No item store,
// XML or wx access; the loader feeds it the parsed decay info of every item.

// What an items.xml <attribute key=... value=...> does to an item's decay, with the key already
// lower-cased: "decayto" sets the target (a value that is not a whole unsigned number leaves
// it unknown), "decaytime"/"decay" mark the item as decaying without a target, "duration" sets
// the time. Returns Applied when the key makes the item decay, DurationOnly for "duration" and
// NotDecay for any other key or an empty value; `decay` is created only when the key is used.
enum class ItemDecayAttribute : uint8_t { NotDecay, Applied, DurationOnly };
[[nodiscard]] ItemDecayAttribute ApplyItemDecayAttribute(std::string_view key, std::string_view value, std::optional<ItemDecayInfo>& decay);

struct ItemDecayNode {
	ServerItemId id = 0;
	ItemDecayInfo info;
};

// One state per node, in node order. Follows decayTo links until the chain ends:
// - an item that does not decay: Permanent;
// - a chain that ends on an item that does not decay: Transforms;
// - a chain that reaches decayTo 0: Vanishes;
// - a chain that comes back to an item it already passed: Loop;
// - a decaying item without a usable decayTo, or a decayTo id that does not exist: Invalid.
[[nodiscard]] std::vector<ItemDecayState> ResolveItemDecayStates(std::span<const ItemDecayNode> nodes);

// Higher is more worth flagging: Invalid > Loop > Vanishes > Transforms > Permanent.
[[nodiscard]] int ItemDecayStatePriority(ItemDecayState state) noexcept;
// The state to show for a brush with several items: the one most worth flagging.
[[nodiscard]] ItemDecayState WorstItemDecayState(ItemDecayState a, ItemDecayState b) noexcept;
[[nodiscard]] std::string_view ItemDecayStateLabel(ItemDecayState state) noexcept;

#endif
