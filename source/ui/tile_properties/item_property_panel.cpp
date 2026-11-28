//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "map/tile_operations.h"
#include "app/main.h"
#include "ui/tile_properties/item_property_panel.h"
#include "ui/gui.h"
#include "game/item.h"
#include "map/tile.h"
#include "map/map.h"
#include "editor/editor.h"
#include "editor/action.h"
#include "editor/action_queue.h"
#include "ui/numbertextctrl.h"
#include "ui/theme.h"
#include "ui/tile_properties/tile_inspector_model.h"

ItemPropertyPanel::ItemPropertyPanel(wxWindow* parent) :
	CustomPropertyPanel(parent), current_item(nullptr), current_tile(nullptr), current_map(nullptr) {

	wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);

	item_info_label = new wxStaticText(this, wxID_ANY, "");
	item_info_label->SetFont(item_info_label->GetFont().Bold());
	main_sizer->Add(item_info_label, wxSizerFlags().Expand().Border(wxALL, 5));

	wxStaticBoxSizer* action_sizer = new wxStaticBoxSizer(wxVERTICAL, this, "Action");

	wxFlexGridSizer* action_grid = new wxFlexGridSizer(2, 2, 5, 5);
	action_grid->AddGrowableCol(1);

	action_grid->Add(new wxStaticText(action_sizer->GetStaticBox(), wxID_ANY, "Action ID:"), wxSizerFlags().CenterVertical());
	// The field range is wider than the id range on purpose: the field would clamp 100000 to
	// 65535 and -5 to 0 without a word, the inspector rules report them instead.
	action_id_field = new NumberTextCtrl(action_sizer->GetStaticBox(), wxID_ANY, 0, -999999, 999999, wxTE_PROCESS_ENTER, "ActionID");
	action_id_field->SetToolTip("0 or 100-65535. Enter or leaving the field applies it.");
	action_grid->Add(action_id_field, wxSizerFlags(1).Expand());

	action_grid->Add(new wxStaticText(action_sizer->GetStaticBox(), wxID_ANY, "Unique ID:"), wxSizerFlags().CenterVertical());
	unique_id_field = new NumberTextCtrl(action_sizer->GetStaticBox(), wxID_ANY, 0, -999999, 999999, wxTE_PROCESS_ENTER, "UniqueID");
	unique_id_field->SetToolTip("0 or 1000-65535. Enter or leaving the field applies it.");
	action_grid->Add(unique_id_field, wxSizerFlags(1).Expand());

	action_sizer->Add(action_grid, wxSizerFlags(1).Expand().Border(wxALL, 5));
	id_error_label = new wxStaticText(action_sizer->GetStaticBox(), wxID_ANY, "");
	id_error_label->SetForegroundColour(Theme::Get(Theme::Role::Error));
	id_error_label->SetMinSize(wxSize(-1, id_error_label->GetCharHeight()));
	action_sizer->Add(id_error_label, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, 5));
	main_sizer->Add(action_sizer, wxSizerFlags().Expand().Border(wxALL, 5));

	count_sizer = new wxStaticBoxSizer(wxVERTICAL, this, "Quantity");
	count_spin = new wxSpinCtrl(count_sizer->GetStaticBox(), wxID_ANY);
	count_sizer->Add(count_spin, wxSizerFlags().Expand().Border(wxALL, 5));
	splash_type_choice = new wxChoice(count_sizer->GetStaticBox(), wxID_ANY);
	count_sizer->Add(splash_type_choice, wxSizerFlags().Expand().Border(wxALL, 5));
	main_sizer->Add(count_sizer, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, 5));

	text_sizer = new wxStaticBoxSizer(wxVERTICAL, this, "Text Description");
	text_ctrl = new wxTextCtrl(text_sizer->GetStaticBox(), wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(-1, 160)), wxTE_MULTILINE);
	text_sizer->Add(text_ctrl, wxSizerFlags(1).Expand().Border(wxALL, 5));
	main_sizer->Add(text_sizer, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, 5));

	SetSizer(main_sizer);

	for (NumberTextCtrl* field : { action_id_field, unique_id_field }) {
		field->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
			ids_edited = true;
			event.Skip();
		});
		field->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent& event) {
			event.Skip();
			CommitIds();
		});
		field->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
			event.Skip();
			CommitIds();
		});
	}
	count_spin->Bind(wxEVT_SPINCTRL, &ItemPropertyPanel::OnCountChange, this);
	splash_type_choice->Bind(wxEVT_CHOICE, &ItemPropertyPanel::OnSplashTypeChange, this);
	text_ctrl->Bind(wxEVT_KILL_FOCUS, &ItemPropertyPanel::OnTextChange, this);
}

ItemPropertyPanel::~ItemPropertyPanel() { }

void ItemPropertyPanel::SetItem(Item* item, Tile* tile, Map* map) {
	current_item = item;
	current_tile = tile;
	current_map = map;
	current_position = tile ? tile->getPosition() : Position();
	id_error_label->SetLabelText(wxEmptyString);

	if (item) {
		if (item->getClientID() != 0 && item->getClientID() != item->getID()) {
			item_info_label->SetLabelText(wxstr(std::format("SID: {}   CID: {} - {}", item->getID(), item->getClientID(), item->getName())));
		} else {
			item_info_label->SetLabelText(wxstr(std::format("{} - {}", item->getID(), item->getName())));
		}
		action_id_field->SetIntValue(item->getActionID());
		unique_id_field->SetIntValue(item->getUniqueID());
		action_id_field->Enable(true);
		unique_id_field->Enable(true);

		if (item->isStackable() || item->isFluidContainer() || item->isSplash() || item->isCharged()) {
			GetSizer()->Show(count_sizer, true);

			if (item->isSplash() || item->isFluidContainer()) {
				count_sizer->GetStaticBox()->SetLabelText("Fluid Type");
				count_spin->Show(false);
				splash_type_choice->Show(true);

				splash_type_choice->Clear();
				if (item->isFluidContainer()) {
					splash_type_choice->Append(wxstr(Item::LiquidID2Name(LIQUID_NONE)), (void*)(intptr_t)(LIQUID_NONE));
				}
				for (SplashType splashType : kValidSplashTypes) {
					splash_type_choice->Append(wxstr(Item::LiquidID2Name(splashType)), (void*)(intptr_t)(splashType));
				}

				if (item->getSubtype()) {
					int selection = wxNOT_FOUND;
					for (unsigned int i = 0; i < splash_type_choice->GetCount(); ++i) {
						if (reinterpret_cast<intptr_t>(splash_type_choice->GetClientData(i)) == static_cast<intptr_t>(item->getSubtype())) {
							selection = static_cast<int>(i);
							break;
						}
					}
					if (selection != wxNOT_FOUND) {
						splash_type_choice->SetSelection(selection);
					} else {
						splash_type_choice->Append(wxstr(std::format("Unknown ({})", item->getSubtype())), reinterpret_cast<void*>(static_cast<intptr_t>(item->getSubtype())));
						splash_type_choice->SetSelection(static_cast<int>(splash_type_choice->GetCount()) - 1);
					}
				} else {
					splash_type_choice->SetSelection(0);
				}
			} else {
				if (item->isCharged()) {
					count_sizer->GetStaticBox()->SetLabelText("Charges");
				} else {
					count_sizer->GetStaticBox()->SetLabelText("Count");
				}
				count_spin->Show(true);
				splash_type_choice->Show(false);
				count_spin->Enable(true);
				const int max_val = TileInspector::MaxCount({
					.stackable = item->isStackable(),
					.charged = item->isCharged(),
					.client_charged = item->isClientCharged(),
					.extra_charged = item->isExtraCharged(),
				});
				count_spin->SetRange(0, max_val);
				count_spin->SetValue(item->getCount());
			}
		} else {
			GetSizer()->Show(count_sizer, false);
			count_spin->Show(false);
			splash_type_choice->Show(false);
		}

		if (item->canHoldText() || item->canHoldDescription()) {
			GetSizer()->Show(text_sizer, true);
			text_ctrl->Show(true);
			text_ctrl->Enable(true);
			text_ctrl->ChangeValue(wxstr(item->getText()));
		} else {
			GetSizer()->Show(text_sizer, false);
			text_ctrl->Show(false);
			text_ctrl->Enable(false);
		}
	} else {
		item_info_label->SetLabelText("");
		action_id_field->SetIntValue(0);
		unique_id_field->SetIntValue(0);
		action_id_field->Enable(false);
		unique_id_field->Enable(false);
		GetSizer()->Show(count_sizer, false);
		count_spin->Show(false);
		splash_type_choice->Show(false);
		GetSizer()->Show(text_sizer, false);
		text_ctrl->Show(false);
	}
	// SetIntValue sends wxEVT_TEXT; loading an item is not an edit.
	ids_edited = false;
	Layout();
	GetParent()->Layout();
}

bool ItemPropertyPanel::IsCurrentItemLive() const {
	const Editor* editor = g_gui.GetCurrentEditor();
	return editor && current_item && current_tile && current_map == &editor->map && editor->map.getTile(current_position) == current_tile && current_tile->getIndexOf(current_item) != -1;
}

void ItemPropertyPanel::CommitIds() {
	if (!ids_edited || !IsCurrentItemLive()) {
		return;
	}

	action_id_field->CheckRange();
	unique_id_field->CheckRange();
	const long action_id = action_id_field->GetIntValue();
	const long unique_id = unique_id_field->GetIntValue();
	// Only a changed value is checked, so an item that already carries an old out-of-range id
	// can still get the other id changed.
	const bool action_changed = action_id != current_item->getActionID();
	const bool unique_changed = unique_id != current_item->getUniqueID();
	std::optional<std::string> error = action_changed ? TileInspector::ActionIdError(action_id) : std::nullopt;
	if (!error && unique_changed) {
		error = TileInspector::UniqueIdError(unique_id);
	}
	// The error line keeps its place in the layout, so showing it never resizes the inspector.
	// After an error the edit stays pending, so the next Enter or focus change retries it.
	id_error_label->SetLabelText(error ? wxstr(*error) : wxString());
	if (error) {
		return;
	}
	ids_edited = false;
	if (!action_changed && !unique_changed) {
		return;
	}

	Editor* editor = g_gui.GetCurrentEditor();
	std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(current_tile, *current_map);
	const int index = current_tile->getIndexOf(current_item);
	Item* new_item = new_tile->getItemAt(index);
	if (!new_item) {
		return;
	}
	new_item->setActionID(static_cast<uint16_t>(action_id));
	new_item->setUniqueID(static_cast<uint16_t>(unique_id));

	std::unique_ptr<Action> action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
	action->addChange(std::make_unique<Change>(std::move(new_tile)));
	editor->addAction(std::move(action));
}

void ItemPropertyPanel::OnCountChange(wxSpinEvent& event) {
	if (current_item && current_tile && current_map) {
		Editor* editor = g_gui.GetCurrentEditor();
		if (!editor) {
			return;
		}

		std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(current_tile, *current_map);
		int index = current_tile->getIndexOf(current_item);
		if (index != -1) {
			Item* new_item = new_tile->getItemAt(index);
			new_item->setSubtype(count_spin->GetValue());

			std::unique_ptr<Action> action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
			action->addChange(std::make_unique<Change>(std::move(new_tile)));
			editor->addAction(std::move(action));
		}
	}
}

void ItemPropertyPanel::OnSplashTypeChange(wxCommandEvent& event) {
	if (current_item && current_tile && current_map) {
		Editor* editor = g_gui.GetCurrentEditor();
		if (!editor) {
			return;
		}

		std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(current_tile, *current_map);
		int index = current_tile->getIndexOf(current_item);
		if (index != -1) {
			Item* new_item = new_tile->getItemAt(index);
			int sel = splash_type_choice->GetSelection();
			if (sel != wxNOT_FOUND) {
				int new_type = static_cast<int>(reinterpret_cast<intptr_t>(splash_type_choice->GetClientData(sel)));
				new_item->setSubtype(new_type);

				std::unique_ptr<Action> action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
				action->addChange(std::make_unique<Change>(std::move(new_tile)));
				editor->addAction(std::move(action));
				g_gui.RefreshView();
			}
		}
	}
}

void ItemPropertyPanel::OnTextChange(wxEvent& event) {
	if (current_item && current_tile && current_map) {
		if (text_ctrl->GetValue() == wxstr(current_item->getText())) {
			return;
		}

		Editor* editor = g_gui.GetCurrentEditor();
		if (!editor) {
			return;
		}

		std::unique_ptr<Tile> new_tile = TileOperations::deepCopy(current_tile, *current_map);
		int index = current_tile->getIndexOf(current_item);
		if (index != -1) {
			Item* new_item = new_tile->getItemAt(index);
			new_item->setText(nstr(text_ctrl->GetValue()));

			std::unique_ptr<Action> action = editor->actionQueue->createAction(ACTION_CHANGE_PROPERTIES);
			action->addChange(std::make_unique<Change>(std::move(new_tile)));
			editor->addAction(std::move(action));
		}
	}
	event.Skip();
}
