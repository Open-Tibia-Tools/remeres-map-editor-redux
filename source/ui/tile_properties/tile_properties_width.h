//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_TILE_PROPERTIES_WIDTH_H_
#define RME_UI_TILE_PROPERTIES_WIDTH_H_

#include <algorithm>
#include <span>

namespace TilePropertiesWidth {

	// Container grid layout: columns and slot size (DIP) for large and small icons.
	inline constexpr int kLargeColumns = 6;
	inline constexpr int kSmallColumns = 12;
	inline constexpr float kLargeSlotSize = 38.0f;
	inline constexpr float kSmallSlotSize = 22.0f;
	// Both icon sizes fit in this width, so switching them never needs a wider pane.
	inline constexpr float kWidestRow = std::max(kLargeColumns * kLargeSlotSize, kSmallColumns * kSmallSlotSize);

	// Widest of the property sections. Hidden sections count too, because any of them can be shown later.
	[[nodiscard]] constexpr int WidestSection(std::span<const int> section_widths) noexcept {
		int widest = 0;
		for (const int width : section_widths) {
			widest = std::max(widest, width);
		}
		return widest;
	}

	// Width of the container grid. With a container shown it is that container's row; without one it
	// is the widest row any container can use, so the pane reserves it before a container is picked.
	[[nodiscard]] constexpr float ContainerGridWidth(bool has_container, int columns, float slot_size, float widest_row) noexcept {
		return has_container ? static_cast<float>(columns) * slot_size : widest_row;
	}

	// Width a vertical wxSplitterWindow needs so neither pane drops below its minimum.
	// The splitter keeps one border outside each pane and the sash between them.
	[[nodiscard]] constexpr int SplitterMinWidth(int left_min, int right_min, int sash, int border) noexcept {
		return border + left_min + sash + right_min + border;
	}

} // namespace TilePropertiesWidth

#endif
