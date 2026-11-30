//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/dialogs/brush_creator/brush_creator_window.h"

#include "brushes/brush.h"
#include "brushes/ground/auto_border.h"
#include "io/brush_creator_service.h"
#include "ui/dialog_util.h"
#include "ui/dialogs/brush_creator/border_editor_panel.h"
#include "ui/dialogs/brush_creator/candidate_panel.h"
#include "ui/dialogs/brush_creator/ground_editor_panel.h"
#include "ui/gui.h"
#include "ui/gui_ids.h"
#include "ui/main_menubar.h"
#include "ui/theme.h"
#include "util/common.h"

#include <wx/button.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#include <format>

namespace {

	// A few lines at most: a long list (e.g. every item of a group) would squeeze the window.
	constexpr size_t kShownProblems = 3;

	std::string ProblemsText(const std::vector<std::string>& problems) {
		if (problems.empty()) {
			return "Ready to export.";
		}
		std::string text;
		for (size_t index = 0; index < problems.size() && index < kShownProblems; ++index) {
			if (!text.empty()) {
				text += '\n';
			}
			text += problems[index];
		}
		if (problems.size() > kShownProblems) {
			text += std::format("\n...and {} more.", problems.size() - kShownProblems);
		}
		return text;
	}

	std::string FileList(const std::vector<std::string>& files) {
		std::string text;
		for (const std::string& file : files) {
			text += '\n' + file;
		}
		return text;
	}

} // namespace

BrushCreatorWindow::BrushCreatorWindow(wxWindow* parent) :
	wxDialog(parent, wxID_ANY, "Brush Creator", wxDefaultPosition, wxSize(Theme::Grid(275), Theme::Grid(160)), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
	ReadLoadedData();
	const int gap = Theme::Grid(2);

	auto* main_sizer = new wxBoxSizer(wxVERTICAL);
	auto* intro = new wxStaticText(this, wxID_ANY,
		"Build a border and a ground brush from items no brush uses yet. Pick a candidate group, click its items into the "
		"border edges or the ground, then export. The entries go to brush_creator.xml in the client's data folder.");
	intro->Wrap(Theme::Grid(260));
	main_sizer->Add(intro, wxSizerFlags().Expand().Border(wxALL, gap));

	border = new BorderEditorPanel(this, [this] { UpdateProblems(); });
	ground = new GroundEditorPanel(this, [this] { UpdateProblems(); });
	candidates = new CandidatePanel(this, CandidatePanel::Callbacks {
		.pick = [this](uint16_t id, CandidatePanel::PickTarget target) {
			if (target == CandidatePanel::PickTarget::Ground) {
				ground->AddItem(id);
			} else {
				border->AssignToSelectedEdge(id);
			}
		},
		.group_as_border = [this](std::span<const uint16_t> group) { border->SetDraft(BrushCreator::SuggestBorder(group)); },
		.group_as_ground = [this](std::span<const uint16_t> group) { ground->SetItems(group); },
	});

	auto* columns = new wxBoxSizer(wxHORIZONTAL);
	columns->Add(candidates, wxSizerFlags(3).Expand().Border(wxLEFT | wxRIGHT, gap));
	columns->Add(border, wxSizerFlags(3).Expand().Border(wxRIGHT, gap));
	columns->Add(ground, wxSizerFlags(4).Expand().Border(wxRIGHT, gap));
	main_sizer->Add(columns, wxSizerFlags(1).Expand());

	problems_label = new wxStaticText(this, wxID_ANY, wxEmptyString);
	main_sizer->Add(problems_label, wxSizerFlags().Expand().Border(wxALL, gap));

	auto* buttons = new wxBoxSizer(wxHORIZONTAL);
	buttons->AddStretchSpacer();
	export_button = new wxButton(this, wxID_ANY, "Export");
	export_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnExport(); });
	buttons->Add(export_button, wxSizerFlags().Border(wxRIGHT, Theme::Grid(1)));
	buttons->Add(new wxButton(this, wxID_CANCEL, "Close"));
	main_sizer->Add(buttons, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, gap));
	SetEscapeId(wxID_CANCEL);

	SetSizer(main_sizer);
	UpdateProblems();
	CenterOnParent();
}

void BrushCreatorWindow::ReadLoadedData() {
	loaded_brush_names.clear();
	for (const auto& [name, brush] : g_brushes.getMap()) {
		loaded_brush_names.push_back(name);
	}
	loaded_border_ids.clear();
	for (const auto& [id, auto_border] : g_brushes.getBorders()) {
		loaded_border_ids.push_back(id);
	}
}

BrushCreator::ExportInput BrushCreatorWindow::CollectInput() const {
	BrushCreator::ExportInput input;
	input.border = border->Draft();
	input.ground = ground->Draft();
	input.export_border = border->ExportEnabled();
	input.export_ground = ground->ExportEnabled();
	input.existing_brush_names = loaded_brush_names;
	input.existing_border_ids = loaded_border_ids;
	return input;
}

void BrushCreatorWindow::UpdateProblems() {
	if (!problems_label || !export_button) {
		return; // a panel reported a change while the window was still being built
	}
	const BrushCreator::ExportInput input = CollectInput();
	border->SetGroundPreview(input.ground.variants.empty() ? std::nullopt : std::optional<uint16_t>(input.ground.variants.front().id));
	const std::vector<std::string> problems = BrushCreator::Validate(input);
	problems_label->SetLabel(wxstr(ProblemsText(problems)));
	export_button->Enable(problems.empty());
	Layout();
}

void BrushCreatorWindow::OnExport() {
	BrushCreatorService::ExportRequest request;
	request.input = CollectInput();
	if (request.input.export_ground) {
		request.terrain_tileset = ground->TerrainTileset();
	}

	const BrushCreatorService::ExportResult result = BrushCreatorService::Export(request);
	if (!result.ok) {
		std::string message = result.error;
		if (result.not_restored.empty()) {
			message += "\n\nNothing was changed.";
		} else {
			message += "\n\nThese files could not be put back as they were; restore them from a backup:" + FileList(result.not_restored);
		}
		DialogUtil::PopupDialog(this, "Brush Creator", wxstr(message), wxOK | wxICON_ERROR);
		return;
	}

	std::string message = "Exported";
	if (result.border_id) {
		message += std::format(" border {}", *result.border_id);
	}
	if (request.input.export_ground) {
		message += std::format("{} ground brush \"{}\"", result.border_id ? " and" : "", request.input.ground.name);
	}
	message += " to:" + FileList(result.written_files) + "\n\nReload the data files now to use them?";
	if (DialogUtil::PopupDialog(this, "Brush Creator", wxstr(message), wxYES_NO | wxICON_INFORMATION) == wxID_YES) {
		ReloadDataFiles();
	}
	UpdateProblems();
}

void BrushCreatorWindow::ReloadDataFiles() {
	// The reload frees the sprites the edge buttons and the candidate grid point at.
	border->DetachSprites();
	candidates->ClearSpriteCache();
	if (g_gui.root) {
		wxCommandEvent reload(wxEVT_MENU, MAIN_FRAME_MENU + MenuBar::RELOAD_DATA);
		g_gui.root->GetEventHandler()->ProcessEvent(reload);
	}
	// Always, also when the reload failed: the buttons show the current sprites again.
	border->RebindSprites();
	candidates->ClearSpriteCache();
	ReadLoadedData();
	candidates->RefreshCandidates(); // the exported items are no longer candidates
}
