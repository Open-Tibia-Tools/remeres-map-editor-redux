#include "app/main.h"

#include "test_server/tile_patch_writer.h"

#include "io/filehandle.h"
#include "io/iomap_otbm.h"
#include "io/otbm/otbm_types.h"
#include "io/otbm/tile_serialization_otbm.h"
#include "item_definitions/core/item_definition_store.h"
#include "map/map.h"
#include "map/tile.h"

#include <optional>

namespace TestServer {

	namespace {

		// Raw OTBM per request: base64 makes it 4/3 larger, and the position list
		// (about 20 bytes a tile) is added next to it.
		constexpr size_t MAX_OTBM_BYTES = 400 * 1024;
		constexpr size_t MAX_POSITIONS = 10'000;

		struct AreaKey {
			int32_t x = 0;
			int32_t y = 0;
			int32_t z = 0;
			bool operator==(const AreaKey&) const = default;
		};

		class PatchBuilder {
		public:
			PatchBuilder(const Map& map, const IOMapOTBM& iomap) :
				map(map), iomap(iomap) {
				begin();
			}

			void add(const TilePosition& position) {
				patch.positions.push_back(position);

				const Tile* tile = map.getTile(position.x, position.y, position.z);
				if (!tile || tile->size() == 0) {
					// Not in the tree: the server clears this position.
					return;
				}

				const AreaKey key { .x = position.x & 0xFF00, .y = position.y & 0xFF00, .z = position.z };
				if (area != key) {
					if (area) {
						writer.endNode();
					}
					writer.addNode(OTBM_TILE_AREA);
					writer.addU16(static_cast<uint16_t>(key.x));
					writer.addU16(static_cast<uint16_t>(key.y));
					writer.addU8(static_cast<uint8_t>(key.z));
					area = key;
				}
				TileSerializationOTBM::serializeTile(iomap, tile, writer);
			}

			[[nodiscard]] bool full() {
				return writer.getSize() >= MAX_OTBM_BYTES || patch.positions.size() >= MAX_POSITIONS;
			}

			[[nodiscard]] bool empty() const {
				return patch.positions.empty();
			}

			TilePatch finish() {
				if (area) {
					writer.endNode();
				}
				writer.endNode(); // map data
				writer.endNode(); // root

				TilePatch done = std::move(patch);
				done.otbm.reserve(4 + writer.getSize());
				done.otbm.append("OTBM");
				done.otbm.append(reinterpret_cast<const char*>(writer.getMemory()), writer.getSize());

				patch = {};
				begin();
				return done;
			}

		private:
			void begin() {
				writer.reset();
				area.reset();

				writer.addNode(0);
				writer.addU32(map.getVersion().otbm);
				writer.addU16(static_cast<uint16_t>(map.getWidth()));
				writer.addU16(static_cast<uint16_t>(map.getHeight()));
				writer.addU32(g_item_definitions.MajorVersion);
				writer.addU32(g_item_definitions.MinorVersion);
				writer.addNode(OTBM_MAP_DATA);
			}

			const Map& map;
			const IOMapOTBM& iomap;
			MemoryNodeFileWriteHandle writer;
			std::optional<AreaKey> area;
			TilePatch patch;
		};

	} // namespace

	std::vector<TilePatch> WriteTilePatches(const Map& map, std::span<const TilePosition> positions) {
		const IOMapOTBM iomap(map.getVersion());
		PatchBuilder builder(map, iomap);

		std::vector<TilePatch> patches;
		for (const TilePosition& position : positions) {
			builder.add(position);
			if (builder.full()) {
				patches.push_back(builder.finish());
			}
		}
		if (!builder.empty()) {
			patches.push_back(builder.finish());
		}
		return patches;
	}

} // namespace TestServer
