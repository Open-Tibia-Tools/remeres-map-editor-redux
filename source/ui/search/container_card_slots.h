// SPDX-License-Identifier: MIT
#ifndef RME_UI_SEARCH_CONTAINER_CARD_SLOTS_H_
#define RME_UI_SEARCH_CONTAINER_CARD_SLOTS_H_

#include <cstddef>

// The item slots of a container card in the search results: the container
// itself and a row of the items inside it, cut by a "+N" badge when the card
// is too narrow. Free of wxWidgets so drawing and hit-testing share one tested rule.
namespace rme::ui::search {

	/// Pixel layout of the slots; every slot is a `size` square.
	struct ContainerSlotStrip {
		int main_x = 0;
		int main_y = 0;
		int row_x = 0;
		int row_y = 0;
		int size = 0;
		int step = 0;
		int right_limit = 0; ///< A row slot must end at or before this x to be drawn.
		size_t item_count = 0;

		/// How many row slots show items; the rest are counted by the "+N" badge.
		[[nodiscard]] constexpr size_t VisibleItems() const noexcept {
			size_t visible = 0;
			while (visible < item_count && row_x + static_cast<int>(visible) * step + size <= right_limit) {
				++visible;
			}
			return visible;
		}
	};

	/// A slot of the card: the container itself, an item of the row, or none
	/// (empty space, the "+N" badge, the text).
	struct ContainerSlot {
		enum class Kind {
			None,
			Container,
			Item,
		};

		Kind kind = Kind::None;
		size_t index = 0; ///< The item's place in the row, for Kind::Item.

		[[nodiscard]] constexpr bool operator==(const ContainerSlot&) const noexcept = default;

		[[nodiscard]] constexpr bool IsItem(size_t item) const noexcept {
			return kind == Kind::Item && index == item;
		}
	};

	/// The slot under (x, y), in the same coordinates as the strip.
	[[nodiscard]] constexpr ContainerSlot ContainerSlotAt(const ContainerSlotStrip& strip, int x, int y) noexcept {
		const auto inside = [&](int left, int top) {
			return x >= left && x < left + strip.size && y >= top && y < top + strip.size;
		};
		if (inside(strip.main_x, strip.main_y)) {
			return { ContainerSlot::Kind::Container, 0 };
		}
		const size_t visible = strip.VisibleItems();
		for (size_t i = 0; i < visible; ++i) {
			if (inside(strip.row_x + static_cast<int>(i) * strip.step, strip.row_y)) {
				return { ContainerSlot::Kind::Item, i };
			}
		}
		return {};
	}

} // namespace rme::ui::search

#endif
