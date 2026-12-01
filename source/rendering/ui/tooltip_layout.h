//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_RENDERING_UI_TOOLTIP_LAYOUT_H_
#define RME_RENDERING_UI_TOOLTIP_LAYOUT_H_

namespace rme::rendering {

	struct MapTooltipSlotGeometry {
		float tileScale = 1.0f;       // Font & spacing multiplier relative to 32 px baseline
		float defaultPadding = 8.0f;  // Scaled outer padding
		float headerGap = 8.0f;       // Gap between header slot and title block
		float minWidth = 160.0f;      // Scaled card minimum width
		float maxWidth = 260.0f;      // Scaled card soft max width before wide grids/headers
		float titleFontSize = 12.0f;
		float subtitleFontSize = 10.0f;
		float bodyFontSize = 11.0f;
		float summaryFontSize = 11.5f;
		float countFontSize = 10.0f;
		float slotSize = 32.0f;       // Header & container item slot square dimension
		float pitch = 34.0f;          // Container slot stride (slotSize + 2.0f)
		float interiorSize = 30.0f;   // Slot background fill size (slotSize - 2.0f)
		float bevelMax = 31.5f;       // Bottom/right bevel edge (slotSize - 0.5f)
		float halfSlot = 16.0f;       // Slot horizontal/vertical center (slotSize * 0.5f)
		float countTextX = 31.0f;     // Right-aligned stack count X (slotSize - 1.0f)
		float countTextY = 31.0f;     // Bottom-aligned stack count Y (slotSize - 1.0f)
		float headerBandHeight = 32.0f;
		float headerHeight = 48.0f;   // headerBandHeight + padding * 2.0f
		float headerSlotY = 8.0f;     // Slot top Y vertically centered inside header band
		float titleSingleY = 24.0f;   // Middle-aligned Y for single-line header title
		float titleTwoLineY = 10.0f;  // Top-aligned Y for two-line header title
		float subtitleTwoLineY = 26.0f;
	};

	struct MapTooltipCullingMargins {
		float horizontal = 150.0f; // Symmetric left/right culling margin
		float top = 50.0f;
		float bottom = 300.0f;
	};

	[[nodiscard]] MapTooltipSlotGeometry ComputeMapTooltipSlotGeometry(
		float innerSlotSize,
		float padding,
		bool hasSubtitle
	) noexcept;

	[[nodiscard]] float ComputeMapTooltipWidth(
		float minWidth,
		float maxWidth,
		float minTargetWidth,
		float headerContentWidth,
		float actualFieldsMaxWidth,
		float gridWidth
	) noexcept;

	[[nodiscard]] MapTooltipCullingMargins ComputeMapTooltipCullingMargins(float innerSlotSize) noexcept;

} // namespace rme::rendering

#endif
