//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/tileset_target_choice.h"

#include "ui/theme.h"
#include "util/common.h"

#include <wx/choice.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <algorithm>
#include <format>
#include <iterator>

namespace {

	constexpr int kNoneIndex = 0;
	constexpr const char* kNoneLabel = "(none)";
	constexpr const char* kNewLabel = "(new tileset)";

} // namespace

TilesetTargetChoice::TilesetTargetChoice(wxWindow* parent, BrushCreator::TilesetPalette palette, std::function<void()> on_change_) :
	wxPanel(parent),
	on_change(std::move(on_change_)) {
	auto* row = new wxBoxSizer(wxHORIZONTAL);
	row->Add(new wxStaticText(this, wxID_ANY, wxstr(std::format("Add to {} tileset:", BrushCreator::PaletteName(palette)))),
		wxSizerFlags().CenterVertical().Border(wxRIGHT, Theme::Grid(2)));
	choice = new wxChoice(this, wxID_ANY);
	choice->SetToolTip("An existing tileset gets a line for the brush. A new tileset gets its own file, and palettes.xml includes it.");
	choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
		new_name->Enable(NewSelected());
		Changed();
	});
	row->Add(choice, wxSizerFlags(1).CenterVertical().Border(wxRIGHT, Theme::Grid(1)));
	new_name = new wxTextCtrl(this, wxID_ANY);
	new_name->SetHint("New tileset name");
	new_name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Changed(); });
	row->Add(new_name, wxSizerFlags(1).CenterVertical());
	SetSizer(row);
	SetTilesets({});
}

void TilesetTargetChoice::SetTilesets(std::span<const std::string> names) {
	const BrushCreator::TilesetTarget previous = Target();

	choice->Clear();
	choice->Append(kNoneLabel);
	for (const std::string& name : names) {
		choice->Append(wxstr(name));
	}
	choice->Append(kNewLabel);

	const int new_index = static_cast<int>(choice->GetCount()) - 1;
	int selection = kNoneIndex;
	if (previous.mode != BrushCreator::TilesetTarget::Mode::None) {
		// Looked up among the tileset names only, so a tileset named like a label ("(none)") is found
		// as itself. Existing names sit between "(none)" and "(new tileset)".
		const auto found = previous.name.empty() ? names.end() : std::ranges::find_if(names, [&previous](const std::string& name) {
			return wxstr(name).IsSameAs(wxstr(previous.name), false);
		});
		if (found != names.end()) {
			selection = kNoneIndex + 1 + static_cast<int>(std::distance(names.begin(), found));
			new_name->ChangeValue(wxEmptyString);
		} else if (previous.mode == BrushCreator::TilesetTarget::Mode::New) {
			selection = new_index;
		}
	}
	choice->SetSelection(selection);
	new_name->Enable(NewSelected());
}

BrushCreator::TilesetTarget TilesetTargetChoice::Target() const {
	const int selection = choice->GetSelection();
	if (selection == wxNOT_FOUND || selection == kNoneIndex) {
		return {};
	}
	if (NewSelected()) {
		return { BrushCreator::TilesetTarget::Mode::New, nstr(new_name->GetValue().Trim().Trim(false)) };
	}
	return { BrushCreator::TilesetTarget::Mode::Existing, nstr(choice->GetString(static_cast<unsigned int>(selection))) };
}

bool TilesetTargetChoice::NewSelected() const {
	const int count = static_cast<int>(choice->GetCount());
	return count > 0 && choice->GetSelection() == count - 1;
}

void TilesetTargetChoice::Changed() {
	if (on_change) {
		on_change();
	}
}
