#include "palette/controls/palette_search_ctrl.h"
//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#include "app/main.h"

#include "ui/dat_debug_view.h"

#include "rendering/core/graphics.h"
#include "ui/gui.h"
#include "ui/theme.h"
#include "util/grid_cell_renderer.h"
#include "util/nanovg_listbox.h"
#include "util/nvg_utils.h"

#include <array>
#include <charconv>
#include <nanovg.h>
#include <vector>

// ============================================================================
//

// One row per client sprite, drawn through NanoVG like the other UI lists, so
// sprites animate under Show > UI Tile Animation.
class DatDebugViewListBox : public NanoVGListBox {
public:
	DatDebugViewListBox(wxWindow* parent, wxWindowID id);

	void OnDrawItem(NVGcontext* vg, const wxRect& rect, size_t index) override;
	int OnMeasureItem(size_t index) const override;

protected:
	std::vector<Sprite*> sprites;
};

DatDebugViewListBox::DatDebugViewListBox(wxWindow* parent, wxWindowID id) :
	NanoVGListBox(parent, id, wxLB_SINGLE) {
	sprites.reserve(g_gui.gfx.getItemSpriteMaxID());
	for (int id = 0; id < g_gui.gfx.getItemSpriteMaxID(); ++id) {
		Sprite* spr = g_gui.gfx.getSprite(id);
		if (spr) {
			sprites.push_back(spr);
		}
	}
	SetItemCount(sprites.size());
}

void DatDebugViewListBox::OnDrawItem(NVGcontext* vg, const wxRect& rect, size_t n) {
	if (n < sprites.size()) {
		const int tex = GetOrCreateSpriteTexture(vg, sprites[n]);
		if (tex > 0) {
			rme::ui::grid::DrawSpriteFitted(vg, static_cast<float>(rect.x), static_cast<float>(rect.y), 32.0f, 32.0f, tex);
		}
	}

	const wxColour text = IsSelected(static_cast<int>(n)) ? Theme::Get(Theme::Role::TextOnAccent) : Theme::Get(Theme::Role::Text);
	nvgFontSize(vg, 12.0f);
	nvgFontFace(vg, "sans");
	nvgFillColor(vg, NvgUtils::ToNvColor(text));
	nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
	// Formatted on the stack: no allocation per painted row.
	std::array<char, 24> label {};
	const auto [label_end, error] = std::to_chars(label.data(), label.data() + label.size(), n);
	if (error == std::errc()) {
		nvgText(vg, static_cast<float>(rect.x + 40), rect.y + rect.height / 2.0f, label.data(), label_end);
	}
}

int DatDebugViewListBox::OnMeasureItem(size_t WXUNUSED(n)) const {
	return 32;
}

// ============================================================================
//

DatDebugView::DatDebugView(wxWindow* parent) :
	wxPanel(parent) {
	wxSizer* sizer = new wxBoxSizer(wxVERTICAL);

	search_field = new PaletteSearchCtrl(this, wxID_ANY);
	search_field->SetDescriptiveText("Filter sprites by ID...");
	search_field->SetFocus();
	sizer->Add(search_field, wxSizerFlags().Expand());

	item_list = new DatDebugViewListBox(this, wxID_ANY);
	item_list->SetMinSize(FromDIP(wxSize(470, 400)));
	sizer->Add(item_list, wxSizerFlags(1).Expand().Border(wxALL, 2));

	SetSizerAndFit(sizer);
	Centre(wxBOTH);

	search_field->Bind(wxEVT_TEXT, &DatDebugView::OnTextChange, this);
	item_list->Bind(wxEVT_LISTBOX_DCLICK, &DatDebugView::OnClickList, this);
}

DatDebugView::~DatDebugView() {
	////
}

void DatDebugView::OnTextChange(wxCommandEvent& evt) {
	////
}

void DatDebugView::OnClickList(wxCommandEvent& evt) {
	////
}
