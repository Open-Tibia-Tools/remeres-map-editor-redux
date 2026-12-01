// SPDX-License-Identifier: MIT
#include "app/main.h"

#include "ui/icons/ui_sprite_factory.h"

#include "game/outfit.h"
#include "rendering/core/graphics.h"
#include "ui/icons/outfit_composite.h"
#include "util/nvg_utils.h"
#include "util/ui_tile_animation.h"

#include <utility>

namespace rme::ui {

	namespace {

		// Item keys carry bit 62 (with 32-bit item IDs in bits 10..41 via CacheKey64),
		// leaving bits 48..61 for FrameCacheKey and bit 63 for outfit keys.
		constexpr uint64_t kItemKeyTag = 1ULL << 62;

		SpriteFrame FromBuffer(std::unique_ptr<uint8_t[]> rgba, int width, int height) {
			SpriteFrame frame;
			if (!rgba || width <= 0 || height <= 0) {
				return frame;
			}
			frame.rgba = std::move(rgba);
			frame.width = width;
			frame.height = height;
			// CreateCompositeRGBA returns no buffer when nothing shows.
			frame.visible = true;
			return frame;
		}

	} // namespace

	SpriteFrameCache& UiSpriteFactory::Cache() {
		static SpriteFrameCache cache(kByteBudget);
		static uint64_t generation = g_graphics.getGeneration();
		// Unloaded or reloaded graphics: sprite pointers and item looks mean
		// something else now.
		if (const uint64_t now = g_graphics.getGeneration(); now != generation) {
			cache.Clear();
			generation = now;
		}
		return cache;
	}

	uint64_t UiSpriteFactory::ItemKey(uint32_t item_id, std::optional<uint16_t> subtype) {
		return kItemKeyTag | NvgUtils::GetCompositeSlot(item_id, subtype).CacheKey64(item_id);
	}

	uint64_t UiSpriteFactory::SpriteKey(const GameSprite& sprite) {
		return reinterpret_cast<uint64_t>(&sprite);
	}

	uint64_t UiSpriteFactory::OutfitKey(
		const GameSprite& sprite, const Outfit& outfit, Direction direction, bool body_walking, bool mount_walking
	) {
		return animation::OutfitCacheKey({
			static_cast<int>(sprite.getId()),
			outfit.lookHead,
			outfit.lookBody,
			outfit.lookLegs,
			outfit.lookFeet,
			outfit.lookAddon,
			outfit.lookMount,
			outfit.lookMountHead,
			outfit.lookMountBody,
			outfit.lookMountLegs,
			outfit.lookMountFeet,
			static_cast<int>(direction),
			body_walking ? 1 : 0,
			mount_walking ? 1 : 0,
		});
	}

	const SpriteFrame& UiSpriteFactory::Item(uint32_t item_id, std::optional<uint16_t> subtype, int frame) {
		SpriteFrameCache& cache = Cache();
		const uint64_t key = animation::FrameCacheKey(ItemKey(item_id, subtype), frame);
		if (const SpriteFrame* cached = cache.Find(key)) {
			return *cached;
		}

		const auto definition = g_item_definitions.get(item_id);
		GameSprite* sprite = definition ? dynamic_cast<GameSprite*>(g_graphics.getSprite(definition.clientId())) : nullptr;
		if (!sprite) {
			return cache.Insert(key, {});
		}
		int width = 0;
		int height = 0;
		auto rgba = NvgUtils::CreateCompositeRGBA(*sprite, width, height, definition.hasFlag(ItemFlag::Stackable), subtype, definition, { .frame = frame });
		return cache.Insert(key, FromBuffer(std::move(rgba), width, height));
	}

	const SpriteFrame& UiSpriteFactory::GameSpriteFrame(GameSprite& sprite, int frame) {
		SpriteFrameCache& cache = Cache();
		const uint64_t key = animation::FrameCacheKey(SpriteKey(sprite), frame);
		if (const SpriteFrame* cached = cache.Find(key)) {
			return *cached;
		}
		int width = 0;
		int height = 0;
		auto rgba = NvgUtils::CreateCompositeRGBA(sprite, width, height, std::nullopt, std::nullopt, std::nullopt, { .frame = frame });
		return cache.Insert(key, FromBuffer(std::move(rgba), width, height));
	}

	const SpriteFrame& UiSpriteFactory::OutfitFrame(
		GameSprite& sprite, const Outfit& outfit, Direction direction, int body_frame, int mount_frame,
		bool body_walking, bool mount_walking
	) {
		auto token = animation::OutfitFrameToken(body_frame, mount_frame);
		if (!token) {
			body_frame = 0;
			mount_frame = 0;
			body_walking = false;
			mount_walking = false;
			token = 0;
		}
		SpriteFrameCache& cache = Cache();
		const uint64_t key = animation::FrameCacheKey(OutfitKey(sprite, outfit, direction, body_walking, mount_walking), *token);
		if (const SpriteFrame* cached = cache.Find(key)) {
			return *cached;
		}
		return cache.Insert(key, ComposeOutfit(sprite, outfit, direction, body_frame, mount_frame, body_walking, mount_walking));
	}

} // namespace rme::ui
