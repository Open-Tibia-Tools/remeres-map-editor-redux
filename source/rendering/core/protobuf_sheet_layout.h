#ifndef RME_RENDERING_CORE_PROTOBUF_SHEET_LAYOUT_H_
#define RME_RENDERING_CORE_PROTOBUF_SHEET_LAYOUT_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

// Sprite sizes of protobuf (catalog-content.json) sprite sheets, indexed by "spritetype".
// Types 0-3 are the CipSoft layouts; 4-38 are the extended layouts used by OTClient and
// Assets Editor, all packed into the same 384x384 sheet.
namespace protobuf_sheet {
	inline constexpr int kSheetDimension = 384;

	struct SpriteSize {
		uint16_t width = 0;
		uint16_t height = 0;

		friend constexpr bool operator==(const SpriteSize&, const SpriteSize&) = default;
	};

	struct SheetCell {
		int column = 0;
		int row = 0;

		friend constexpr bool operator==(const SheetCell&, const SheetCell&) = default;
	};

	inline constexpr std::array<SpriteSize, 39> kSpriteSizes { {
		{ 32, 32 }, { 32, 64 }, { 64, 32 }, { 64, 64 },
		{ 32, 96 }, { 32, 128 }, { 32, 192 }, { 32, 384 },
		{ 64, 96 }, { 64, 128 }, { 64, 192 }, { 64, 384 },
		{ 96, 32 }, { 96, 64 }, { 96, 96 }, { 96, 128 }, { 96, 192 }, { 96, 384 },
		{ 128, 32 }, { 128, 64 }, { 128, 96 }, { 128, 128 }, { 128, 192 }, { 128, 384 },
		{ 192, 32 }, { 192, 64 }, { 192, 96 }, { 192, 128 }, { 192, 192 }, { 192, 384 },
		{ 384, 32 }, { 384, 64 }, { 384, 96 }, { 384, 128 }, { 384, 192 }, { 384, 384 },
		{ 256, 256 }, { 160, 160 }, { 320, 320 },
	} };

	// Sprite size for a catalog "spritetype", or nullopt for a type no client defines.
	[[nodiscard]] constexpr std::optional<SpriteSize> SpriteSizeForType(int64_t sprite_type) noexcept {
		if (sprite_type < 0 || sprite_type >= static_cast<int64_t>(kSpriteSizes.size())) {
			return std::nullopt;
		}
		return kSpriteSizes[static_cast<size_t>(sprite_type)];
	}

	// Number of whole sprites of this size in one sheet (sizes that do not divide 384,
	// e.g. 160 or 256, leave the rest of the sheet unused).
	[[nodiscard]] constexpr int SpritesPerSheet(SpriteSize size) noexcept {
		if (size.width == 0 || size.height == 0) {
			return 0;
		}
		return (kSheetDimension / size.width) * (kSheetDimension / size.height);
	}

	// Cell of the sprite at "offset" (sprite id minus the sheet's first id), filled row by
	// row from the top-left corner, or nullopt when the offset is outside the sheet.
	[[nodiscard]] constexpr std::optional<SheetCell> CellForOffset(SpriteSize size, uint32_t offset) noexcept {
		if (size.width == 0 || size.height == 0 || size.width > kSheetDimension || size.height > kSheetDimension) {
			return std::nullopt;
		}
		const uint32_t columns = static_cast<uint32_t>(kSheetDimension / size.width);
		const uint32_t rows = static_cast<uint32_t>(kSheetDimension / size.height);
		if (offset >= columns * rows) {
			return std::nullopt;
		}
		return SheetCell {
			.column = static_cast<int>(offset % columns),
			.row = static_cast<int>(offset / columns),
		};
	}
}

// Off-screen margin, in pixels, a tile must be culled with so its largest sprite never
// pops at the screen edge. A sprite is anchored at the bottom-right of its tile and
// extends (dimension - 32) pixels up and left, so the base margin only grows once a
// loaded sprite is larger than it.
[[nodiscard]] constexpr int SpriteCullingMarginPixels(int base_margin_pixels, int max_sprite_dimension) noexcept {
	return std::max(base_margin_pixels, max_sprite_dimension);
}

#endif
