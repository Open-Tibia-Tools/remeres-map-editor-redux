#ifndef RME_UTIL_COMPOSITE_BOUNDS_H_
#define RME_UTIL_COMPOSITE_BOUNDS_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace SpriteComposite {

	struct OccupiedBounds {
		int origin_x = 0;
		int origin_y = 0;
		int width = 0;
		int height = 0;

		[[nodiscard]] constexpr bool IsEmpty() const noexcept
		{
			return width <= 0 || height <= 0;
		}
	};

	[[nodiscard]] inline bool HasVisiblePixels(const uint8_t* rgba, size_t pixel_count) noexcept
	{
		if (!rgba) {
			return false;
		}
		for (size_t i = 0; i < pixel_count; ++i) {
			if (rgba[i * 4 + 3] != 0) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] inline bool HasEmptyGridCells(int grid_width, int grid_height, std::span<const uint8_t> cell_occupied) noexcept
	{
		if (grid_width <= 0 || grid_height <= 0) {
			return false;
		}
		const size_t total = static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height);
		if (cell_occupied.size() < total) {
			return true;
		}
		for (size_t i = 0; i < total; ++i) {
			if (cell_occupied[i] == 0) {
				return true;
			}
		}
		return false;
	}

	/**
	 * @brief Computes the tight pixel bounding box of occupied sub-tile cells within a composite grid.
	 *
	 * Sub-tile coordinates follow Tibia `.dat` ordering where column `w` runs right-to-left
	 * (`w = grid_width - 1` at `x = 0`, `w = 0` at rightmost edge) and row `h` runs bottom-to-top
	 * (`h = grid_height - 1` at `y = 0`, `h = 0` at bottommost edge). `cell_occupied` uses index
	 * `w * grid_height + h`.
	 *
	 * Preserving whole grid cell dimensions ensures `1x1` border pieces retain their exact tile
	 * edge alignment while sparse multi-tile sprites (such as Tibia 7.40 `#919` with empty zero
	 * sub-tiles) collapse unused quadrants cleanly.
	 */
	[[nodiscard]] inline OccupiedBounds ComputeOccupiedGridBounds(
		int grid_width, int grid_height, std::span<const int> column_widths, std::span<const int> row_heights,
		std::span<const uint8_t> cell_occupied
	) noexcept
	{
		if (grid_width <= 0 || grid_height <= 0 || column_widths.size() < static_cast<size_t>(grid_width)
			|| row_heights.size() < static_cast<size_t>(grid_height)
			|| cell_occupied.size() < static_cast<size_t>(grid_width) * static_cast<size_t>(grid_height)) {
			return {};
		}

		bool any_occupied = false;
		int min_x = 0;
		int min_y = 0;
		int max_x = 0;
		int max_y = 0;

		for (int w = 0; w < grid_width; ++w) {
			const int cw = column_widths[static_cast<size_t>(w)];
			if (cw <= 0) {
				continue;
			}
			int part_x = 0;
			for (int col = w + 1; col < grid_width; ++col) {
				part_x += column_widths[static_cast<size_t>(col)];
			}
			for (int h = 0; h < grid_height; ++h) {
				if (cell_occupied[static_cast<size_t>(w) * static_cast<size_t>(grid_height) + static_cast<size_t>(h)] == 0) {
					continue;
				}
				const int rh = row_heights[static_cast<size_t>(h)];
				if (rh <= 0) {
					continue;
				}
				int part_y = 0;
				for (int row = h + 1; row < grid_height; ++row) {
					part_y += row_heights[static_cast<size_t>(row)];
				}
				if (!any_occupied) {
					min_x = part_x;
					min_y = part_y;
					max_x = part_x + cw;
					max_y = part_y + rh;
					any_occupied = true;
				} else {
					min_x = std::min(min_x, part_x);
					min_y = std::min(min_y, part_y);
					max_x = std::max(max_x, part_x + cw);
					max_y = std::max(max_y, part_y + rh);
				}
			}
		}

		if (!any_occupied) {
			return {};
		}
		return OccupiedBounds {
			.origin_x = min_x,
			.origin_y = min_y,
			.width = max_x - min_x,
			.height = max_y - min_y,
		};
	}

} // namespace SpriteComposite

#endif
