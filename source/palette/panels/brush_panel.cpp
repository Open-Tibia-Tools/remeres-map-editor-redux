#include "palette/panels/brush_panel.h"
#include "ui/gui.h"
#include "app/settings.h"
#include "palette/palette_window.h" // For PaletteWindow dynamic_casts
#include "palette/controls/virtual_brush_grid.h"
#include <spdlog/spdlog.h>
#include <wx/wrapsizer.h>
#include <algorithm>
#include <iterator>

// ============================================================================
// Brush Panel
// A container of brush buttons

BrushPanel::BrushPanel(wxWindow* parent) :
	wxPanel(parent, wxID_ANY),
	tileset(nullptr),
	brushbox(nullptr),
	indicator_dogear(g_settings.getBoolean(Config::PALETTE_INDICATOR_DOGEAR)),
	grid_spacing((g_settings.getInteger(Config::PALETTE_GRID_SPACING) == 2 || g_settings.getInteger(Config::PALETTE_GRID_SPACING) == 6) ? g_settings.getInteger(Config::PALETTE_GRID_SPACING) : 4),
	loaded(false),
	list_type(BRUSHLIST_ICONS_32) {
	sizer = new wxBoxSizer(wxVERTICAL);
	SetSizerAndFit(sizer);
}

BrushPanel::~BrushPanel() {
	////
}

void BrushPanel::SetDisplayMode(TilesetDisplayMode mode) {
	if (mode == TilesetDisplayMode::List) {
		list_type = BRUSHLIST_LISTBOX;
	} else {
		if (tile_size_px == 64) {
			list_type = BRUSHLIST_ICONS_64;
		} else if (tile_size_px == 128) {
			list_type = BRUSHLIST_ICONS_128;
		} else {
			list_type = BRUSHLIST_ICONS_32;
		}
	}
	if (brushbox) {
		brushbox->SetDisplayMode(mode);
	}
}

void BrushPanel::AssignTileset(const DynamicTilesetDefinition* _tileset) {
	if (_tileset != tileset) {
		InvalidateContents();
		tileset = _tileset;
	}
}

void BrushPanel::SetListType(BrushListType ltype) {
	if (list_type != ltype) {
		InvalidateContents();
		list_type = ltype;
		if (ltype == BRUSHLIST_ICONS_32) {
			tile_size_px = 32;
		} else if (ltype == BRUSHLIST_ICONS_64) {
			tile_size_px = 64;
		} else if (ltype == BRUSHLIST_ICONS_128) {
			tile_size_px = 128;
		}
	}
}

void BrushPanel::SetListType(wxString ltype) {
	if (ltype == "32x32 px" || ltype == "small icons" || ltype == "large icons") {
		SetListType(BRUSHLIST_ICONS_32);
	} else if (ltype == "64x64 px") {
		SetListType(BRUSHLIST_ICONS_64);
	} else if (ltype == "128x128 px") {
		SetListType(BRUSHLIST_ICONS_128);
	} else if (ltype == "listbox" || ltype == "List style") {
		SetListType(BRUSHLIST_LISTBOX);
	} else if (ltype == "textlistbox") {
		SetListType(BRUSHLIST_TEXT_LISTBOX);
	}
}

void BrushPanel::InvalidateContents() {
	sizer->Clear(true);
	loaded = false;
	brushbox = nullptr;
}

void BrushPanel::LoadContents() {
	if (loaded) {
		return;
	}

	ASSERT(tileset != nullptr);

	switch (list_type) {
		case BRUSHLIST_ICONS_32:
		case BRUSHLIST_ICONS_64:
		case BRUSHLIST_ICONS_128:
			brushbox = new VirtualBrushGrid(this, tileset, tile_size_px);
			break;
		case BRUSHLIST_LISTBOX:
		case BRUSHLIST_TEXT_LISTBOX: {
			auto vbg = new VirtualBrushGrid(this, tileset, tile_size_px);
			vbg->SetDisplayMode(VirtualBrushGrid::DisplayMode::List);
			brushbox = vbg;
			break;
		}
		default:
			break;
	}

	if (!brushbox) {
		return;
	}

	if (has_sort) {
		brushbox->SetSort(sort_key, sort_dir);
	}
	brushbox->SetShowLabels(show_labels);
	brushbox->SetTileSize(tile_size_px);
	if (auto* vbg = dynamic_cast<VirtualBrushGrid*>(brushbox)) {
		vbg->SetBrushIndicators(indicator_dogear);
		vbg->SetGridSpacing(grid_spacing);
	}
	if (category != PaletteFilters::Category::All) {
		brushbox->SetCategory(category);
	}
	if (!filter_query.empty() || has_override_brushes) {
		brushbox->SetFilterQuery(filter_query, has_override_brushes ? &override_brushes : nullptr);
	}

	loaded = true;
	sizer->Add(brushbox->GetSelfWindow(), wxSizerFlags(1).Expand());
	Layout();
	Fit();
	if (const Brush* current = g_gui.GetCurrentBrush()) {
		brushbox->SelectBrush(current);
	}
}

void BrushPanel::SetSort(TilesetSortKey key, TilesetSortDirection dir) {
	has_sort = true;
	sort_key = key;
	sort_dir = dir;
	if (brushbox) {
		brushbox->SetSort(key, dir);
	}
}

void BrushPanel::ClearSort() {
	has_sort = false;
	if (brushbox) {
		brushbox->ClearSort();
	}
}

void BrushPanel::SetShowLabels(bool show) {
	show_labels = show;
	if (brushbox) {
		brushbox->SetShowLabels(show);
	}
}

void BrushPanel::SetTileSize(int sizePx) {
	tile_size_px = sizePx;
	if (brushbox) {
		brushbox->SetTileSize(sizePx);
	}
}

void BrushPanel::SetFilterQuery(const std::string& query, const std::vector<Brush*>* overrideSource) {
	filter_query = query;
	if (overrideSource) {
		override_brushes = *overrideSource;
		has_override_brushes = true;
	} else {
		override_brushes.clear();
		has_override_brushes = false;
	}
	if (brushbox) {
		brushbox->SetFilterQuery(filter_query, has_override_brushes ? &override_brushes : nullptr);
	}
}

void BrushPanel::SetCategory(PaletteFilters::Category picked) {
	category = picked;
	if (brushbox) {
		brushbox->SetCategory(category);
	}
}

void BrushPanel::SelectFirstBrush() {
	if (loaded) {
		ASSERT(brushbox != nullptr);
		brushbox->SelectFirstBrush();
	}
}

Brush* BrushPanel::GetSelectedBrush() const {
	if (loaded) {
		ASSERT(brushbox != nullptr);
		return brushbox->GetSelectedBrush();
	}

	if (tileset && tileset->size() > 0) {
		return tileset->brushes[0];
	}
	return nullptr;
}

bool BrushPanel::SelectBrush(const Brush* whatbrush) {
	if (loaded) {
		ASSERT(brushbox != nullptr);
		return brushbox->SelectBrush(whatbrush);
	}

	for (const auto* brush : tileset->brushes) {
		if (brush == whatbrush) {
			LoadContents();
			return brushbox->SelectBrush(whatbrush);
		}
	}
	return false;
}

void BrushPanel::OnSwitchIn() {
	spdlog::info("BrushPanel::OnSwitchIn");
	LoadContents();
}

void BrushPanel::OnSwitchOut() {
	////
}



void BrushPanel::SetBrushIndicators(bool dogEar) {
	indicator_dogear = dogEar;
	if (auto* vbg = dynamic_cast<VirtualBrushGrid*>(brushbox)) {
		vbg->SetBrushIndicators(dogEar);
	}
}

void BrushPanel::SetGridSpacing(int spacing) {
	grid_spacing = spacing;
	if (auto* vbg = dynamic_cast<VirtualBrushGrid*>(brushbox)) {
		vbg->SetGridSpacing(spacing);
	}
}
