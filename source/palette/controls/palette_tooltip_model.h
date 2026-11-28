//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_CONTROLS_PALETTE_TOOLTIP_MODEL_H_
#define RME_PALETTE_CONTROLS_PALETTE_TOOLTIP_MODEL_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Pure model of the delayed palette tooltip: what it says and when it appears. No wx, brush or
// item-store access; the grid collects the facts and owns the popup.
namespace PaletteTooltip {

	// How long the pointer has to rest on one cell before the tooltip shows.
	inline constexpr std::chrono::milliseconds kDelay { 1000 };

	// The item properties a mapper cares about, read from one item definition.
	struct ItemFlagFacts {
		bool unpassable = false;
		bool moveable = false;
		bool pickupable = false;
		bool stackable = false;
		bool block_missiles = false;
		bool block_pathfinder = false;
		bool has_elevation = false;
		bool floor_change = false;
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

	// Flag names of one item, in a fixed order. Every item gets either Unpassable or Walkable and
	// either Moveable or Unmovable, so the most asked-about facts are always there.
	[[nodiscard]] std::vector<std::string_view> DescribeFlags(const ItemFlagFacts& flags);

	struct Facts {
		std::string_view name;
		std::string_view kind;
		std::span<const uint32_t> item_ids;
		// One entry per id that has a definition; may be shorter than item_ids.
		std::span<const ItemFlagFacts> items;
	};

	struct Limits {
		size_t ids = 8;
		size_t flags = 14;
	};

	// Multi-line text: name, brush kind, item ids, the union of their flags and whether any of
	// them decays. Long lists end with "+N more".
	[[nodiscard]] std::string Build(const Facts& facts, Limits limits = {});

	// When the tooltip of the hovered cell is due. Moving to another cell (or off the grid)
	// restarts the wait; a cell shows its tooltip once per hover.
	class HoverDelay {
	public:
		using Clock = std::chrono::steady_clock;

		// Returns true when the hovered cell changed, so a shown tooltip must be hidden.
		bool Hover(int index, Clock::time_point now) noexcept {
			if (index == index_) {
				return false;
			}
			index_ = index;
			since_ = now;
			shown_ = false;
			return true;
		}
		void Reset() noexcept {
			index_ = -1;
			shown_ = false;
		}
		// The cell whose tooltip should show now, if any.
		[[nodiscard]] std::optional<int> Due(Clock::time_point now) const noexcept {
			if (index_ < 0 || shown_ || now - since_ < kDelay) {
				return std::nullopt;
			}
			return index_;
		}
		void MarkShown() noexcept {
			shown_ = true;
		}
		// Time left until the hovered cell's tooltip is due; zero when nothing is waiting. A
		// timer that fires a little early uses it to try again instead of dropping the tip.
		[[nodiscard]] std::chrono::milliseconds Remaining(Clock::time_point now) const noexcept {
			if (index_ < 0 || shown_) {
				return std::chrono::milliseconds::zero();
			}
			const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(now - since_);
			return waited >= kDelay ? std::chrono::milliseconds::zero() : kDelay - waited;
		}
		[[nodiscard]] int HoveredIndex() const noexcept {
			return index_;
		}

	private:
		int index_ = -1;
		bool shown_ = false;
		Clock::time_point since_ {};
	};

} // namespace PaletteTooltip

#endif
