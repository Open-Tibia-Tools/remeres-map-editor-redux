#include "ui/map/map_properties_window.h"

#include "app/client_config/client_version_selector.h"
#include "app/managers/version_manager.h"
#include "editor/editor.h"
#include "editor/operations/map_version_changer.h"
#include "map/map.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"
#include "ui/map_tab.h"
#include "util/image_manager.h"

namespace {
	MapVersionID indexToMapVersion(int selection) noexcept {
		switch (selection) {
			case 0: return MAP_OTBM_1;
			case 1: return MAP_OTBM_2;
			case 2: return MAP_OTBM_3;
			case 3: return MAP_OTBM_4;
			case 4: return MAP_OTBM_5;
			default: return MAP_OTBM_UNKNOWN;
		}
	}

	int mapVersionToIndex(MapVersionID ver) noexcept {
		switch (ver) {
			case MAP_OTBM_1: return 0;
			case MAP_OTBM_2: return 1;
			case MAP_OTBM_3: return 2;
			case MAP_OTBM_4: return 3;
			case MAP_OTBM_5: return 4;
			default: return 0;
		}
	}
}

MapPropertiesWindow::MapPropertiesWindow(wxWindow* parent, MapTab* view, Editor& editor) :
	wxDialog(parent, wxID_ANY, "Map Properties", wxDefaultPosition, parent->FromDIP(wxSize(300, 200)), wxRESIZE_BORDER | wxCAPTION),
	view(view),
	editor(editor) {
	// Setup data variabels
	Map& map = editor.map;

	wxSizer* topsizer = new wxBoxSizer(wxVERTICAL);

	wxFlexGridSizer* grid_sizer = new wxFlexGridSizer(2, 10, 10);
	grid_sizer->AddGrowableCol(1);

	// Description
	grid_sizer->Add(new wxStaticText(this, wxID_ANY, "Map Description"));
	description_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getMapDescription()), wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE);
	description_ctrl->SetToolTip("Enter a description for the map");
	grid_sizer->Add(description_ctrl, wxSizerFlags(1).Expand());

	// Map version
	grid_sizer->Add(new wxStaticText(this, wxID_ANY, "Map Version"));
	version_choice = new wxChoice(this, MAP_PROPERTIES_VERSION);
	version_choice->SetToolTip("Select the OTBM version (Determines feature support)");
	version_choice->Append("OTBM 1");
	version_choice->Append("OTBM 2");
	version_choice->Append("OTBM 3 (Standard TFS)");
	version_choice->Append("OTBM 4 (Canary)");
	version_choice->Append("OTBM 5 (CrystalServer)");

	version_choice->SetSelection(mapVersionToIndex(map.getVersion().otbm));

	grid_sizer->Add(version_choice, wxSizerFlags(1).Expand());

	// Version
	grid_sizer->Add(new wxStaticText(this, wxID_ANY, "Client Version"));
	protocol_choice = new wxChoice(this, wxID_ANY);
	protocol_choice->SetToolTip("Select the target client version");

    grid_sizer->Add(protocol_choice, wxSizerFlags(1).Expand());

	// Compression
	grid_sizer->Add(new wxStaticText(this, wxID_ANY, "Map Compression"));
	compression_choice = new wxChoice(this, wxID_ANY);
	compression_choice->SetToolTip("Select the map storage compression format");
	compression_choice->Append("None (Standard / The Forgotten Server)");
	compression_choice->Append("GZIP (Crystal Server)");
	compression_choice->SetSelection(map.getCompression() == OtbmCompression::Gzip ? 1 : 0);
	grid_sizer->Add(compression_choice, wxSizerFlags(1).Expand());

	// Dimensions
	grid_sizer->Add(new wxStaticText(this, wxID_ANY, "Map Dimensions"));
	{
		wxSizer* subsizer = new wxBoxSizer(wxHORIZONTAL);
		subsizer->Add(
			width_spin = new wxSpinCtrl(this, wxID_ANY, wxstr(i2s(map.getWidth())), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 256, MAP_MAX_WIDTH), wxSizerFlags(1).Expand()
		);
		width_spin->SetToolTip("Map width in tiles");
		subsizer->Add(
			height_spin = new wxSpinCtrl(this, wxID_ANY, wxstr(i2s(map.getHeight())), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 256, MAP_MAX_HEIGHT), wxSizerFlags(1).Expand()
		);
		height_spin->SetToolTip("Map height in tiles");
		grid_sizer->Add(subsizer, wxSizerFlags(1).Expand());
	}

	// External files
	grid_sizer->Add(
		new wxStaticText(this, wxID_ANY, "External Housefile")
	);

	grid_sizer->Add(house_filename_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getHouseFilename())), wxSizerFlags(1).Expand());
	house_filename_ctrl->SetToolTip("External house XML file (leave empty for internal)");

	grid_sizer->Add(
		spawn_label = new wxStaticText(this, wxID_ANY, "External Spawnfile")
	);

	grid_sizer->Add(spawn_filename_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getSpawnFilename())), wxSizerFlags(1).Expand());
	spawn_filename_ctrl->SetToolTip("External spawn XML file for all creatures (standard TFS / classic OTBM)");

	grid_sizer->Add(
		monster_label = new wxStaticText(this, wxID_ANY, "External Monster Spawnfile")
	);

	grid_sizer->Add(monster_filename_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getMonsterFilename())), wxSizerFlags(1).Expand());
	monster_filename_ctrl->SetToolTip("External monster spawn XML file (OTBM 5 / partitioned spawn format)");

	grid_sizer->Add(
		npc_label = new wxStaticText(this, wxID_ANY, "External NPC Spawnfile")
	);

	grid_sizer->Add(npc_filename_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getNpcFilename())), wxSizerFlags(1).Expand());
	npc_filename_ctrl->SetToolTip("External NPC spawn XML file (OTBM 5 / partitioned spawn format)");

	grid_sizer->Add(
		new wxStaticText(this, wxID_ANY, "External Waypointfile")
	);

	grid_sizer->Add(waypoint_filename_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getWaypointFilename())), wxSizerFlags(1).Expand());
	waypoint_filename_ctrl->SetToolTip("External waypoint XML file (leave empty for internal)");

	grid_sizer->Add(
		zone_label = new wxStaticText(this, wxID_ANY, "External Zonefile")
	);

	grid_sizer->Add(zone_filename_ctrl = new wxTextCtrl(this, wxID_ANY, wxstr(map.getZoneFilename())), wxSizerFlags(1).Expand());
	zone_filename_ctrl->SetToolTip("External zone XML file, OTBM 5 maps (Canary / Crystal Server) only");

	topsizer->Add(grid_sizer, wxSizerFlags(1).Expand().Border(wxALL, 20));

	wxSizer* subsizer = new wxBoxSizer(wxHORIZONTAL);
	wxButton* okBtn = new wxButton(this, wxID_OK, "OK");
	okBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_CHECK));
	okBtn->SetToolTip("Confirm changes");
	subsizer->Add(okBtn, wxSizerFlags(1).Center());

	wxButton* cancelBtn = new wxButton(this, wxID_CANCEL, "Cancel");
	cancelBtn->SetBitmap(IMAGE_MANAGER.GetBitmapBundle(ICON_XMARK));
	cancelBtn->SetToolTip("Discard changes");
	subsizer->Add(cancelBtn, wxSizerFlags(1).Center());
	topsizer->Add(subsizer, wxSizerFlags(0).Center().Border(wxLEFT | wxRIGHT | wxBOTTOM, 20));

	SetSizerAndFit(topsizer);
    Centre(wxBOTH);

    const ClientVersion* loaded = g_version.IsVersionLoaded() ? &g_version.GetCurrentVersion() : nullptr;
    std::vector<rme::app::client_config::ClientVersionCandidate> savedCandidates;
    for (const auto* cv : ClientVersion::getAll()) {
        if (!cv) {
            continue;
        }
        savedCandidates.push_back(rme::app::client_config::ClientVersionCandidate {
            .id = cv->getName(),
            .otbMajor = cv->getOtbMajor(),
            .otbId = static_cast<uint32_t>(cv->getOtbId()),
            .visible = cv->isVisible(),
            .hasConfiguredPath = cv->hasConfiguredClientPath(),
        });
    }
    std::optional<rme::app::client_config::ClientVersionCandidate> loadedCandidate;
    if (loaded) {
        loadedCandidate = rme::app::client_config::ClientVersionCandidate {
            .id = loaded->getName(),
            .otbMajor = loaded->getOtbMajor(),
            .otbId = static_cast<uint32_t>(loaded->getOtbId()),
            .visible = loaded->isVisible(),
            .hasConfiguredPath = loaded->hasConfiguredClientPath(),
        };
    }
    const ClientVersion* latest = ClientVersion::getLatestVersion();
    const auto initialId = rme::app::client_config::SelectInitialMapPropertyVersionId(
        savedCandidates, loadedCandidate, map.getVersion().items_major, static_cast<uint32_t>(map.getVersion().client),
        latest ? std::string_view(latest->getName()) : std::string_view {}
    );
    ClientVersion* current_version = initialId ? ClientVersion::get(*initialId) : nullptr;
    if (!current_version && loaded) {
        current_version = ClientVersion::get(loaded->getName());
    }

    UpdateProtocolList(current_version ? std::string_view(current_version->getName()) : std::string_view {});
    UpdateSpawnControls();

    if (current_version) {
		protocol_choice->SetStringSelection(wxstr(current_version->getName()));
	}

	version_choice->Bind(wxEVT_CHOICE, &MapPropertiesWindow::OnChangeVersion, this);
	okBtn->Bind(wxEVT_BUTTON, &MapPropertiesWindow::OnClickOK, this);
	cancelBtn->Bind(wxEVT_BUTTON, &MapPropertiesWindow::OnClickCancel, this);

	SetIcons(IMAGE_MANAGER.GetIconBundle(ICON_GEAR));
}

void MapPropertiesWindow::UpdateProtocolList(std::string_view required_client_id)
{
    wxString client = protocol_choice->GetStringSelection();

	protocol_choice->Clear();

	ClientVersionList protocols;
	if (g_settings.getInteger(Config::USE_OTBM_4_FOR_ALL_MAPS)) {
		protocols = ClientVersion::getAllVisible();
	} else {
		MapVersionID map_version = indexToMapVersion(version_choice->GetSelection());
		if (map_version == MAP_OTBM_UNKNOWN) {
			map_version = MAP_OTBM_1;
		}

		if (map_version == MAP_OTBM_5) {
			protocols = ClientVersion::getAllVisible();
		} else if (map_version >= MAP_OTBM_4) {
			protocols = ClientVersion::getAllForOTBMVersion(MAP_OTBM_3);
			for (auto* c : ClientVersion::getAllForOTBMVersion(MAP_OTBM_4)) {
				if (std::find(protocols.begin(), protocols.end(), c) == protocols.end()) {
					protocols.push_back(c);
				}
			}
		} else {
			protocols = ClientVersion::getAllForOTBMVersion(map_version);
		}
	}

    auto retainProfile = [&protocols](const std::string& id) {
        if (id.empty()) {
            return;
        }
        if (ClientVersion* cur = ClientVersion::get(id)) {
            if (std::find(protocols.begin(), protocols.end(), cur) == protocols.end()) {
				protocols.push_back(cur);
			}
        }
    };

    if (!required_client_id.empty()) {
        retainProfile(std::string(required_client_id));
    }
    if (!client.empty()) {
        retainProfile(nstr(client));
    }

    for (ClientVersionList::const_iterator p = protocols.begin(); p != protocols.end(); ++p) {
		protocol_choice->Append(wxstr((*p)->getName()));
	}
	protocol_choice->SetSelection(0);
	if (!client.empty()) {
		protocol_choice->SetStringSelection(client);
	}
}

void MapPropertiesWindow::UpdateSpawnControls() {
	MapVersionID map_version = indexToMapVersion(version_choice->GetSelection());
	const bool isOtbm5 = (map_version == MAP_OTBM_5);

	wxFileName fn = wxstr(editor.map.getFilename().empty() ? editor.map.getName() : editor.map.getFilename());
	wxString base_name = fn.GetName();
	if (base_name.empty()) {
		base_name = "untitled";
	}

	if (isOtbm5) {
		if (monster_filename_ctrl->GetValue().Trim().empty()) {
			monster_filename_ctrl->SetValue(base_name + "-monster.xml");
		}
		if (npc_filename_ctrl->GetValue().Trim().empty()) {
			npc_filename_ctrl->SetValue(base_name + "-npc.xml");
		}
		if (zone_filename_ctrl->GetValue().Trim().empty()) {
			zone_filename_ctrl->SetValue(base_name + "-zones.xml");
		}
	} else {
		if (spawn_filename_ctrl->GetValue().Trim().empty()) {
			spawn_filename_ctrl->SetValue(base_name + "-spawn.xml");
		}
	}

	spawn_label->Show(!isOtbm5);
	spawn_filename_ctrl->Show(!isOtbm5);

	monster_label->Show(isOtbm5);
	monster_filename_ctrl->Show(isOtbm5);

	npc_label->Show(isOtbm5);
	npc_filename_ctrl->Show(isOtbm5);

	zone_label->Show(isOtbm5);
	zone_filename_ctrl->Show(isOtbm5);

	Layout();
	Fit();
}

void MapPropertiesWindow::OnChangeVersion(wxCommandEvent&) {
	UpdateProtocolList();
	UpdateSpawnControls();
}

void MapPropertiesWindow::OnClickOK(wxCommandEvent& WXUNUSED(event)) {
	Map& map = editor.map;

	MapVersion old_ver = map.getVersion();
	MapVersion new_ver;

	ClientVersion* selected_client = ClientVersion::get(nstr(protocol_choice->GetStringSelection()));
    const ClientVersionID selected_client_id = selected_client ? selected_client->getID() : ClientVersionID {};
    if (selected_client) {
		new_ver.client = selected_client->getProtocolID();
		new_ver.items_major = selected_client->getOTBVersion().format_version;
	} else {
		new_ver.client = old_ver.client;
		new_ver.items_major = old_ver.items_major;
	}
	new_ver.otbm = indexToMapVersion(version_choice->GetSelection());
	if (new_ver.otbm == MAP_OTBM_UNKNOWN) {
		new_ver.otbm = MAP_OTBM_1;
	}

    if (!MapVersionChanger::changeMapVersion(this, editor, new_ver, selected_client_id)) {
        return;
    }

    wxFileName fn = wxstr(map.getFilename().empty() ? map.getName() : map.getFilename());
	std::string base_name = nstr(fn.GetName());
	if (base_name.empty()) {
		base_name = "untitled";
	}

	std::string house_fn = nstr(house_filename_ctrl->GetValue());
	std::string spawn_fn = nstr(spawn_filename_ctrl->GetValue());
	std::string monster_fn = nstr(monster_filename_ctrl->GetValue());
	std::string npc_fn = nstr(npc_filename_ctrl->GetValue());
	std::string zone_fn = nstr(zone_filename_ctrl->GetValue());

	if (house_fn.empty()) {
		house_fn = base_name + "-house.xml";
	}
	if (new_ver.otbm == MAP_OTBM_5) {
		if (monster_fn.empty()) {
			monster_fn = base_name + "-monster.xml";
		}
		if (npc_fn.empty()) {
			npc_fn = base_name + "-npc.xml";
		}
		if (zone_fn.empty()) {
			zone_fn = base_name + "-zones.xml";
		}
	} else {
		if (spawn_fn.empty()) {
			spawn_fn = base_name + "-spawn.xml";
		}
	}

	map.setMapDescription(nstr(description_ctrl->GetValue()));
	map.setHouseFilename(house_fn);
	map.setSpawnFilename(spawn_fn);
	map.setMonsterFilename(monster_fn);
	map.setNpcFilename(npc_fn);
	map.setWaypointFilename(nstr(waypoint_filename_ctrl->GetValue()));
	map.setZoneFilename(zone_fn);

	const auto new_compression = (compression_choice->GetSelection() == 1) ? OtbmCompression::Gzip : OtbmCompression::None;
	if (new_compression != map.getCompression()) {
		map.setCompression(new_compression);
		map.doChange();
	}

	// Only resize if we have to
	int new_map_width = width_spin->GetValue();
	int new_map_height = height_spin->GetValue();
	if (new_map_width != map.getWidth() || new_map_height != map.getHeight()) {
		map.setWidth(new_map_width);
		map.setHeight(new_map_height);
		g_gui.FitViewToMap(view);
	}
	g_gui.RefreshPalettes();

	EndModal(1);
}

void MapPropertiesWindow::OnClickCancel(wxCommandEvent& WXUNUSED(event)) {
	// Just close this window
	EndModal(1);
}

MapPropertiesWindow::~MapPropertiesWindow() = default;
