//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "app/preferences/preferences_model.h"
#include "app/settings.h"
#include "palette/controls/brush_decay_check.h"
#include "palette/controls/brush_tooltip_card.h"

#include "brushes/brush.h"
#include "brushes/carpet/carpet_brush.h"
#include "brushes/creature/creature_brush.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/door/door_brush.h"
#include "brushes/flag/flag_brush.h"
#include "brushes/ground/auto_border.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/house/house_brush.h"
#include "brushes/house/house_exit_brush.h"
#include "brushes/border/optional_border_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/spawn/spawn_brush.h"
#include "brushes/table/table_brush.h"
#include "brushes/town/town_temple_brush.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/waypoint/waypoint_brush.h"
#include "brushes/zone/zone_brush.h"
#include "game/item.h"
#include "game/sprites.h"
#include "util/composite_bounds.h"
#include "item_definitions/core/item_definition_store.h"
#include "rendering/core/game_sprite.h"
#include "rendering/core/light_palette.h"
#include "rendering/core/minimap_colors.h"
#include "rendering/indicators/indicator_drawing_utils.h"
#include "rendering/indicators/technical_item_registry.h"
#include "ui/gui.h"
#include "ui/theme.h"
#include "util/grid_cell_renderer.h"
#include "util/nanovg_canvas.h"

#include <nanovg.h>
#include <wx/dcclient.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <unordered_set>

namespace PaletteTooltip {

	namespace {

		constexpr uint32_t kDecayAnimIntervalMs = 800;

		inline NVGcolor ThemeNv(Theme::Role role, uint8_t alpha = 255) {
			const wxColour c = Theme::Get(role);
			return nvgRGBA(c.Red(), c.Green(), c.Blue(), alpha);
		}

		Theme::Role AccentRoleFor(CardAccent accent) noexcept {
			switch (accent) {
				case CardAccent::Ground:
					return Theme::Role::BrushCategoryGround;
				case CardAccent::Wall:
					return Theme::Role::BrushCategoryWall;
				case CardAccent::WallDecoration:
					return Theme::Role::BrushCategoryWallDecoration;
				case CardAccent::Door:
					return Theme::Role::BrushCategoryDoor;
				case CardAccent::Doodad:
					return Theme::Role::BrushCategoryDoodad;
				case CardAccent::Table:
					return Theme::Role::BrushCategoryTable;
				case CardAccent::Carpet:
					return Theme::Role::BrushCategoryCarpet;
				case CardAccent::Default:
				default:
					return Theme::Role::BrushCategoryDefaultRaw;
			}
		}

		CardAccent AccentFromBrush(const Brush& brush) {
			if (brush.is<GroundBrush>() || brush.is<OptionalBorderBrush>()) {
				return CardAccent::Ground;
			}
			if (brush.is<WallDecorationBrush>()) {
				return CardAccent::WallDecoration;
			}
			if (brush.is<WallBrush>()) {
				return CardAccent::Wall;
			}
			if (brush.is<DoorBrush>()) {
				return CardAccent::Door;
			}
			if (brush.is<DoodadBrush>()) {
				return CardAccent::Doodad;
			}
			if (brush.is<TableBrush>()) {
				return CardAccent::Table;
			}
			if (brush.is<CarpetBrush>()) {
				return CardAccent::Carpet;
			}
			return CardAccent::Default;
		}

		std::string_view BrushKindLabel(const Brush& brush) {
			if (brush.is<RAWBrush>()) return "RAW";
			if (brush.is<GroundBrush>()) return "Ground";
			if (brush.is<WallDecorationBrush>()) return "Wall decoration";
			if (brush.is<WallBrush>()) return "Wall";
			if (brush.is<DoorBrush>()) return "Door";
			if (brush.is<DoodadBrush>()) return "Doodad";
			if (brush.is<CarpetBrush>()) return "Carpet";
			if (brush.is<TableBrush>()) return "Table";
			if (brush.is<CreatureBrush>()) return "Creature";
			if (brush.is<SpawnBrush>()) return "Spawn";
			if (brush.is<HouseBrush>()) return "House";
			if (brush.is<HouseExitBrush>()) return "House exit";
			if (brush.is<WaypointBrush>()) return "Waypoint";
			if (brush.is<OptionalBorderBrush>()) return "Optional border";
			if (brush.is<TownTempleBrush>()) return "Town temple";
			if (brush.is<FlagBrush>()) return "Flag";
			if (brush.is<ZoneBrush>()) return "Zone";
			if (brush.is<EraserBrush>()) return "Eraser";
			return {};
		}

		ItemFlagFacts FlagFactsOf(const ItemDefinitionView& def) {
			return ItemFlagFacts {
				.unpassable = def.hasFlag(ItemFlag::Unpassable),
				.moveable = def.hasFlag(ItemFlag::Moveable),
				.pickupable = def.hasFlag(ItemFlag::Pickupable),
				.stackable = def.hasFlag(ItemFlag::Stackable),
				.block_missiles = def.hasFlag(ItemFlag::BlockMissiles),
				.block_pathfinder = def.hasFlag(ItemFlag::BlockPathfinder),
				.floor_change_down = def.hasFlag(ItemFlag::FloorChangeDown),
				.floor_change_north = def.hasFlag(ItemFlag::FloorChangeNorth),
				.floor_change_south = def.hasFlag(ItemFlag::FloorChangeSouth),
				.floor_change_east = def.hasFlag(ItemFlag::FloorChangeEast),
				.floor_change_west = def.hasFlag(ItemFlag::FloorChangeWest),
				.floor_change = def.isFloorChange(),
				.is_container = def.isContainer(),
				.is_teleport = def.isTeleport(),
				.is_magic_field = def.isMagicField(),
				.is_bed = def.isBed(),
				.is_depot = def.isDepot(),
				.is_mailbox = def.isMailbox(),
				.is_trash_holder = def.isTrashHolder(),
				.is_fluid_container = def.isFluidContainer(),
				.is_podium = def.isPodium(),
				.is_door = def.isDoor(),
				.is_key = def.isKey(),
				.has_elevation = def.hasFlag(ItemFlag::HasElevation),
				.full_tile = def.hasFlag(ItemFlag::FullTile),
				.readable = def.hasFlag(ItemFlag::CanReadText),
				.writeable = def.hasFlag(ItemFlag::CanWriteText),
				.force_use = def.hasFlag(ItemFlag::ForceUse) || def.hasFlag(ItemFlag::MultiUse),
				.dist_read = def.hasFlag(ItemFlag::AllowDistRead),
				.rotatable = def.hasFlag(ItemFlag::Rotatable),
				.hangable = def.hasFlag(ItemFlag::IsHangable),
				.hook_south = def.hasFlag(ItemFlag::HookSouth),
				.hook_east = def.hasFlag(ItemFlag::HookEast),
				.decays = rme::ui::palette::ItemHasDecay(def),
			};
		}

		void PopulateVisualFacts(uint32_t item_id, uint32_t& out_client_id, ItemVisualFacts& out) {
			out = ItemVisualFacts {};
			out_client_id = 0;
			if (item_id == 0) {
				return;
			}
			const ItemDefinitionView def = g_item_definitions.get(item_id);
			if (!def) {
				return;
			}
			out_client_id = def.clientId();
			if (out_client_id == 0) {
				return;
			}
			const auto* gs = dynamic_cast<const GameSprite*>(g_gui.gfx.getSprite(out_client_id));
			if (!gs) {
				return;
			}
			if (gs->hasLight()) {
				const SpriteLight light = gs->getLight();
				if (light.intensity > 0 || light.color > 0) {
					out.has_light = true;
					out.light_intensity = light.intensity;
					out.light_color = light.color;
					if (static_cast<size_t>(light.color) < std::size(rme::lighting::s_palette_table)) {
						const auto& c = rme::lighting::s_palette_table[light.color];
						out.light_swatch = RgbColor { c.r, c.g, c.b };
					}
				}
			}
			const uint8_t mm = gs->getMiniMapColor();
			if (mm != 0) {
				out.has_minimap_color = true;
				out.minimap_color = mm;
				if (static_cast<size_t>(mm) < std::size(::minimap_color)) {
					const auto& c = ::minimap_color[mm];
					out.minimap_swatch = RgbColor { c.red, c.green, c.blue };
				}
			}
		}

		void CollectRotateChain(uint32_t root_item_id, std::vector<uint32_t>& out) {
			out.clear();
			if (root_item_id == 0) {
				return;
			}
			uint32_t cur = root_item_id;
			for (int step = 0; step < 16; ++step) {
				const ItemDefinitionView def = g_item_definitions.get(cur);
				if (!def) {
					break;
				}
				const int64_t next_raw = def.attribute(ItemAttributeKey::RotateTo);
				if (next_raw <= 0) {
					break;
				}
				const uint32_t next_id = static_cast<uint32_t>(next_raw);
				if (next_id == 0 || next_id == root_item_id || std::ranges::find(out, next_id) != out.end()) {
					break;
				}
				out.push_back(next_id);
				cur = next_id;
			}
		}

		[[nodiscard]] DecayStatus MapDecayState(ItemDecayState state) noexcept {
			switch (state) {
				case ItemDecayState::Transforms: return DecayStatus::Transforms;
				case ItemDecayState::Vanishes: return DecayStatus::Vanishes;
				case ItemDecayState::Loop: return DecayStatus::Loop;
				case ItemDecayState::Invalid: return DecayStatus::Invalid;
				case ItemDecayState::Permanent:
				default:
					return DecayStatus::None;
			}
		}

		void CollectDecayChain(uint32_t root_item_id, DecaySummary& out) {
			out = DecaySummary {};
			if (root_item_id == 0) {
				return;
			}
			const ItemDefinitionView root_def = g_item_definitions.get(root_item_id);
			if (!root_def) {
				return;
			}

			out.status = MapDecayState(root_def.decayState());
			if (out.status == DecayStatus::None) {
				if (root_def.hasFlag(ItemFlag::Decays)) {
					out.status = DecayStatus::Unknown;
					out.source_item_id = root_item_id;
				}
				return;
			}
			out.source_item_id = root_item_id;

			uint64_t duration_sum = 0;
			uint32_t cur = root_item_id;
			std::unordered_set<uint32_t> visited { root_item_id };
			while (true) {
				const ItemDefinitionView def = g_item_definitions.get(cur);
				if (!def) {
					break;
				}
				const ItemDecayInfo info = def.decayInfo();
				if (!info.configured) {
					break;
				}
				if (info.duration_known) {
					duration_sum += info.duration_seconds;
				}
				if (!info.target_known) {
					break;
				}
				if (info.target_id == 0) {
					out.terminates_empty = true;
					break;
				}
				const ItemDefinitionView next_def = g_item_definitions.get(info.target_id);
				if (!next_def) {
					break;
				}
				if (!visited.insert(info.target_id).second) {
					break;
				}
				out.target_ids.push_back(info.target_id);
				cur = info.target_id;
			}
			out.total_duration_seconds = static_cast<uint32_t>(
				std::min<uint64_t>(duration_sum, std::numeric_limits<uint32_t>::max())
			);
		}

		void AppendUniqueId(std::vector<uint32_t>& out, uint32_t id) {
			if (id != 0 && std::ranges::find(out, id) == out.end()) {
				out.push_back(id);
			}
		}

		void DrawSunkenBox(NVGcontext* vg, float x, float y, float w, float h, NVGcolor bg) {
			nvgBeginPath(vg);
			nvgRect(vg, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f);
			nvgFillColor(vg, bg);
			nvgFill(vg);

			nvgBeginPath(vg);
			nvgMoveTo(vg, x, y + h);
			nvgLineTo(vg, x, y);
			nvgLineTo(vg, x + w, y);
			nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipSlotBevelDark));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			nvgBeginPath(vg);
			nvgMoveTo(vg, x + w - 0.5f, y);
			nvgLineTo(vg, x + w - 0.5f, y + h - 0.5f);
			nvgLineTo(vg, x, y + h - 0.5f);
			nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipSlotBevelLight));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);
		}

		void DrawTextureInSlot(NVGcontext* vg, int tex, float sx, float sy, float sw, float sh, float inner_pad = 2.0f) {
			if (tex <= 0) {
				return;
			}
			const float inner_w = std::max(1.0f, sw - inner_pad * 2.0f);
			const float inner_h = std::max(1.0f, sh - inner_pad * 2.0f);
			rme::ui::grid::DrawSpriteFitted(vg, sx + inner_pad, sy + inner_pad, inner_w, inner_h, tex);
		}

		void DrawItemInSlot(NVGcontext* vg, NanoVGCanvas& canvas, uint32_t item_id, float sx, float sy, float sw, float sh, float inner_pad = 2.0f) {
			if (item_id == 0) {
				return;
			}
			const auto def = g_item_definitions.get(item_id);
			const uint32_t client_id = def ? def.clientId() : 0;
			const auto badge = rme::rendering::TechnicalItemRegistry::Classify(item_id, client_id);
			if (badge != rme::rendering::TileIndicatorType::None) {
				const float badge_sz = std::min(sw, sh) - inner_pad * 2.0f;
				rme::rendering::DrawNanoVGIndicatorBadge(
					vg,
					badge,
					sx + (sw - badge_sz) * 0.5f,
					sy + (sh - badge_sz) * 0.5f,
					badge_sz
				);
				return;
			}
			DrawTextureInSlot(vg, canvas.GetOrCreateItemImage(item_id), sx, sy, sw, sh, inner_pad);
		}

		void DrawSunkenDividerLine(NVGcontext* vg, float x, float y, float w) {
			nvgBeginPath(vg);
			nvgMoveTo(vg, x, y - 0.5f);
			nvgLineTo(vg, x + w, y - 0.5f);
			nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipDividerDark));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			nvgBeginPath(vg);
			nvgMoveTo(vg, x, y + 0.5f);
			nvgLineTo(vg, x + w, y + 0.5f);
			nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipDividerLight));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);
		}

		void DrawSectionTitle(NVGcontext* vg, float x, float y, std::string_view title, float font_size) {
			if (title.empty()) {
				return;
			}
			nvgFontSize(vg, font_size);
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
			nvgFillColor(vg, ThemeNv(Theme::Role::TooltipTitleText));
			nvgText(vg, x, y, title.data(), title.data() + title.size());
		}

		void DrawSlotTag(
			NVGcontext* vg,
			const RectF& rect,
			std::string_view tag,
			TagAnchor anchor,
			float ui_scale
		) {
			if (tag.empty()) {
				return;
			}
			const float tag_font = std::max(6.8f * ui_scale, rect.h * 0.23f);
			const float mx = std::max(2.0f * ui_scale, rect.w * 0.06f);
			const float my = std::max(1.5f * ui_scale, rect.h * 0.04f);
			int align = NVG_ALIGN_LEFT | NVG_ALIGN_TOP;
			float tx = rect.x + mx;
			float ty = rect.y + my * 0.75f;
			switch (anchor) {
				case TagAnchor::TopRight:
					align = NVG_ALIGN_RIGHT | NVG_ALIGN_TOP;
					tx = rect.x + rect.w - mx;
					ty = rect.y + my;
					break;
				case TagAnchor::BottomLeft:
					align = NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM;
					tx = rect.x + mx;
					ty = rect.y + rect.h - my;
					break;
				case TagAnchor::BottomRight:
					align = NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM;
					tx = rect.x + rect.w - mx;
					ty = rect.y + rect.h - my;
					break;
				case TagAnchor::TopLeft:
				default:
					break;
			}
			const float shadow_off = std::max(1.0f * ui_scale, tag_font * 0.08f);
			nvgFontSize(vg, tag_font);
			nvgTextAlign(vg, align);
			const wxColour shadow_col = Theme::Get(Theme::Role::TooltipTagShadow);
			nvgFillColor(vg, nvgRGBA(shadow_col.Red(), shadow_col.Green(), shadow_col.Blue(), 220));
			nvgText(vg, tx + shadow_off, ty + shadow_off, tag.data(), tag.data() + tag.size());
			nvgFillColor(vg, ThemeNv(Theme::Role::TooltipTextValue));
			nvgText(vg, tx, ty, tag.data(), tag.data() + tag.size());
		}

		void DrawSlotContents(
			NVGcontext* vg,
			NanoVGCanvas& canvas,
			const PositionedSlot& ps,
			const TileSlot& slot,
			const CardTypography& typo
		) {
			const float s = typo.ui_scale;
			if (!ps.flush_in_group) {
				DrawSunkenBox(vg, ps.slot_rect.x, ps.slot_rect.y, ps.slot_rect.w, ps.slot_rect.h, ThemeNv(Theme::Role::TooltipSlotBg));
			}
			if (slot.overflow_count > 0) {
				const std::string plus = std::format("{}+", slot.overflow_count);
				nvgFontSize(vg, typo.overflow_font);
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
				nvgFillColor(vg, ThemeNv(Theme::Role::TooltipCountText));
				nvgText(
					vg,
					ps.slot_rect.x + ps.slot_rect.w * 0.5f,
					ps.slot_rect.y + ps.slot_rect.h * 0.5f,
					plus.data(),
					plus.data() + plus.size()
				);
				return;
			}
			if (!slot.empty_label.empty()) {
				const float label_font = std::clamp(ps.slot_rect.w * 0.25f, 8.0f * s, 12.0f * s);
				nvgFontSize(vg, label_font);
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
				nvgFillColor(vg, ThemeNv(Theme::Role::TooltipCountText));
				nvgText(
					vg,
					ps.slot_rect.x + ps.slot_rect.w * 0.5f,
					ps.slot_rect.y + ps.slot_rect.h * 0.5f,
					slot.empty_label.data(),
					slot.empty_label.data() + slot.empty_label.size()
				);
				DrawSlotTag(vg, ps.slot_rect, slot.tag, slot.tag_anchor, s);
				return;
			}
			if (slot.item_id == 0) {
				return;
			}

			DrawItemInSlot(
				vg,
				canvas,
				slot.item_id,
				ps.slot_rect.x,
				ps.slot_rect.y,
				ps.slot_rect.w,
				ps.slot_rect.h,
				ps.flush_in_group ? 0.0f : 2.0f
			);
			DrawSlotTag(vg, ps.slot_rect, slot.tag, slot.tag_anchor, s);
		}

		[[nodiscard]] SpriteSpan QuerySpriteGridSpan(uint32_t item_id) {
			if (item_id == 0) {
				return {};
			}
			const ItemDefinitionView def = g_item_definitions.get(item_id);
			if (!def) {
				return {};
			}
			auto* gs = dynamic_cast<GameSprite*>(g_gui.gfx.getSprite(def.clientId()));
			if (!gs) {
				return {};
			}
			const auto [draw_off_x, draw_off_y] = gs->getDrawOffset();
			const int pat_x = (def.hasFlag(ItemFlag::IsHangable) && gs->pattern_x > 1) ? 1 : 0;
			const int grid_cols = std::max<int>(1, static_cast<int>(gs->width));
			const int grid_rows = std::max<int>(1, static_cast<int>(gs->height));
			if (grid_cols == 1 && grid_rows == 1) {
				return SpriteSpan { 1, 1, draw_off_x, draw_off_y };
			}
			const auto metrics = gs->getPlainLayoutMetrics(-1, pat_x, 0, 0, 0);
			const int bounded_cols = std::min<int>(grid_cols, metrics.num_columns);
			const int bounded_rows = std::min<int>(grid_rows, metrics.num_rows);
			if (bounded_cols <= 0 || bounded_rows <= 0 || metrics.total_width <= 0 || metrics.total_height <= 0) {
				return SpriteSpan { grid_cols, grid_rows, draw_off_x, draw_off_y };
			}
			std::vector<uint8_t> cell_occupied(static_cast<size_t>(bounded_cols) * static_cast<size_t>(bounded_rows), 0);
			for (int l = 0; l < gs->layers; ++l) {
				for (int w = 0; w < bounded_cols; ++w) {
					for (int h = 0; h < bounded_rows; ++h) {
						const size_t cell_idx = static_cast<size_t>(w) * static_cast<size_t>(bounded_rows) + static_cast<size_t>(h);
						if (cell_occupied[cell_idx] != 0) {
							continue;
						}
						const int sprite_idx = gs->getIndex(w, h, l, pat_x, 0, 0, 0);
						if (sprite_idx < 0 || static_cast<size_t>(sprite_idx) >= gs->spriteList.size() || !gs->spriteList[sprite_idx]) {
							continue;
						}
						const auto sprite_data = gs->spriteList[sprite_idx]->getRGBAData();
						const auto dimensions = gs->spriteList[sprite_idx]->getDimensions();
						if (SpriteComposite::HasVisiblePixels(sprite_data.get(), dimensions.pixelCount())) {
							cell_occupied[cell_idx] = 1;
						}
					}
				}
			}
			const SpriteComposite::OccupiedBounds bounds = SpriteComposite::ComputeOccupiedGridBounds(
				bounded_cols,
				bounded_rows,
				std::span<const int>(metrics.column_widths.data(), static_cast<size_t>(bounded_cols)),
				std::span<const int>(metrics.row_heights.data(), static_cast<size_t>(bounded_rows)),
				cell_occupied
			);
			if (bounds.IsEmpty()) {
				return SpriteSpan { grid_cols, grid_rows, draw_off_x, draw_off_y };
			}
			// Cropped textures remove empty bottom/right sub-tiles; fold their pixel extent into offset_x/y
			// so the remaining sub-tiles stay anchored on their original map tiles.
			const int trim_right_px = std::max(0, metrics.total_width - (bounds.origin_x + bounds.width));
			const int trim_bottom_px = std::max(0, metrics.total_height - (bounds.origin_y + bounds.height));
			return SpriteSpan {
				.x = std::max(1, (bounds.width + 31) / 32),
				.y = std::max(1, (bounds.height + 31) / 32),
				.offset_x = draw_off_x + trim_right_px,
				.offset_y = draw_off_y + trim_bottom_px,
			};
		}

	} // namespace

	BrushFactsInput CollectBrushTooltipInput(Brush& brush) {
		BrushFactsInput input;
		input.name = brush.getName();
		input.kind = std::string(BrushKindLabel(brush));
		input.accent = AccentFromBrush(brush);

		if (brush.is<RAWBrush>()) {
			const uint32_t id = brush.as<RAWBrush>()->getItemID();
			input.primary_item_id = id;
			AppendUniqueId(input.variant_ids, id);
		} else if (brush.is<GroundBrush>()) {
			const auto* gb = brush.as<GroundBrush>();
			for (const auto& block : gb->getBorderItems()) {
				AppendUniqueId(input.variant_ids, block.id);
			}
			input.primary_item_id = input.variant_ids.empty() ? gb->getPlacementItemId() : input.variant_ids.front();

			const GroundBrush::BorderBlock* chosen = nullptr;
			for (const auto& bb : gb->getBorders()) {
				if (!bb || !bb->autoborder) {
					continue;
				}
				const bool chosen_is_outer_wildcard = chosen && chosen->outer && chosen->to == Brush::WILDCARD_ID;
				if (!chosen || (bb->outer && bb->to == Brush::WILDCARD_ID && !chosen_is_outer_wildcard)) {
					chosen = bb.get();
				}
			}
			if (chosen) {
				input.default_autoborder = chosen->autoborder->tiles;
				input.default_autoborder_outer = chosen->outer;
			}
			if (const AutoBorder* opt = gb->getOptionalBorder()) {
				input.optional_border = opt->tiles;
			}
		} else if (brush.is<WallBrush>()) {
			const auto* wb = brush.as<WallBrush>();
			std::unordered_set<uint32_t> seen_doors;
			for (int alignment = 0; alignment < WallBrushItems::WALL_ALIGNMENT_COUNT; ++alignment) {
				const auto& node = wb->items.getWallNode(alignment);
				if (!node.items.empty()) {
					input.wall_alignments[alignment] = node.items.front().id;
					input.wall_alignment_spans[alignment] = QuerySpriteGridSpan(node.items.front().id);
					for (const auto& item : node.items) {
						AppendUniqueId(input.variant_ids, item.id);
					}
				}
				for (const auto& door : wb->items.getDoorItems(alignment)) {
					if (door.id != 0 && seen_doors.insert(door.id).second) {
						input.wall_doors.push_back(door.id);
					}
				}
			}
			input.primary_item_id = wb->getPlacementItemId();
			if (input.primary_item_id == 0 && !input.variant_ids.empty()) {
				input.primary_item_id = input.variant_ids.front();
			}
		} else if (brush.is<CarpetBrush>()) {
			const auto* cb = brush.as<CarpetBrush>();
			const auto& groups = cb->getItems().getGroups();
			for (size_t i = 0; i < groups.size() && i < input.carpet_alignments.size(); ++i) {
				if (!groups[i].items.empty()) {
					input.carpet_alignments[i] = groups[i].items.front().id;
					for (const auto& item : groups[i].items) {
						AppendUniqueId(input.variant_ids, item.id);
					}
				}
			}
			input.primary_item_id = cb->getPlacementItemId();
			if (input.primary_item_id == 0 && !input.variant_ids.empty()) {
				input.primary_item_id = input.variant_ids.front();
			}
		} else if (brush.is<TableBrush>()) {
			const auto* tb = brush.as<TableBrush>();
			const auto& tbl_items = tb->getItems();
			for (int i = 0; i < TableBrushItems::TABLE_ALIGNMENT_COUNT; ++i) {
				if (tbl_items.hasItems(i)) {
					const auto& node = tbl_items.getItems(i);
					if (!node.items.empty()) {
						input.table_alignments[i] = node.items.front().item_id;
						for (const auto& entry : node.items) {
							AppendUniqueId(input.variant_ids, entry.item_id);
						}
					}
				}
			}
			input.primary_item_id = tb->getPlacementItemId();
			if (input.primary_item_id == 0 && !input.variant_ids.empty()) {
				input.primary_item_id = input.variant_ids.front();
			}
		} else if (brush.is<DoodadBrush>()) {
			const auto* db = brush.as<DoodadBrush>();
			const int total = db->getTotalVariants();
			for (int i = 0; i < total; ++i) {
				const DoodadVariant v = db->getVariant(i);
				if (v.single_item && v.single_item->getID() != 0) {
					const uint32_t id = v.single_item->getID();
					AppendUniqueId(input.variant_ids, id);
					AppendUniqueId(input.doodad_single_ids, id);
				}
				if (v.composite && !v.composite->empty()) {
					DoodadCompositeInput comp;
					comp.alternative_index = v.alternative_index;
					for (const auto& [pos, tile_items] : *v.composite) {
						for (const auto& item : tile_items) {
							if (!item || item->getID() == 0) {
								continue;
							}
							const uint32_t id = item->getID();
							AppendUniqueId(input.variant_ids, id);
							const SpriteSpan span = QuerySpriteGridSpan(id);
							comp.cells.push_back(CompositeCell {
								.x = pos.x,
								.y = pos.y,
								.item_id = id,
								.span_x = span.x,
								.span_y = span.y,
								.z = pos.z,
								.offset_x = span.offset_x,
								.offset_y = span.offset_y,
							});
						}
					}
					if (!comp.cells.empty()) {
						input.doodad_composites.push_back(std::move(comp));
					}
				}
			}
			input.primary_item_id = input.variant_ids.empty() ? db->getPlacementItemId(0) : input.variant_ids.front();
		} else {
			std::vector<uint16_t> related;
			brush.getRelatedItems(related);
			for (const uint16_t id : related) {
				AppendUniqueId(input.variant_ids, id);
			}
			if (!input.variant_ids.empty()) {
				input.primary_item_id = input.variant_ids.front();
			}
		}

		// Collect primary item flags separately from variant items so differing or conflicting traits
		// surface cleanly in "Main brush" vs "Others" (doors remain excluded from WallBrush flags).
		if (input.primary_item_id != 0) {
			if (const ItemDefinitionView def = g_item_definitions.get(input.primary_item_id)) {
				input.primary_flags = FlagFactsOf(def);
			}
		}
		input.flag_items.reserve(input.variant_ids.size());
		for (const uint32_t item_id : input.variant_ids) {
			if (item_id == input.primary_item_id) {
				continue;
			}
			if (const ItemDefinitionView def = g_item_definitions.get(item_id)) {
				input.flag_items.push_back(FlagFactsOf(def));
			}
		}
		PopulateVisualFacts(input.primary_item_id, input.primary_client_id, input.visual);
		CollectRotateChain(input.primary_item_id, input.rotate_to_ids);
		if (input.rotate_to_ids.empty()) {
			for (const uint32_t vid : input.variant_ids) {
				CollectRotateChain(vid, input.rotate_to_ids);
				if (!input.rotate_to_ids.empty()) {
					break;
				}
			}
		}
		CollectDecayChain(input.primary_item_id, input.decay);
		if (input.decay.status == DecayStatus::None || (input.decay.status == DecayStatus::Unknown && input.decay.target_ids.empty())) {
			DecaySummary unknown_fallback = input.decay;
			for (const uint32_t vid : input.variant_ids) {
				DecaySummary candidate;
				CollectDecayChain(vid, candidate);
				if (candidate.status == DecayStatus::None) {
					continue;
				}
				if (candidate.status != DecayStatus::Unknown) {
					input.decay = std::move(candidate);
					unknown_fallback = {};
					break;
				}
				if (unknown_fallback.status == DecayStatus::None) {
					unknown_fallback = std::move(candidate);
				}
			}
			if (unknown_fallback.status == DecayStatus::Unknown && input.decay.status == DecayStatus::None) {
				input.decay = std::move(unknown_fallback);
			}
		}
		return input;
	}

	ItemFactsInput CollectItemTooltipInput(uint32_t item_id) {
		ItemFactsInput input;
		input.server_id = item_id;
		const ItemDefinitionView def = g_item_definitions.get(item_id);
		if (!def) {
			return input;
		}
		input.name = std::string(def.name());
		input.flags = FlagFactsOf(def);
		PopulateVisualFacts(item_id, input.client_id, input.visual);
		CollectRotateChain(item_id, input.rotate_to_ids);
		CollectDecayChain(item_id, input.decay);
		return input;
	}

	BrushTooltipCardRenderer::BrushTooltipCardRenderer(
		CardData card,
		HeaderVisual header_visual,
		std::optional<float> tile_size
	) :
		card_(std::move(card)),
		header_visual_(header_visual),
		tile_size_(
			tile_size.value_or(
				static_cast<float>(rme::app::preferences::NormalizeTooltipTileSize(g_settings.getInteger(Config::PALETTE_TOOLTIP_TILE_SIZE)))
			)
		) { }

	wxSize BrushTooltipCardRenderer::MeasurePrePaint(wxWindow* reference, float dpi_scale) const {
		wxInfoDC dc(reference);
		wxFont base_font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
		const TextMeasureFn measure = [&](std::string_view text, float font_size) -> float {
			if (text.empty()) {
				return 0.0f;
			}
			const int pt = std::max(7, static_cast<int>(std::lround(font_size / std::max(0.5f, dpi_scale) * 0.78f)));
			base_font.SetPointSize(pt);
			dc.SetFont(base_font);
			return static_cast<float>(dc.GetTextExtent(wxString::FromUTF8(text.data(), text.size())).x);
		};
		const CardLayout layout = ComputeLayout(card_, measure, dpi_scale, LayoutOptions { .tile_size = tile_size_ });
		return wxSize(static_cast<int>(std::ceil(layout.width)), static_cast<int>(std::ceil(layout.height)));
	}

	const CardLayout& BrushTooltipCardRenderer::EnsureNVGLayout(NVGcontext* vg, float dpi_scale) const {
		if (has_cached_layout_ && vg != nullptr && cached_vg_ == vg && std::abs(cached_dpi_scale_ - dpi_scale) <= 0.0001f) {
			return cached_layout_;
		}
		const TextMeasureFn measure = [vg](std::string_view text, float font_size) -> float {
			if (text.empty() || !vg) {
				return 0.0f;
			}
			nvgFontFace(vg, "sans");
			nvgFontSize(vg, font_size);
			std::array<float, 4> bounds {};
			return nvgTextBounds(vg, 0.0f, 0.0f, text.data(), text.data() + text.size(), bounds.data());
		};
		cached_layout_ = ComputeLayout(card_, measure, dpi_scale, LayoutOptions { .tile_size = tile_size_ });
		cached_vg_ = vg;
		cached_dpi_scale_ = dpi_scale;
		has_cached_layout_ = (vg != nullptr);
		return cached_layout_;
	}

	wxSize BrushTooltipCardRenderer::MeasureWithNVG(NVGcontext* vg, float dpi_scale) const {
		const CardLayout& layout = EnsureNVGLayout(vg, dpi_scale);
		return wxSize(static_cast<int>(std::ceil(layout.width)), static_cast<int>(std::ceil(layout.height)));
	}

	uint32_t BrushTooltipCardRenderer::AnimationIntervalMs() const {
		const bool has_animated = std::ranges::any_of(card_.spatial_grids, [](const SpatialGrid& sg) {
			return sg.animated_frames.size() > 1;
		});
		return has_animated ? kDecayAnimIntervalMs : 0u;
	}

	void BrushTooltipCardRenderer::SetAnimationStep(uint32_t step) {
		anim_step_ = step;
	}

	void BrushTooltipCardRenderer::Paint(NVGcontext* vg, NanoVGCanvas& canvas, int width, int height, float dpi_scale) const {
		const NanoVGCanvas::HoverAnimation hover_animation(canvas, true);
		const CardLayout& layout = EnsureNVGLayout(vg, dpi_scale);
		const float s = std::max(0.5f, dpi_scale);
		const float w = static_cast<float>(width);
		const float h = static_cast<float>(height);

		// Card frame matching TooltipDrawer visual language
		nvgBeginPath(vg);
		nvgRect(vg, 0.0f, 0.0f, w, h);
		nvgFillColor(vg, ThemeNv(Theme::Role::TooltipWindowOutline));
		nvgFill(vg);

		nvgBeginPath(vg);
		nvgRect(vg, 1.0f, 1.0f, w - 2.0f, h - 2.0f);
		nvgStrokeColor(vg, ThemeNv(AccentRoleFor(card_.accent)));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		nvgBeginPath(vg);
		nvgRect(vg, 2.0f, 2.0f, w - 4.0f, h - 4.0f);
		nvgFillColor(vg, ThemeNv(Theme::Role::TooltipWindowBg));
		nvgFill(vg);

		// Inset bevel
		nvgBeginPath(vg);
		nvgMoveTo(vg, 2.0f, h - 2.0f);
		nvgLineTo(vg, 2.0f, 2.0f);
		nvgLineTo(vg, w - 2.0f, 2.0f);
		nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipWindowBevelDark));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		nvgBeginPath(vg);
		nvgMoveTo(vg, w - 2.5f, 2.0f);
		nvgLineTo(vg, w - 2.5f, h - 2.5f);
		nvgLineTo(vg, 2.0f, h - 2.5f);
		nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipWindowBevelLight));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		// Header slot (top-left)
		DrawSunkenBox(vg, layout.header_slot.x, layout.header_slot.y, layout.header_slot.w, layout.header_slot.h, ThemeNv(Theme::Role::TooltipSlotBg));
		if (header_visual_.badge != rme::rendering::TileIndicatorType::None) {
			rme::rendering::DrawNanoVGIndicatorBadge(
				vg,
				header_visual_.badge,
				layout.header_slot.x + 2.0f,
				layout.header_slot.y + 2.0f,
				layout.header_slot.h - 4.0f
			);
		} else if (card_.header_item_id != 0) {
			DrawItemInSlot(vg, canvas, card_.header_item_id, layout.header_slot.x, layout.header_slot.y, layout.header_slot.w, layout.header_slot.h);
		} else {
			int tex = 0;
			if (header_visual_.sprite) {
				tex = canvas.GetOrCreateSpriteTexture(vg, header_visual_.sprite);
			} else if (header_visual_.look_id < 0) {
				tex = canvas.GetOrCreateEditorIconTexture(vg, header_visual_.look_id);
			} else if (header_visual_.look_id > 0) {
				if (Sprite* spr = g_gui.gfx.getSprite(header_visual_.look_id)) {
					tex = canvas.GetOrCreateSpriteTexture(vg, spr);
				}
			}
			DrawTextureInSlot(vg, tex, layout.header_slot.x, layout.header_slot.y, layout.header_slot.w, layout.header_slot.h);
		}

		// Header title & subtitle
		nvgFontFace(vg, "sans");
		nvgFontSize(vg, layout.typo.title_font);
		nvgFillColor(vg, ThemeNv(Theme::Role::TooltipTitleText));
		nvgTextAlign(vg, NVG_ALIGN_LEFT | (card_.subtitle.empty() ? NVG_ALIGN_MIDDLE : NVG_ALIGN_TOP));
		nvgText(vg, layout.title_x, layout.title_y, card_.title.data(), card_.title.data() + card_.title.size());

		if (!card_.subtitle.empty()) {
			nvgFontSize(vg, layout.typo.subtitle_font);
			nvgFillColor(vg, ThemeNv(Theme::Role::TooltipSubtitleText));
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
			nvgText(vg, layout.title_x, layout.subtitle_y, card_.subtitle.data(), card_.subtitle.data() + card_.subtitle.size());
		}

		// Horizontal header divider
		DrawSunkenDividerLine(vg, layout.padding, layout.divider_y, w - layout.padding * 2.0f);

		// Left column: Properties header + key-value table (Light / Minimap / Decays) + sunken divider + Attribute groups
		if (layout.left_fields_header.has_value()) {
			const PositionedLabel& hdr = *layout.left_fields_header;
			DrawSectionTitle(vg, hdr.x, hdr.y, hdr.text, layout.typo.section_font);
		}
		for (const auto& field : layout.left_fields) {
			nvgFontSize(vg, layout.typo.body_font);
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
			nvgFillColor(vg, ThemeNv(Theme::Role::TooltipLabel));
			nvgText(vg, field.label_x, field.y, field.label.data(), field.label.data() + field.label.size());

			if (field.swatch_rect.has_value() && field.swatch_color.has_value()) {
				const RectF& sr = *field.swatch_rect;
				const RgbColor& c = *field.swatch_color;
				nvgBeginPath(vg);
				nvgRect(vg, sr.x, sr.y, sr.w, sr.h);
				nvgFillColor(vg, nvgRGBA(c.r, c.g, c.b, 255));
				nvgFill(vg);
				nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipDividerLight));
				nvgStrokeWidth(vg, 1.0f);
				nvgStroke(vg);
			}

			if (!field.value.empty()) {
				const Theme::Role value_role = (field.tone == FieldTone::Accent)
					? Theme::Role::TooltipActionId
					: Theme::Role::TooltipTextValue;
				nvgFillColor(vg, ThemeNv(value_role));
				nvgText(vg, field.value_x, field.y, field.value.data(), field.value.data() + field.value.size());
			}
		}

		if (layout.left_divider.has_value()) {
			DrawSunkenDividerLine(vg, layout.left_divider->x, layout.left_divider->y, layout.left_divider->w);
		}

		for (const auto& group : layout.attribute_groups) {
			DrawSectionTitle(vg, group.header.x, group.header.y, group.header.text, layout.typo.section_font);

			for (const auto& attr : group.items) {
				Theme::Role dot_role = Theme::Role::TooltipSubtitleText;
				switch (attr.tone) {
					case AttributeTone::Positive:
						dot_role = Theme::Role::Success;
						break;
					case AttributeTone::Warning:
						dot_role = Theme::Role::Warning;
						break;
					case AttributeTone::Accent:
						dot_role = Theme::Role::TooltipTeleport;
						break;
					case AttributeTone::Neutral:
					default:
						dot_role = Theme::Role::TooltipSubtitleText;
						break;
				}
				nvgBeginPath(vg);
				nvgCircle(vg, attr.dot_cx, attr.dot_cy, attr.dot_r);
				nvgFillColor(vg, ThemeNv(dot_role));
				nvgFill(vg);

				nvgFontSize(vg, layout.typo.body_font);
				nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
				nvgFillColor(vg, ThemeNv(Theme::Role::TooltipBodyText));
				nvgText(vg, attr.text_x, attr.y, attr.label.data(), attr.label.data() + attr.label.size());
			}
		}

		// Right column (auto-detected variants & spatial autoborder grids)
		if (card_.two_column) {
			// Vertical divider between left and right columns
			nvgBeginPath(vg);
			nvgMoveTo(vg, layout.col_divider_x - 0.5f, layout.col_divider_top);
			nvgLineTo(vg, layout.col_divider_x - 0.5f, layout.col_divider_bottom);
			nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipDividerDark));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			nvgBeginPath(vg);
			nvgMoveTo(vg, layout.col_divider_x + 0.5f, layout.col_divider_top);
			nvgLineTo(vg, layout.col_divider_x + 0.5f, layout.col_divider_bottom);
			nvgStrokeColor(vg, ThemeNv(Theme::Role::TooltipDividerLight));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			for (const auto& sec : layout.right_sections) {
				DrawSectionTitle(vg, sec.title_x, sec.title_y, sec.title, layout.typo.section_font);

				for (const auto& frame : sec.group_frames) {
					DrawSunkenBox(vg, frame.x, frame.y, frame.w, frame.h, ThemeNv(Theme::Role::TooltipSlotBg));
				}

				for (const auto& ps : sec.slots) {
					if (sec.animated_frames.size() > 1) {
						const size_t frame_idx = SelectAnimatedFrameIndex(sec.animated_frames.size(), anim_step_);
						TileSlot active = sec.animated_frames[frame_idx];
						std::array<char, 48> tag_buf {};
						char* const buf_end = tag_buf.data() + tag_buf.size();
						if (auto [p1, ec1] = std::to_chars(tag_buf.data(), buf_end, frame_idx + 1); ec1 == std::errc {} && p1 < buf_end) {
							*p1++ = '/';
							if (auto [p2, ec2] = std::to_chars(p1, buf_end, sec.animated_frames.size()); ec2 == std::errc {}) {
								active.tag = std::string_view(tag_buf.data(), static_cast<size_t>(p2 - tag_buf.data()));
							}
						}
						active.tag_anchor = TagAnchor::BottomRight;
						DrawSlotContents(vg, canvas, ps, active, layout.typo);
					} else {
						DrawSlotContents(vg, canvas, ps, ps.slot, layout.typo);
					}
				}
			}
		}
	}

	std::unique_ptr<rme::ui::tooltip::INanoVGTooltipRenderer> MakeBrushTooltipRenderer(Brush& brush) {
		HeaderVisual visual;
		visual.badge = rme::rendering::TechnicalItemRegistry::GetBrushIndicatorType(&brush);
		if (visual.badge == rme::rendering::TileIndicatorType::None) {
			visual.sprite = brush.getSprite();
			visual.look_id = brush.getLookID();
		}
		return std::make_unique<BrushTooltipCardRenderer>(BuildBrushCardData(CollectBrushTooltipInput(brush)), visual);
	}

	std::unique_ptr<rme::ui::tooltip::INanoVGTooltipRenderer> MakeItemTooltipRenderer(uint32_t item_id) {
		return std::make_unique<BrushTooltipCardRenderer>(BuildItemCardData(CollectItemTooltipInput(item_id)));
	}

} // namespace PaletteTooltip
