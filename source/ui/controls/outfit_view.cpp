// SPDX-License-Identifier: MIT
#include "ui/controls/outfit_view.h"

#include "rendering/core/graphics.h"
#include "ui/gui.h"
#include "util/grid_cell_renderer.h"

#include <algorithm>
#include <nanovg.h>

OutfitView::OutfitView(wxWindow* parent, const wxSize& size, long style) :
	NanoVGCanvas(parent, wxID_ANY, style),
	m_bestSize(size) {
	SetMinClientSize(size);
}

void OutfitView::SetOutfit(const Outfit& outfit) {
	m_outfit = outfit;
	Refresh(false);
}

void OutfitView::SetDirection(Direction direction) {
	m_direction = direction;
	Refresh(false);
}

void OutfitView::SetFillRatio(float ratio) {
	m_fillRatio = std::clamp(ratio, 0.0f, 1.0f);
	Refresh(false);
}

void OutfitView::SetFallbackIcon(std::string_view asset_path) {
	m_fallbackIcon = std::string(asset_path);
	Refresh(false);
}

wxSize OutfitView::DoGetBestClientSize() const {
	return m_bestSize;
}

void OutfitView::OnNanoVGPaint(NVGcontext* vg, int width, int height) {
	const float slot_w = width * m_fillRatio;
	const float slot_h = height * m_fillRatio;
	const float slot_x = (width - slot_w) / 2.0f;
	const float slot_y = (height - slot_h) / 2.0f;

	int texture = 0;
	if (GameSprite* sprite = g_gui.gfx.getCreatureSprite(m_outfit.lookType)) {
		const HoverAnimation hover_animation(*this, true);
		texture = GetOrCreateOutfitTexture(*sprite, m_outfit, m_direction);
	} else if (!m_fallbackIcon.empty()) {
		texture = GetOrCreateStaticImage(m_fallbackIcon);
	}
	if (texture > 0) {
		rme::ui::grid::DrawSpriteFitted(vg, slot_x, slot_y, slot_w, slot_h, texture);
	}
}
