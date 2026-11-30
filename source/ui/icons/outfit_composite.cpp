// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "ui/icons/outfit_composite.h"

#include "game/outfit.h"
#include "rendering/core/graphics.h"
#include "rendering/core/template_image.h"

#include <algorithm>
#include <utility>

namespace rme::ui {

	// The one door to the outfit colour templates (GameSprite keeps them protected).
	class OutfitComposer {
	public:
		static TemplateImage* Template(GameSprite& sprite, int sprite_index, const Outfit& outfit) {
			return sprite.getTemplateImage(sprite_index, outfit);
		}
	};

	namespace {

		// Alpha-blends a part onto the composite; pixels outside it are clipped.
		void BlendPart(uint8_t* dst, int dst_w, int dst_h, const uint8_t* src, int src_w, int src_h, int at_x, int at_y) {
			for (int sy = 0; sy < src_h; ++sy) {
				const int dy = at_y + sy;
				if (dy < 0 || dy >= dst_h) {
					continue;
				}
				for (int sx = 0; sx < src_w; ++sx) {
					const int dx = at_x + sx;
					if (dx < 0 || dx >= dst_w) {
						continue;
					}
					const uint8_t* s = src + (static_cast<size_t>(sy) * src_w + sx) * 4;
					const uint8_t sa = s[3];
					if (sa == 0) {
						continue;
					}
					uint8_t* d = dst + (static_cast<size_t>(dy) * dst_w + dx) * 4;
					if (sa == 255) {
						d[0] = s[0];
						d[1] = s[1];
						d[2] = s[2];
						d[3] = 255;
						continue;
					}
					const float a = sa / 255.0f;
					const float inv_a = 1.0f - a;
					d[0] = static_cast<uint8_t>(s[0] * a + d[0] * inv_a);
					d[1] = static_cast<uint8_t>(s[1] * a + d[1] * inv_a);
					d[2] = static_cast<uint8_t>(s[2] * a + d[2] * inv_a);
					d[3] = std::max(d[3], sa);
				}
			}
		}

		// The colourised (template) or plain RGBA data of one part of one layer.
		std::unique_ptr<uint8_t[]> PartData(GameSprite& sprite, int w, int h, int layer, int dir, int addon, int pattern_z, int frame, const Outfit& outfit, bool is_mount, ImageDimensions& dimensions) {
			const size_t index = sprite.getIndex(w, h, layer, dir, addon, pattern_z, frame);
			if (sprite.layers == 2 || sprite.layers == 4 || (is_mount && sprite.layers > 1)) {
				if (index >= sprite.spriteList.size()) {
					return nullptr;
				}
				TemplateImage* image = OutfitComposer::Template(sprite, static_cast<int>(index), outfit);
				if (!image) {
					return nullptr;
				}
				dimensions = image->getDimensions();
				return image->getRGBAData();
			}
			if (index >= sprite.spriteList.size() || !sprite.spriteList[index]) {
				return nullptr;
			}
			dimensions = sprite.spriteList[index]->getDimensions();
			return sprite.spriteList[index]->getRGBAData();
		}

		// Layers drawn for a sprite: with two layers the second is the colour mask
		// of the first, with four the masks are layers 1 and 3. A mount draws only
		// its coloured first layer, as the map does.
		bool IsDrawnLayer(const GameSprite& sprite, int layer, bool is_mount) {
			if (is_mount && sprite.layers > 1) {
				return layer == 0;
			}
			if (sprite.layers == 2) {
				return layer == 0;
			}
			if (sprite.layers == 4) {
				return layer == 0 || layer == 2;
			}
			return true;
		}

		// Draws every part of one pattern; parts stack right-to-left and bottom-to-top.
		void DrawPattern(OutfitComposite& out, GameSprite& sprite, const Outfit& outfit, bool is_mount, int dir, int addon, int pattern_z, int frame, int base_x, int base_y) {
			const auto metrics = sprite.getOutfitLayoutMetrics(dir, addon, pattern_z, frame);
			for (int l = 0; l < sprite.layers; ++l) {
				if (!IsDrawnLayer(sprite, l, is_mount)) {
					continue;
				}
				for (int w = 0; w < sprite.width; ++w) {
					for (int h = 0; h < sprite.height; ++h) {
						ImageDimensions dimensions {};
						const auto data = PartData(sprite, w, h, l, dir, addon, pattern_z, frame, outfit, is_mount, dimensions);
						if (!data) {
							continue;
						}
						int x_offset = 0;
						for (int column = w + 1; column < metrics.num_columns; ++column) {
							x_offset += metrics.column_widths[column];
						}
						int y_offset = 0;
						for (int row = h + 1; row < metrics.num_rows; ++row) {
							y_offset += metrics.row_heights[row];
						}
						BlendPart(out.rgba.get(), out.width, out.height, data.get(), dimensions.width, dimensions.height, base_x + x_offset, base_y + y_offset);
					}
				}
			}
		}

		bool WearsAddon(const Outfit& outfit, int pattern_y) {
			if (pattern_y == 0) {
				return true;
			}
			return pattern_y - 1 < 31 && (outfit.lookAddon & (1 << (pattern_y - 1))) != 0;
		}

		int ClampFrame(const GameSprite& sprite, int frame) {
			return (frame > 0 && frame < sprite.frames) ? frame : 0;
		}

	} // namespace

	GameSprite* OutfitMountSprite(const Outfit& outfit) {
		return outfit.lookMount != 0 ? g_graphics.getCreatureSprite(outfit.lookMount) : nullptr;
	}

	OutfitComposite ComposeOutfit(GameSprite& sprite, const Outfit& outfit, Direction direction, int body_frame, int mount_frame) {
		OutfitComposite out;
		if (sprite.width < 1 || sprite.height < 1) {
			return out;
		}

		body_frame = ClampFrame(sprite, body_frame);
		const int dir = (sprite.pattern_x == 4) ? static_cast<int>(direction) : 0;

		GameSprite* mount = OutfitMountSprite(outfit);
		const int pattern_z = mount ? std::min<int>(1, sprite.pattern_z - 1) : 0;
		const int mount_dir = (mount && mount->pattern_x == 4) ? static_cast<int>(direction) : 0;
		if (mount) {
			mount_frame = ClampFrame(*mount, mount_frame);
		}

		// Bounds: the body at (0, 0), the mount shifted by its draw offset.
		int min_x = 0;
		int min_y = 0;
		int max_x = 0;
		int max_y = 0;
		const auto include = [&](const GameSprite::SpriteLayoutMetrics& metrics, int offset_x, int offset_y) {
			min_x = std::min(min_x, offset_x);
			min_y = std::min(min_y, offset_y);
			max_x = std::max(max_x, offset_x + metrics.total_width);
			max_y = std::max(max_y, offset_y + metrics.total_height);
		};
		for (int pattern_y = 0; pattern_y < sprite.pattern_y; ++pattern_y) {
			if (WearsAddon(outfit, pattern_y)) {
				include(sprite.getOutfitLayoutMetrics(dir, pattern_y, pattern_z, body_frame), 0, 0);
			}
		}
		std::pair<int, int> mount_offset { 0, 0 };
		if (mount) {
			mount_offset = mount->getDrawOffset();
			include(mount->getOutfitLayoutMetrics(mount_dir, 0, 0, mount_frame), -mount_offset.first, -mount_offset.second);
		}

		out.width = max_x - min_x;
		out.height = max_y - min_y;
		if (out.width <= 0 || out.height <= 0) {
			return {};
		}
		const size_t size = static_cast<size_t>(out.width) * out.height * 4;
		out.rgba = std::make_unique<uint8_t[]>(size);
		std::fill_n(out.rgba.get(), size, uint8_t { 0 });

		if (mount) {
			Outfit mount_outfit;
			mount_outfit.lookType = outfit.lookMount;
			mount_outfit.lookHead = outfit.lookMountHead;
			mount_outfit.lookBody = outfit.lookMountBody;
			mount_outfit.lookLegs = outfit.lookMountLegs;
			mount_outfit.lookFeet = outfit.lookMountFeet;
			DrawPattern(out, *mount, mount_outfit, true, mount_dir, 0, 0, mount_frame, -mount_offset.first - min_x, -mount_offset.second - min_y);
		}
		for (int pattern_y = 0; pattern_y < sprite.pattern_y; ++pattern_y) {
			if (WearsAddon(outfit, pattern_y)) {
				DrawPattern(out, sprite, outfit, false, dir, pattern_y, pattern_z, body_frame, -min_x, -min_y);
			}
		}

		for (size_t alpha = 3; alpha < size; alpha += 4) {
			if (out.rgba[alpha] != 0) {
				out.visible = true;
				break;
			}
		}
		return out;
	}

} // namespace rme::ui
