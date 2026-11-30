//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "rendering/ui/tooltip_layout.h"

#include <algorithm>

namespace rme::rendering {

	MapTooltipSlotGeometry ComputeMapTooltipSlotGeometry(float innerSlotSize, float padding, bool hasSubtitle) noexcept {
		const float slot = std::clamp(innerSlotSize, 16.0f, 128.0f);
		const float scale = std::clamp(slot / 32.0f, 0.85f, 3.0f);
		const float textBlockH = hasSubtitle ? (28.0f * scale) : (14.0f * scale);
		const float bandH = std::max(slot, textBlockH);
		const float textTop = padding + (bandH - textBlockH) * 0.5f;

		MapTooltipSlotGeometry geom;
		geom.tileScale = scale;
		geom.defaultPadding = 8.0f * scale;
		geom.headerGap = 8.0f * scale;
		geom.minWidth = 160.0f * scale;
		geom.maxWidth = 260.0f * scale;
		geom.titleFontSize = 12.0f * scale;
		geom.subtitleFontSize = 10.0f * scale;
		geom.bodyFontSize = 11.0f * scale;
		geom.summaryFontSize = 11.5f * scale;
		geom.countFontSize = 10.0f * scale;
		geom.slotSize = slot;
		geom.pitch = slot + 2.0f;
		geom.interiorSize = std::max(1.0f, slot - 2.0f);
		geom.bevelMax = slot - 0.5f;
		geom.halfSlot = slot * 0.5f;
		geom.countTextX = slot - 1.0f;
		geom.countTextY = slot - 1.0f;
		geom.headerBandHeight = bandH;
		geom.headerHeight = bandH + padding * 2.0f;
		geom.headerSlotY = padding + (bandH - slot) * 0.5f;
		geom.titleSingleY = padding + bandH * 0.5f;
		geom.titleTwoLineY = textTop;
		geom.subtitleTwoLineY = textTop + 16.0f * scale;
		return geom;
	}

	float ComputeMapTooltipWidth(
		float minWidth,
		float maxWidth,
		float minTargetWidth,
		float headerContentWidth,
		float actualFieldsMaxWidth,
		float gridWidth
	) noexcept {
		const float effectiveMaxWidth = std::max({ maxWidth, gridWidth, headerContentWidth });
		const float needed = std::max({ minTargetWidth, headerContentWidth, actualFieldsMaxWidth, gridWidth });
		return std::clamp(needed, minWidth, effectiveMaxWidth);
	}

	MapTooltipCullingMargins ComputeMapTooltipCullingMargins(float innerSlotSize) noexcept {
		const float slot = std::clamp(innerSlotSize, 16.0f, 128.0f);
		MapTooltipCullingMargins margins;
		margins.horizontal = std::max(150.0f, 4.5f * slot + 6.0f);
		margins.top = 50.0f;
		margins.bottom = std::max(300.0f, 9.0f * slot + 160.0f);
		return margins;
	}

} // namespace rme::rendering
