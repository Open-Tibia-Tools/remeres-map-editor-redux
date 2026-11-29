#include "editor/operations/map_version_changer.h"

#include "app/application.h"
#include "app/client_config/client_version_selector.h"
#include "app/managers/version_manager.h"
#include "app/settings.h"
#include "editor/action_queue.h"
#include "editor/editor.h"
#include "game/creature.h"
#include "map/tile.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"

#include <unordered_map>

struct MapConversionContext {
	struct CreatureInfo {
		std::string name;
		bool is_npc;
		Outfit outfit;
	};
	using CreatureMap = std::unordered_map<std::string, CreatureInfo>;
	CreatureMap creature_types;

	void operator()(Map& map, Tile* tile, long long done) {
		if (tile->creature) {
			CreatureMap::iterator f = creature_types.find(tile->creature->getName());
			if (f == creature_types.end()) {
				CreatureInfo info = {
					tile->creature->getName(),
					tile->creature->isNpc(),
					tile->creature->getLookType()
				};
				creature_types[tile->creature->getName()] = info;
			}
		}
	}
};

namespace {

    ClientVersion* ResolveConversionTarget(const MapVersion& new_ver, const ClientVersionID& preferred_client_id)
    {
        std::vector<rme::app::client_config::ClientVersionCandidate> candidates;
        for (const auto* cv : ClientVersion::getAll()) {
            if (!cv) {
                continue;
            }
            candidates.push_back(rme::app::client_config::ClientVersionCandidate {
                .id = cv->getName(),
                .otbMajor = cv->getOtbMajor(),
                .otbId = static_cast<uint32_t>(cv->getOtbId()),
                .visible = cv->isVisible(),
                .hasConfiguredPath = cv->hasConfiguredClientPath(),
            });
        }
        const ClientVersion* latest = ClientVersion::getLatestVersion();
        const std::string_view latestId = latest ? std::string_view(latest->getName()) : std::string_view {};
        const auto selectedId = rme::app::client_config::SelectMapConversionTargetId(
            candidates, preferred_client_id, new_ver.items_major, static_cast<uint32_t>(new_ver.client), latestId
        );
        return selectedId ? ClientVersion::get(*selectedId) : nullptr;
    }

} // namespace

bool MapVersionChanger::changeMapVersion(wxWindow* parent, Editor& editor, MapVersion new_ver, const ClientVersionID& preferred_client_id)
{
    Map& map = editor.map;
	MapVersion old_ver = map.getVersion();

	// OTBM 1-4 keep zones only in the TFS-ZONES format; a map already using it keeps it
	const bool keeps_tfs_zones = map.usesTfsTileZones() || g_settings.getBoolean(Config::TFS_TILE_ZONES);
	if (old_ver.otbm == MAP_OTBM_5 && new_ver.otbm < MAP_OTBM_5 && !map.zones.empty() && !keeps_tfs_zones) {
		int ret = DialogUtil::PopupDialog(
			parent,
			"Warning: Zone Data Loss",
			"Downgrading from OTBM 5 to an earlier OTBM version will permanently remove all Zone definitions and tile zone assignments when saving. Are you sure you want to proceed?",
			wxYES | wxNO
		);
		if (ret != wxID_YES) {
			return false;
		}
	}

    const ClientVersion* loaded = g_version.getLoadedVersion();
    const bool client_changed = (new_ver.client != old_ver.client || new_ver.items_major != old_ver.items_major)
        || (!preferred_client_id.empty() && loaded && loaded->getID() != preferred_client_id);
    if (client_changed) {
		if (g_gui.GetOpenMapCount() > 1) {
			DialogUtil::PopupDialog(parent, "Error", "You can not change editor version with multiple maps open", wxOK);
			return false;
		}
		wxString error;
		std::vector<std::string> warnings;

        // Switch version
        const bool is_downgrade = (new_ver.client < old_ver.client) || (new_ver.client == old_ver.client && new_ver.items_major < old_ver.items_major);
		if (is_downgrade) {
			int ret = DialogUtil::PopupDialog(parent, "Notice", "Converting to a previous version may have serious side-effects, are you sure you want to do this?", wxYES | wxNO);
			if (ret != wxID_YES) {
				return false;
			}
			UnnamedRenderingLock();

            editor.selection.clear();
            editor.actionQueue->clear();

            // Remember all creatures types on the map
			MapConversionContext conversion_context;
			foreach_TileOnMap(map, conversion_context);

			// Perform the conversion
			map.convert(new_ver, true);

			// Load the new version
            ClientVersion* target = ResolveConversionTarget(new_ver, preferred_client_id);
            if (!target || !g_version.LoadVersion(target->getID(), error, warnings)) {
				DialogUtil::LoadWarningsDialog(parent, "Warnings", warnings);
				if (error.empty() && !target) {
					error = "No compatible client version found for this protocol.";
				}
				DialogUtil::PopupDialog(parent, "Map Loader Error", error, wxOK);
				DialogUtil::PopupDialog(parent, "Conversion Error", "Could not convert map. The map will now be closed.", wxOK);

				return false;
			}
			DialogUtil::LoadWarningsDialog(parent, "Warnings", warnings);

			// Remove all creatures that were present are present in the new version
			std::erase_if(conversion_context.creature_types, [](const auto& pair) {
				return g_creatures[pair.first] != nullptr;
			});

			if (!conversion_context.creature_types.empty()) {
				int add = DialogUtil::PopupDialog(parent, "Unrecognized creatures", "There were creatures on the old version that are not present in this and were on the map, do you want to add them to this version as well?", wxYES | wxNO);
				if (add == wxID_YES) {
					for (const auto& [name, info] : conversion_context.creature_types) {
						g_creatures.addCreatureType(info.name, info.is_npc, info.outfit);
					}
				}
			}

			map.cleanInvalidTiles(true);
		} else {
			UnnamedRenderingLock();
            ClientVersion* target = ResolveConversionTarget(new_ver, preferred_client_id);
            if (!target || !g_version.LoadVersion(target->getID(), error, warnings)) {
				DialogUtil::LoadWarningsDialog(parent, "Warnings", warnings);
				if (error.empty() && !target) {
					error = "No compatible client version found for this protocol.";
				}
				DialogUtil::PopupDialog(parent, "Map Loader Error", error, wxOK);
				DialogUtil::PopupDialog(parent, "Conversion Error", "Could not convert map. The map will now be closed.", wxOK);

				return false;
			}
			DialogUtil::LoadWarningsDialog(parent, "Warnings", warnings);
            editor.selection.clear();
            editor.actionQueue->clear();
            map.convert(new_ver, true);
		}
	} else {
		map.convert(new_ver, true);
	}
	map.setTfsTileZones(keeps_tfs_zones);
	return true;
}
