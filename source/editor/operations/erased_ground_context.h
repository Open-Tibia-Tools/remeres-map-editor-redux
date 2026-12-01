//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_EDITOR_OPERATIONS_ERASED_GROUND_CONTEXT_H_
#define RME_EDITOR_OPERATIONS_ERASED_GROUND_CONTEXT_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>
#include <utility>

// Draw on floor below: the ground brushes erased on a current-floor tile and its 8 neighbours. A
// scoped border pass on that tile counts them as owners of the borders they placed
// (BorderUpdate::Options::removed_ground_brushes), so it keeps those borders even where the active
// brush shares a border id.
namespace ErasedGroundContext {

	inline constexpr std::array<std::pair<int, int>, 9> kNeighbourhood { {
		{ -1, -1 },
		{ 0, -1 },
		{ 1, -1 },
		{ -1, 0 },
		{ 0, 0 },
		{ 1, 0 },
		{ -1, 1 },
		{ 0, 1 },
		{ 1, 1 },
	} };

	// At most one per tile of the 3x3 block, each brush once, in neighbourhood order.
	template <typename Brush>
	struct Brushes {
		std::array<const Brush*, kNeighbourhood.size()> brushes {};
		std::size_t count = 0;

		[[nodiscard]] std::span<const Brush* const> Span() const noexcept {
			return { brushes.data(), count };
		}
	};

	// `erased_at(x, y)` is the brush erased on that tile of the floor, or nullptr when none was.
	template <typename Brush, typename ErasedAt>
	[[nodiscard]] Brushes<Brush> Around(int x, int y, ErasedAt&& erased_at) {
		Brushes<Brush> out;
		for (const auto& [dx, dy] : kNeighbourhood) {
			const Brush* erased = erased_at(x + dx, y + dy);
			if (!erased) {
				continue;
			}
			const auto end = out.brushes.begin() + static_cast<std::ptrdiff_t>(out.count);
			if (std::find(out.brushes.begin(), end, erased) == end) {
				out.brushes[out.count++] = erased;
			}
		}
		return out;
	}

} // namespace ErasedGroundContext

#endif
