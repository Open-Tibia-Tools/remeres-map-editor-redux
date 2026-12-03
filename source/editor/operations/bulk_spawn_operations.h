//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#ifndef RME_EDITOR_OPERATIONS_BULK_SPAWN_OPERATIONS_H_
#define RME_EDITOR_OPERATIONS_BULK_SPAWN_OPERATIONS_H_

#include <cstddef>
#include <optional>
#include <span>

class Editor;
class Tile;

namespace EditorOperations {

	inline constexpr int kMinSpawnSize = 1;
	inline constexpr int kMinSpawnTimerSeconds = 1;
	inline constexpr int kMaxSpawnTimerSeconds = 86400;

	struct BulkSpawnSelectionSummary {
		std::size_t spawn_count = 0;
		std::size_t monster_count = 0;
		std::optional<int> common_spawn_size;
		std::optional<int> common_monster_spawntime;
		int initial_spawn_size = 1;
		int initial_monster_spawntime = 60;
	};

	[[nodiscard]] BulkSpawnSelectionSummary SummarizeSelectedSpawnsAndCreatures(std::span<Tile* const> tiles) noexcept;

	[[nodiscard]] int ClampSpawnSize(int value, int max_radius) noexcept;
	[[nodiscard]] int ClampSpawnTimer(int value) noexcept;

	[[nodiscard]] std::size_t ApplyBulkSpawnSize(Editor& editor, int new_size, int max_radius);
	[[nodiscard]] std::size_t ApplyBulkMonsterSpawnTimer(Editor& editor, int new_timer);

} // namespace EditorOperations

#endif // RME_EDITOR_OPERATIONS_BULK_SPAWN_OPERATIONS_H_
