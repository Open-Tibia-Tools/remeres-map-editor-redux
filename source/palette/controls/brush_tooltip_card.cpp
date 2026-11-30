//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "app/preferences/preferences_model.h"
#include "app/settings.h"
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
#include "item_definitions/core/item_definition_store.h"
#include "rendering/indicators/indicator_drawing_utils.h"
#include "rendering/indicators/technical_item_registry.h"
#include "ui/gui.h"
#include "ui/theme.h"
#include "util/nanovg_canvas.h"

#include <nanovg.h>
#include <wx/dcclient.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <unordered_set>

namespace PaletteTooltip {

	namespace {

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
				.has_elevation = def.hasFlag(ItemFlag::HasElevation),
				.floor_change = def.isFloorChange(),
				.full_tile = def.hasFlag(ItemFlag::FullTile),
				.readable = def.hasFlag(ItemFlag::CanReadText),
				.writeable = def.hasFlag(ItemFlag::CanWriteText),
				.force_use = def.hasFlag(ItemFlag::ForceUse) || def.hasFlag(ItemFlag::MultiUse),
				.dist_read = def.hasFlag(ItemFlag::AllowDistRead),
				.rotatable = def.hasFlag(ItemFlag::Rotatable),
				.hangable = def.hasFlag(ItemFlag::IsHangable),
				.hook_south = def.hasFlag(ItemFlag::HookSouth),
				.hook_east = def.hasFlag(ItemFlag::HookEast),
				.decays = def.hasFlag(ItemFlag::Decays),
			};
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
			int img_w = 0;
			int img_h = 0;
			nvgImageSize(vg, tex, &img_w, &img_h);
			if (img_w <= 0 || img_h <= 0) {
				return;
			}
			const float inner_w = std::max(1.0f, sw - inner_pad * 2.0f);
			const float inner_h = std::max(1.0f, sh - inner_pad * 2.0f);
			const float scale = std::min(inner_w / static_cast<float>(img_w), inner_h / static_cast<float>(img_h));
			const float dw = static_cast<float>(img_w) * scale;
			const float dh = static_cast<float>(img_h) * scale;
			const float dx = sx + (sw - dw) * 0.5f;
			const float dy = sy + (sh - dh) * 0.5f;

			nvgBeginPath(vg);
			nvgRect(vg, dx, dy, dw, dh);
			nvgFillPaint(vg, nvgImagePattern(vg, dx, dy, dw, dh, 0.0f, tex, 1.0f));
			nvgFill(vg);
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

			const AutoBorder* chosen = nullptr;
			size_t non_null_borders = 0;
			for (const auto& bb : gb->getBorders()) {
				if (!bb || !bb->autoborder) {
					continue;
				}
				++non_null_borders;
				if (!chosen) {
					chosen = bb->autoborder;
				} else if (bb->outer && bb->to == Brush::WILDCARD_ID) {
					chosen = bb->autoborder;
				}
			}
			// Prefer outer wildcard explicitly over first border if found later.
			for (const auto& bb : gb->getBorders()) {
				if (bb && bb->autoborder && bb->outer && bb->to == Brush::WILDCARD_ID) {
					chosen = bb->autoborder;
					break;
				}
			}
			if (chosen) {
				input.default_autoborder = chosen->tiles;
				input.extra_border_count = (non_null_borders > 1) ? (non_null_borders - 1) : 0;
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
							int span_x = 1;
							int span_y = 1;
							if (const auto def = g_item_definitions.get(id)) {
								if (const auto* gs = dynamic_cast<const GameSprite*>(g_gui.gfx.getSprite(def.clientId()))) {
									span_x = std::max(1, static_cast<int>(gs->width));
									span_y = std::max(1, static_cast<int>(gs->height));
								}
							}
							comp.cells.push_back(CompositeCell {
								.x = pos.x,
								.y = pos.y,
								.item_id = id,
								.span_x = span_x,
								.span_y = span_y,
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

		// Collect flag facts strictly from the brush's own item ids (doors are intentionally
		// excluded from WallBrush flag union so an impassable door doesn't alter wall flags if absent).
		input.flag_items.reserve(input.variant_ids.size());
		for (const uint32_t item_id : input.variant_ids) {
			if (const ItemDefinitionView def = g_item_definitions.get(item_id)) {
				input.flag_items.push_back(FlagFactsOf(def));
			}
		}
		if (input.flag_items.empty() && input.primary_item_id != 0) {
			if (const ItemDefinitionView def = g_item_definitions.get(input.primary_item_id)) {
				input.flag_items.push_back(FlagFactsOf(def));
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
		input.client_id = def.clientId();
		input.name = std::string(def.name());
		input.flags = FlagFactsOf(def);
		input.volume = static_cast<int>(std::max<int64_t>(0, def.attribute(ItemAttributeKey::Volume)));
		input.speed = static_cast<int>(std::max<int64_t>(0, def.attribute(ItemAttributeKey::WaySpeed)));
		input.armor = static_cast<int>(std::max<int64_t>(0, def.attribute(ItemAttributeKey::Armor)));
		input.attack = static_cast<int>(std::max<int64_t>(0, def.attribute(ItemAttributeKey::Attack)));
		input.defense = static_cast<int>(std::max<int64_t>(0, def.attribute(ItemAttributeKey::Defense)));
		input.charges = static_cast<uint32_t>(std::max<int64_t>(0, def.attribute(ItemAttributeKey::Charges)));
		const int64_t raw_weight = def.attribute(ItemAttributeKey::Weight);
		if (raw_weight > 0) {
			input.weight_oz = static_cast<float>(raw_weight) / 100.0f;
		}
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

	wxSize BrushTooltipCardRenderer::MeasureWithNVG(NVGcontext* vg, float dpi_scale) const {
		const TextMeasureFn measure = [vg](std::string_view text, float font_size) -> float {
			if (text.empty() || !vg) {
				return 0.0f;
			}
			nvgFontFace(vg, "sans");
			nvgFontSize(vg, font_size);
			float bounds[4] {};
			return nvgTextBounds(vg, 0.0f, 0.0f, text.data(), text.data() + text.size(), bounds);
		};
		const CardLayout layout = ComputeLayout(card_, measure, dpi_scale, LayoutOptions { .tile_size = tile_size_ });
		return wxSize(static_cast<int>(std::ceil(layout.width)), static_cast<int>(std::ceil(layout.height)));
	}

	void BrushTooltipCardRenderer::Paint(NVGcontext* vg, NanoVGCanvas& canvas, int width, int height, float dpi_scale) const {
		const TextMeasureFn measure = [vg](std::string_view text, float font_size) -> float {
			if (text.empty()) {
				return 0.0f;
			}
			nvgFontFace(vg, "sans");
			nvgFontSize(vg, font_size);
			float bounds[4] {};
			return nvgTextBounds(vg, 0.0f, 0.0f, text.data(), text.data() + text.size(), bounds);
		};
		const CardLayout layout = ComputeLayout(card_, measure, dpi_scale, LayoutOptions { .tile_size = tile_size_ });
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

		// Left column: flag pills
		const float k = layout.typo.ui_scale;
		for (const auto& badge : layout.flag_badges) {
			const bool negative = (badge.label == "Unpassable" || badge.label == "Unmovable");
			const bool positive = (badge.label == "Walkable" || badge.label == "Moveable");
			NVGcolor pill_bg = ThemeNv(Theme::Role::TooltipSlotBg);
			NVGcolor pill_border = ThemeNv(Theme::Role::TooltipDividerLight);
			NVGcolor pill_text = ThemeNv(Theme::Role::TooltipBodyText);
			if (negative) {
				const wxColour err = Theme::Get(Theme::Role::Warning);
				pill_bg = nvgRGBA(err.Red(), err.Green(), err.Blue(), 38);
				pill_border = nvgRGBA(err.Red(), err.Green(), err.Blue(), 140);
			} else if (positive) {
				const wxColour ok = Theme::Get(Theme::Role::Success);
				pill_bg = nvgRGBA(ok.Red(), ok.Green(), ok.Blue(), 34);
				pill_border = nvgRGBA(ok.Red(), ok.Green(), ok.Blue(), 130);
			}

			nvgBeginPath(vg);
			nvgRoundedRect(vg, badge.rect.x, badge.rect.y, badge.rect.w, badge.rect.h, 3.0f * k);
			nvgFillColor(vg, pill_bg);
			nvgFill(vg);
			nvgStrokeColor(vg, pill_border);
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			nvgFontSize(vg, layout.typo.badge_font);
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, pill_text);
			nvgText(
				vg,
				badge.rect.x + badge.rect.w * 0.5f,
				badge.rect.y + badge.rect.h * 0.5f,
				badge.label.data(),
				badge.label.data() + badge.label.size()
			);
		}

		// Decay & stat lines
		if (layout.decay_line.has_value()) {
			nvgFontSize(vg, layout.typo.body_font);
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
			nvgFillColor(vg, ThemeNv(Theme::Role::TooltipActionId));
			const std::string& t = layout.decay_line->text;
			nvgText(vg, layout.decay_line->x, layout.decay_line->y, t.data(), t.data() + t.size());
		}

		nvgFontSize(vg, layout.typo.body_font);
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
		nvgFillColor(vg, ThemeNv(Theme::Role::TooltipSubtitleText));
		for (const auto& stat : layout.stat_lines) {
			nvgText(vg, stat.x, stat.y, stat.text.data(), stat.text.data() + stat.text.size());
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
				nvgFontSize(vg, layout.typo.section_font);
				nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
				nvgFillColor(vg, ThemeNv(Theme::Role::TooltipTitleText));
				nvgText(vg, sec.title_x, sec.title_y, sec.title.data(), sec.title.data() + sec.title.size());

				for (const auto& frame : sec.group_frames) {
					DrawSunkenBox(vg, frame.x, frame.y, frame.w, frame.h, ThemeNv(Theme::Role::TooltipSlotBg));
				}

				for (const auto& ps : sec.slots) {
					if (!ps.flush_in_group) {
						DrawSunkenBox(vg, ps.slot_rect.x, ps.slot_rect.y, ps.slot_rect.w, ps.slot_rect.h, ThemeNv(Theme::Role::TooltipSlotBg));
					}
					if (ps.slot.overflow_count > 0) {
						const std::string plus = std::format("{}+", ps.slot.overflow_count);
						nvgFontSize(vg, layout.typo.overflow_font);
						nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
						nvgFillColor(vg, ThemeNv(Theme::Role::TooltipCountText));
						nvgText(
							vg,
							ps.slot_rect.x + ps.slot_rect.w * 0.5f,
							ps.slot_rect.y + ps.slot_rect.h * 0.5f,
							plus.data(),
							plus.data() + plus.size()
						);
						continue;
					}
					if (ps.slot.item_id == 0) {
						continue;
					}

					DrawItemInSlot(
						vg,
						canvas,
						ps.slot.item_id,
						ps.slot_rect.x,
						ps.slot_rect.y,
						ps.slot_rect.w,
						ps.slot_rect.h,
						ps.flush_in_group ? 0.0f : 2.0f
					);

					if (!ps.slot.tag.empty()) {
						const float tag_font = std::max(6.8f * s, ps.slot_rect.h * 0.23f);
						const float mx = std::max(2.0f * s, ps.slot_rect.w * 0.06f);
						const float my = std::max(1.5f * s, ps.slot_rect.h * 0.04f);
						int align = NVG_ALIGN_LEFT | NVG_ALIGN_TOP;
						float tx = ps.slot_rect.x + mx;
						float ty = ps.slot_rect.y + my * 0.75f;
						switch (ps.slot.tag_anchor) {
							case TagAnchor::TopRight:
								align = NVG_ALIGN_RIGHT | NVG_ALIGN_TOP;
								tx = ps.slot_rect.x + ps.slot_rect.w - mx;
								ty = ps.slot_rect.y + my;
								break;
							case TagAnchor::BottomLeft:
								align = NVG_ALIGN_LEFT | NVG_ALIGN_BOTTOM;
								tx = ps.slot_rect.x + mx;
								ty = ps.slot_rect.y + ps.slot_rect.h - my;
								break;
							case TagAnchor::BottomRight:
								align = NVG_ALIGN_RIGHT | NVG_ALIGN_BOTTOM;
								tx = ps.slot_rect.x + ps.slot_rect.w - mx;
								ty = ps.slot_rect.y + ps.slot_rect.h - my;
								break;
							case TagAnchor::TopLeft:
							default:
								break;
						}
						const float shadow_off = std::max(1.0f * s, tag_font * 0.08f);
						nvgFontSize(vg, tag_font);
						nvgTextAlign(vg, align);
						nvgFillColor(vg, nvgRGBA(0, 0, 0, 220));
						nvgText(vg, tx + shadow_off, ty + shadow_off, ps.slot.tag.data(), ps.slot.tag.data() + ps.slot.tag.size());
						nvgFillColor(vg, ThemeNv(Theme::Role::TooltipTextValue));
						nvgText(vg, tx, ty, ps.slot.tag.data(), ps.slot.tag.data() + ps.slot.tag.size());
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
