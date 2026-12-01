//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_CONTROLS_BRUSH_TOOLTIP_CARD_H_
#define RME_PALETTE_CONTROLS_BRUSH_TOOLTIP_CARD_H_

#include "palette/controls/brush_tooltip_model.h"
#include "rendering/indicators/technical_item_registry.h"
#include "ui/controls/nanovg_tooltip_popup.h"

#include <cstdint>
#include <memory>
#include <optional>

class Brush;
class Sprite;

namespace PaletteTooltip {

	// Reads brush metadata, flags, item variants, and directional autoborders/pieces from the
	// loaded client definitions and brush structures.
	[[nodiscard]] BrushFactsInput CollectBrushTooltipInput(Brush& brush);

	// Reads item metadata, flags, and stats from ItemDefinitionStore.
	[[nodiscard]] ItemFactsInput CollectItemTooltipInput(uint32_t item_id);

	// Optional visual fallback for header icons that are not backed by a ServerItemId
	// (e.g. CreatureBrush sprites, EditorIcons, or TechnicalItemRegistry badges).
	struct HeaderVisual {
		Sprite* sprite = nullptr;
		int32_t look_id = 0;
		rme::rendering::TileIndicatorType badge = rme::rendering::TileIndicatorType::None;
	};

	// NanoVG renderer for both 1-column (RAW/Item/Creature) and 2-column (Ground/Wall/Carpet/Table/Doodad)
	// tooltip cards, styled with Theme::Role::TooltipWindow* and TooltipSlot* colors.
	class BrushTooltipCardRenderer final : public rme::ui::tooltip::INanoVGTooltipRenderer {
	public:
		explicit BrushTooltipCardRenderer(
			CardData card,
			HeaderVisual header_visual = {},
			std::optional<float> tile_size = std::nullopt
		);

		[[nodiscard]] wxSize MeasurePrePaint(wxWindow* reference, float dpi_scale) const override;
		[[nodiscard]] wxSize MeasureWithNVG(NVGcontext* vg, float dpi_scale) const override;
		[[nodiscard]] uint32_t AnimationIntervalMs() const override;
		void SetAnimationStep(uint32_t step) override;
		void Paint(NVGcontext* vg, NanoVGCanvas& canvas, int width, int height, float dpi_scale) const override;

	private:
		[[nodiscard]] const CardLayout& EnsureNVGLayout(NVGcontext* vg, float dpi_scale) const;

		CardData card_;
		HeaderVisual header_visual_;
		float tile_size_ = 32.0f;
		uint32_t anim_step_ = 0;
		mutable NVGcontext* cached_vg_ = nullptr;
		mutable float cached_dpi_scale_ = 0.0f;
		mutable bool has_cached_layout_ = false;
		mutable CardLayout cached_layout_;
	};

	[[nodiscard]] std::unique_ptr<rme::ui::tooltip::INanoVGTooltipRenderer> MakeBrushTooltipRenderer(Brush& brush);
	[[nodiscard]] std::unique_ptr<rme::ui::tooltip::INanoVGTooltipRenderer> MakeItemTooltipRenderer(uint32_t item_id);

} // namespace PaletteTooltip

#endif
