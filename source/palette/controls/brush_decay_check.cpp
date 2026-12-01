//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "palette/controls/brush_decay_check.h"

#include "brushes/brush.h"
#include "brushes/door/door_brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/wall/wall_brush.h"
#include "item_definitions/core/item_definition_store.h"

#include <wx/window.h>

#include <algorithm>
#include <array>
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
			bool initialized = false;
			// Sorted contiguous pointer tables populated outside per-cell checks so paint paths allocate zero heap nodes.
			std::vector<const Brush*> all_known_brushes;
			std::vector<const Brush*> decaying_brushes;

			void Rebuild(std::vector<uint16_t>& scratch) {
				all_known_brushes.clear();
				decaying_brushes.clear();

				std::array<bool, static_cast<size_t>(WALL_HATCH_WINDOW) + 1> door_type_has_decay {};
				for (const auto& [name, entry] : g_brushes.getMap()) {
					if (!entry || !entry->is<WallBrush>()) {
						continue;
					}
					const auto* wb = entry->as<WallBrush>();
					for (const int align : { WALL_HORIZONTAL, WALL_VERTICAL, WALL_POLE }) {
						for (const auto& dt : wb->items.getDoorItems(align)) {
							if (dt.id == 0 || static_cast<size_t>(dt.type) >= door_type_has_decay.size()) {
								continue;
							}
							if (!door_type_has_decay[dt.type] && ItemHasDecay(g_item_definitions.get(dt.id))) {
								door_type_has_decay[dt.type] = true;
							}
						}
					}
				}

				const auto& brush_map = g_brushes.getMap();
				all_known_brushes.reserve(brush_map.size());
				for (const auto& [name, entry] : brush_map) {
					if (!entry) {
						continue;
					}
					const Brush* ptr = entry.get();
					all_known_brushes.push_back(ptr);
					if (ptr->is<RAWBrush>()) {
						continue;
					}
					bool decays = false;
					if (ptr->is<DoorBrush>()) {
						const DoorType dtype = ptr->as<DoorBrush>()->getDoorType();
						decays = (static_cast<size_t>(dtype) < door_type_has_decay.size()) && door_type_has_decay[dtype];
					} else {
						decays = ComputeBrushHasDecayUncached(*ptr, scratch);
					}
					if (decays) {
						decaying_brushes.push_back(ptr);
					}
				}

				std::ranges::sort(all_known_brushes);
				std::ranges::sort(decaying_brushes);
				brushes_gen = g_brushes.generation();
				defs_gen = g_item_definitions.generation();
				initialized = true;
			}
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
		if (!cache.initialized || cache.brushes_gen != brushes_gen || cache.defs_gen != defs_gen) {
			cache.Rebuild(scratch);
		}

		if (std::ranges::binary_search(cache.all_known_brushes, &brush)) {
			return std::ranges::binary_search(cache.decaying_brushes, &brush);
		}
		return ComputeBrushHasDecayUncached(brush, scratch);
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
