// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "ui/icons/outfit_composite.h"

#include "game/outfit.h"
#include "ui/icons/outfit_layers.h"
#include "rendering/core/graphics.h"
#include "rendering/core/template_image.h"
#include "util/rgba_blend.h"

#include <algorithm>
#include <span>
#include <utility>

namespace rme::ui {

	namespace layers = outfit;

	// The one door to the outfit colour templates (GameSprite keeps them protected).
	class OutfitComposer {
	public:
		static TemplateImage* Template(GameSprite& sprite, int sprite_index, const Outfit& outfit) {
			return sprite.getTemplateImage(sprite_index, outfit);
		}
	};

	namespace {

		// The colourised (template) or plain RGBA data of one part of one layer.
		std::unique_ptr<uint8_t[]> PartData(GameSprite& sprite, int w, int h, int layer, int dir, int addon, int pattern_z, int frame, const Outfit& outfit, bool is_mount, ImageDimensions& dimensions) {
			const size_t index = sprite.getIndex(w, h, layer, dir, addon, pattern_z, frame);
			if (layers::UsesColourTemplate(sprite.layers, is_mount)) {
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

		// Draws every part of one pattern; parts stack right-to-left and bottom-to-top.
		void DrawPattern(SpriteFrame& out, GameSprite& sprite, const Outfit& outfit, bool is_mount, int dir, int addon, int pattern_z, int frame, int base_x, int base_y) {
			const auto metrics = sprite.getOutfitLayoutMetrics(dir, addon, pattern_z, frame);
			for (int l = 0; l < sprite.layers; ++l) {
				if (!layers::IsDrawnLayer(sprite.layers, l, is_mount)) {
					continue;
				}
				for (int w = 0; w < sprite.width; ++w) {
					for (int h = 0; h < sprite.height; ++h) {
						ImageDimensions dimensions {};
						const auto data = PartData(sprite, w, h, l, dir, addon, pattern_z, frame, outfit, is_mount, dimensions);
						if (!data) {
							continue;
						}
						const int x_offset = layers::PartOffset(std::span<const int>(metrics.column_widths.data(), metrics.num_columns), w);
						const int y_offset = layers::PartOffset(std::span<const int>(metrics.row_heights.data(), metrics.num_rows), h);
						BlendImageOver(std::span(out.rgba.get(), out.Bytes()), out.width, out.height, std::span<const uint8_t>(data.get(), dimensions.pixelCount() * 4), dimensions.width, dimensions.height, base_x + x_offset, base_y + y_offset);
					}
				}
			}
		}

	} // namespace

	GameSprite* OutfitMountSprite(const Outfit& outfit, bool use_walking) {
		GameSprite* mount = outfit.lookMount != 0 ? g_graphics.getCreatureSprite(outfit.lookMount) : nullptr;
		if (mount && use_walking) {
			if (GameSprite* walking = mount->getWalkingGroup()) {
				return walking;
			}
		}
		return mount;
	}

	SpriteFrame ComposeOutfit(GameSprite& sprite, const Outfit& outfit, Direction direction, int body_frame, int mount_frame, bool body_walking, bool mount_walking) {
		GameSprite& body_sprite = (body_walking && sprite.getWalkingGroup()) ? *sprite.getWalkingGroup() : sprite;
		SpriteFrame out;
		if (body_sprite.width < 1 || body_sprite.height < 1) {
			return out;
		}

		body_frame = layers::ClampFrame(body_sprite.frames, body_frame);
		const int dir = (body_sprite.pattern_x == 4) ? static_cast<int>(direction) : 0;

		GameSprite* mount = OutfitMountSprite(outfit, mount_walking);
		const int pattern_z = mount ? std::min<int>(1, body_sprite.pattern_z - 1) : 0;
		const int mount_dir = (mount && mount->pattern_x == 4) ? static_cast<int>(direction) : 0;
		if (mount) {
			mount_frame = layers::ClampFrame(mount->frames, mount_frame);
		}

		// Bounds: the body at (0, 0), the mount shifted by its draw offset.
		layers::Bounds bounds;
		for (int pattern_y = 0; pattern_y < body_sprite.pattern_y; ++pattern_y) {
			if (layers::WearsAddon(outfit.lookAddon, pattern_y)) {
				const auto metrics = body_sprite.getOutfitLayoutMetrics(dir, pattern_y, pattern_z, body_frame);
				bounds.Include(metrics.total_width, metrics.total_height, 0, 0);
			}
		}
		std::pair<int, int> mount_offset { 0, 0 };
		if (mount) {
			mount_offset = mount->getDrawOffset();
			const auto metrics = mount->getOutfitLayoutMetrics(mount_dir, 0, 0, mount_frame);
			bounds.Include(metrics.total_width, metrics.total_height, -mount_offset.first, -mount_offset.second);
		}

		out.width = bounds.Width();
		out.height = bounds.Height();
		const auto rgba_bytes = layers::ValidOutfitRgbaBytes(out.width, out.height);
		if (!rgba_bytes) {
			return {};
		}
		const size_t size = *rgba_bytes;
		out.rgba = std::make_unique<uint8_t[]>(size);
		std::fill_n(out.rgba.get(), size, uint8_t { 0 });

		if (mount) {
			Outfit mount_outfit;
			mount_outfit.lookType = outfit.lookMount;
			mount_outfit.lookHead = outfit.lookMountHead;
			mount_outfit.lookBody = outfit.lookMountBody;
			mount_outfit.lookLegs = outfit.lookMountLegs;
			mount_outfit.lookFeet = outfit.lookMountFeet;
			DrawPattern(out, *mount, mount_outfit, true, mount_dir, 0, 0, mount_frame, -mount_offset.first - bounds.min_x, -mount_offset.second - bounds.min_y);
		}
		for (int pattern_y = 0; pattern_y < body_sprite.pattern_y; ++pattern_y) {
			if (layers::WearsAddon(outfit.lookAddon, pattern_y)) {
				DrawPattern(out, body_sprite, outfit, false, dir, pattern_y, pattern_z, body_frame, -bounds.min_x, -bounds.min_y);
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
