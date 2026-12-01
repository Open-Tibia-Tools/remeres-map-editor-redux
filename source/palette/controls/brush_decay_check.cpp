//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "palette/controls/brush_decay_check.h"

#include "brushes/brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/wall/wall_brush.h"
#include "item_definitions/core/item_definition_store.h"

#include <wx/window.h>

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace rme::ui::palette {

	namespace {

		std::vector<wxWindow*>& LiveTargets() {
			static std::vector<wxWindow*> targets;
			return targets;
		}

		[[nodiscard]] bool ComputeBrushHasDecayUncached(const Brush& brush, std::vector<uint16_t>& scratch) {
			if (brush.is<GroundBrush>()) {
				const auto* gb = brush.as<GroundBrush>();
				for (const auto& block : gb->getBorderItems()) {
					if (ItemHasDecay(g_item_definitions.get(block.id))) {
						return true;
					}
				}
				return false;
			}
			if (brush.is<WallBrush>()) {
				const auto* wb = brush.as<WallBrush>();
				for (int alignment = 0; alignment < WallBrushItems::WALL_ALIGNMENT_COUNT; ++alignment) {
					for (const auto& item : wb->items.getWallNode(alignment).items) {
						if (ItemHasDecay(g_item_definitions.get(item.id))) {
							return true;
						}
					}
				}
				return false;
			}

			scratch.clear();
			brush.getRelatedItems(scratch);
			for (const uint16_t id : scratch) {
				if (ItemHasDecay(g_item_definitions.get(id))) {
					return true;
				}
			}
			return false;
		}

		struct BrushDecayCache {
			uint64_t brushes_gen = 0;
			uint64_t defs_gen = 0;
			std::unordered_map<const Brush*, bool> entries;
		};

	} // namespace

	bool ItemHasDecay(const ItemDefinitionView& def) noexcept {
		return static_cast<bool>(def)
			&& (def.decayState() != ItemDecayState::Permanent || def.hasFlag(ItemFlag::Decays));
	}

	bool BrushHasDecay(const Brush& brush, std::vector<uint16_t>& scratch) {
		if (brush.is<RAWBrush>()) {
			const ServerItemId id = brush.as<RAWBrush>()->getItemID();
			return ItemHasDecay(g_item_definitions.get(id));
		}

		static BrushDecayCache cache;
		const uint64_t brushes_gen = g_brushes.generation();
		const uint64_t defs_gen = g_item_definitions.generation();
		if (cache.brushes_gen != brushes_gen || cache.defs_gen != defs_gen) {
			cache.entries.clear();
			cache.brushes_gen = brushes_gen;
			cache.defs_gen = defs_gen;
		}

		if (const auto it = cache.entries.find(&brush); it != cache.entries.end()) {
			return it->second;
		}
		const bool result = ComputeBrushHasDecayUncached(brush, scratch);
		cache.entries.emplace(&brush, result);
		return result;
	}

	void RegisterDecayIndicatorTarget(wxWindow* window) {
		if (!window) {
			return;
		}
		auto& targets = LiveTargets();
		if (std::ranges::find(targets, window) == targets.end()) {
			targets.push_back(window);
		}
	}

	void UnregisterDecayIndicatorTarget(wxWindow* window) {
		auto& targets = LiveTargets();
		std::erase(targets, window);
	}

	void RefreshDecayIndicatorTargets() {
		for (wxWindow* window : LiveTargets()) {
			if (window) {
				window->Refresh();
			}
		}
	}

} // namespace rme::ui::palette
