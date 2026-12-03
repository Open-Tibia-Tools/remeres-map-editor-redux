//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "rendering/drawers/entities/creature_drawer.h"
#include "rendering/drawers/entities/sprite_drawer.h"
#include "game/creature.h"
#include "game/sprites.h"
#include "rendering/core/sprite_batch.h"
#include "rendering/core/game_sprite.h"
#include "rendering/core/graphics.h"
#include "rendering/core/sprite_animation.h"
#include "rendering/core/walk_animation.h"
#include "rendering/core/light_buffer.h"
#include "rendering/core/render_view.h"
#include "rendering/core/render_frame_context.h"
#include "item_definitions/core/item_definition_store.h"
#include <spdlog/spdlog.h>

CreatureDrawer::CreatureDrawer() {
}

CreatureDrawer::~CreatureDrawer() {
}

namespace {
	void registerCreatureSpriteLight(LightBuffer& light_buffer, const RenderView& view, const GameSprite& sprite, int screen_x, int screen_y, SpriteLight light, bool preview_local_player) {
		if (preview_local_player) {
			light.intensity = std::max<uint8_t>(light.intensity, 2);
			if (light.color == 0 || light.color > 215) {
				light.color = 215;
			}
		}

		if (light.intensity == 0) {
			return;
		}

		const auto draw_offset = sprite.getDrawOffset();
		const ImageDimensions composite_size = sprite.GetSize();
		const int left = screen_x - draw_offset.first;
		const int top = screen_y - draw_offset.second;
		const int width = std::max<int>(1, composite_size.width);
		const int height = std::max<int>(1, composite_size.height);
		light_buffer.AddScreenLight(left + width / 2, top + height / 2, view, light);
	}

	void registerCreatureSpriteLight(LightBuffer& light_buffer, const RenderView& view, int screen_x, int screen_y, const std::pair<int, int>& draw_offset, const GameSprite::SpriteLayoutMetrics& metrics, SpriteLight light, bool preview_local_player) {
		if (preview_local_player) {
			light.intensity = std::max<uint8_t>(light.intensity, 2);
			if (light.color == 0 || light.color > 215) {
				light.color = 215;
			}
		}

		if (light.intensity == 0) {
			return;
		}

		light_buffer.AddScreenLight(
			screen_x - draw_offset.first - metrics.left_offset + metrics.total_width / 2,
			screen_y - draw_offset.second - metrics.top_offset + metrics.total_height / 2,
			view,
			light
		);
	}

	void registerCreatureCenterLight(LightBuffer& light_buffer, const RenderView& view, int screen_x, int screen_y, const GameSprite* displacement_sprite, SpriteLight light, bool preview_local_player) {
		if (preview_local_player) {
			light.intensity = std::max<uint8_t>(light.intensity, 2);
			if (light.color == 0 || light.color > 215) {
				light.color = 215;
			}
		}

		if (light.intensity == 0) {
			return;
		}

		const int displacement_x = displacement_sprite ? displacement_sprite->getDrawOffset().first : 0;
		const int displacement_y = displacement_sprite ? displacement_sprite->getDrawOffset().second : 0;
		light_buffer.AddScreenLight(screen_x - displacement_x + TILE_SIZE / 2, screen_y - displacement_y + TILE_SIZE / 2, view, light);
	}
}

void CreatureDrawer::BlitCreature(SpriteBatch& sprite_batch, SpriteDrawer* sprite_drawer, int screenx, int screeny, const Creature* c, const CreatureDrawOptions& options) {
	CreatureDrawOptions local_opts = options;
	if (!local_opts.ingame && (c->isSelected() || (local_opts.transient_selection_bounds.has_value() && local_opts.transient_selection_bounds->contains(local_opts.map_pos.x, local_opts.map_pos.y)))) {
		local_opts.color.r /= 2;
		local_opts.color.g /= 2;
		local_opts.color.b /= 2;
	}
	BlitCreature(sprite_batch, sprite_drawer, screenx, screeny, c->getLookType(), c->getDirection(), local_opts);
}

void CreatureDrawer::BlitCreature(SpriteBatch& sprite_batch, SpriteDrawer* sprite_drawer, int screenx, int screeny, const Outfit& outfit, Direction dir, const CreatureDrawOptions& options) {
	if (!options.ctx) {
		return;
	}
	GraphicManager& gfx = options.ctx->gfx;
	const ItemDefinitionStore& item_defs = options.ctx->item_definitions;

	if (outfit.lookItem != 0) {
		const auto definition = item_defs.get(outfit.lookItem);
		if (definition) {
			GameSprite* spr = gfx.getGameSprite(definition.clientId());
			if (spr && options.light_buffer && options.view && spr->hasLight()) {
				registerCreatureSpriteLight(*options.light_buffer, *options.view, *spr, screenx, screeny, spr->getLight(), false);
			}
			sprite_drawer->BlitSprite(sprite_batch, screenx, screeny, spr, options.color, options.ctx);
			if (spr && options.light_buffer && options.view && options.preview_local_player) {
				registerCreatureCenterLight(*options.light_buffer, *options.view, screenx, screeny, spr, spr->hasLight() ? spr->getLight() : SpriteLight {}, options.preview_local_player);
			}
		}
	} else {
		// get outfit sprite
		const Outfit* drawOutfit = &outfit;
		if (drawOutfit->lookType == 0) {
			drawOutfit = &DEFAULT_UNKNOWN_CREATURE_OUTFIT;
		}
		GameSprite* spr = gfx.getCreatureSprite(drawOutfit->lookType);
		if (!spr && drawOutfit->lookType != DEFAULT_UNKNOWN_CREATURE_OUTFIT.lookType) {
			drawOutfit = &DEFAULT_UNKNOWN_CREATURE_OUTFIT;
			spr = gfx.getCreatureSprite(DEFAULT_UNKNOWN_CREATURE_OUTFIT.lookType);
		}
		if (!spr) {
			return;
		}

		// A walking outfit is drawn from its walking frame group when the client has one.
		const bool walking = WalkAnimation::IsWalking(options.walkProgress);
		GameSprite* const walking_spr = walking ? spr->getWalkingGroup() : nullptr;
		if (walking_spr) {
			spr = walking_spr;
		}

		if (options.light_buffer && options.view && spr->hasLight()) {
			registerCreatureSpriteLight(*options.light_buffer, *options.view, *spr, screenx, screeny, spr->getLight(), false);
		}

		// Resolve animation frame for creature
		const long elapsed_time = options.ctx ? options.ctx->elapsed_time : 0;
		int resolvedFrame = 0;
		if (walking) {
			resolvedFrame = WalkAnimation::Frame(spr->frames, options.walkProgress, walking_spr != nullptr);
		} else if (spr->isAnimated() && !options.preview_local_player) {
			resolvedFrame = spr->getAnimationFrame(elapsed_time);
		}

		// mount and addon drawing thanks to otc code
		// mount colors by Zbizu
		int pattern_z = 0;
		GameSprite* mountSpr = nullptr;
		if (drawOutfit->lookMount != 0) {
			if ((mountSpr = gfx.getCreatureSprite(drawOutfit->lookMount))) {
				GameSprite* const walking_mount = walking ? mountSpr->getWalkingGroup() : nullptr;
				if (walking_mount) {
					mountSpr = walking_mount;
				}
				// Generate mount colors and metrics once so rendering and light placement stay aligned.
				Outfit mountOutfit;
				mountOutfit.lookType = drawOutfit->lookMount;
				mountOutfit.lookMount = 0;
				mountOutfit.lookHead = drawOutfit->lookMountHead;
				mountOutfit.lookBody = drawOutfit->lookMountBody;
				mountOutfit.lookLegs = drawOutfit->lookMountLegs;
				mountOutfit.lookFeet = drawOutfit->lookMountFeet;
				const auto mount_draw_offset = mountSpr->getDrawOffset();
				const bool is_simple_mount = (mountSpr->width == 1 && mountSpr->height == 1);
				GameSprite::SpriteLayoutMetrics mount_metrics {};
				bool has_mount_metrics = false;

				int mount_frame = 0;
				if (walking) {
					mount_frame = WalkAnimation::Frame(mountSpr->frames, options.walkProgress, walking_mount != nullptr);
				} else if (mountSpr->isAnimated()) {
					mount_frame = mountSpr->getAnimationFrame(elapsed_time);
				}

				if (options.light_buffer && options.view && mountSpr->hasLight()) {
					mount_metrics = mountSpr->getOutfitLayoutMetrics(static_cast<int>(dir), 0, 0, mount_frame);
					has_mount_metrics = true;
					registerCreatureSpriteLight(*options.light_buffer, *options.view, screenx, screeny, mount_draw_offset, mount_metrics, mountSpr->getLight(), false);
				}

				const int mount_base_x = screenx - mount_draw_offset.first;
				const int mount_base_y = screeny - mount_draw_offset.second;
				if (is_simple_mount) {
					const AtlasRegion* region = mountSpr->getAtlasRegion(0, 0, static_cast<int>(dir), 0, 0, mountOutfit, mount_frame);
					if (region) {
						sprite_drawer->glBlitAtlasQuad(
							sprite_batch,
							mount_base_x,
							mount_base_y,
							region,
							options.color
						);
					}
				} else {
					if (!has_mount_metrics) {
						mount_metrics = mountSpr->getOutfitLayoutMetrics(static_cast<int>(dir), 0, 0, mount_frame);
					}
					int mount_x_offset = 0;
					for (int cx = 0; cx < mount_metrics.num_columns; ++cx) {
						int mount_y_offset = 0;
						for (int cy = 0; cy < mount_metrics.num_rows; ++cy) {
							const AtlasRegion* region = mountSpr->getAtlasRegion(cx, cy, static_cast<int>(dir), 0, 0, mountOutfit, mount_frame);
							if (region) {
								sprite_drawer->glBlitAtlasQuad(
									sprite_batch,
									mount_base_x - mount_x_offset,
									mount_base_y - mount_y_offset,
									region,
									options.color
								);
							}
							mount_y_offset += mount_metrics.row_heights[cy];
						}
						mount_x_offset += mount_metrics.column_widths[cx];
					}
				}

				pattern_z = (spr->pattern_z > 1) ? 1 : 0;
			}
		}

		// pattern_y => creature addon
		const auto sprite_draw_offset = spr->getDrawOffset();
		const int base_x = screenx - sprite_draw_offset.first;
		const int base_y = screeny - sprite_draw_offset.second;
		for (int pattern_y = 0; pattern_y < spr->pattern_y; pattern_y++) {

				// continue if we dont have this addon
				if (pattern_y > 0) {
					if ((pattern_y - 1 >= 31) || !(drawOutfit->lookAddon & (1 << (pattern_y - 1)))) {
						continue;
					}
				}

				if (spr->width == 1 && spr->height == 1) {
					const AtlasRegion* region = spr->getAtlasRegion(0, 0, static_cast<int>(dir), pattern_y, pattern_z, *drawOutfit, resolvedFrame);
					if (region) {
						sprite_drawer->glBlitAtlasQuad(
							sprite_batch,
							base_x,
							base_y,
							region,
							options.color,
							0.0f,
							0u,
							options.depth
						);
					}
					continue;
				}

				const auto sprite_metrics = spr->getOutfitLayoutMetrics(static_cast<int>(dir), pattern_y, pattern_z, resolvedFrame);

				int sprite_x_offset = 0;
				for (int cx = 0; cx < sprite_metrics.num_columns; ++cx) {
					int sprite_y_offset = 0;
					for (int cy = 0; cy < sprite_metrics.num_rows; ++cy) {
						const AtlasRegion* region = spr->getAtlasRegion(cx, cy, static_cast<int>(dir), pattern_y, pattern_z, *drawOutfit, resolvedFrame);
						if (region) {
							sprite_drawer->glBlitAtlasQuad(
								sprite_batch,
								base_x - sprite_x_offset,
								base_y - sprite_y_offset,
								region,
								options.color,
								0.0f,
								0u,
								options.depth
							);
						}
						sprite_y_offset += sprite_metrics.row_heights[cy];
					}
					sprite_x_offset += sprite_metrics.column_widths[cx];
				}
			}

		if (options.light_buffer && options.view && options.preview_local_player) {
			registerCreatureCenterLight(*options.light_buffer, *options.view, screenx, screeny, mountSpr ? mountSpr : spr, spr->hasLight() ? spr->getLight() : SpriteLight {}, options.preview_local_player);
		}
	}
}

std::pair<int, int> CreatureDrawer::ResolveSpriteDisplacement(const Outfit& outfit, GraphicManager& gfx) {
	if (outfit.lookItem != 0) {
		return { 0, 0 };
	}

	if (outfit.lookMount != 0) {
		if (const GameSprite* mount_spr = gfx.getCreatureSprite(outfit.lookMount)) {
			return { static_cast<int>(mount_spr->drawoffset_x), static_cast<int>(mount_spr->drawoffset_y) };
		}
	}

	int look_type = outfit.lookType;
	if (look_type == 0) {
		look_type = DEFAULT_UNKNOWN_CREATURE_OUTFIT.lookType;
	}
	const GameSprite* spr = gfx.getCreatureSprite(look_type);
	if (!spr && look_type != DEFAULT_UNKNOWN_CREATURE_OUTFIT.lookType) {
		spr = gfx.getCreatureSprite(DEFAULT_UNKNOWN_CREATURE_OUTFIT.lookType);
	}
	if (!spr) {
		return { 0, 0 };
	}
	return { static_cast<int>(spr->drawoffset_x), static_cast<int>(spr->drawoffset_y) };
}
