#include "editor/operations/map_version_changer.h"

#include "editor/editor.h"
#include "editor/action_queue.h"
#include "ui/gui.h"
#include "ui/dialog_util.h"
#include "app/managers/version_manager.h"
#include "app/application.h"
#include "game/creature.h"
#include "map/tile.h"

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

bool MapVersionChanger::changeMapVersion(wxWindow* parent, Editor& editor, MapVersion new_ver, const ClientVersionID& preferred_client_id)
{
    Map& map = editor.map;
	MapVersion old_ver = map.getVersion();

	if (old_ver.otbm == MAP_OTBM_5 && new_ver.otbm < MAP_OTBM_5 && !map.zones.empty()) {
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
            ClientVersion* target = preferred_client_id.empty() ? nullptr : ClientVersion::get(preferred_client_id);
            if (!target) {
                target = ClientVersion::getByItemsVersion(new_ver.items_major, new_ver.client);
            }
            if (!target) {
				target = ClientVersion::getBestMatch(new_ver.client);
			}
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
            ClientVersion* target = preferred_client_id.empty() ? nullptr : ClientVersion::get(preferred_client_id);
            if (!target) {
                target = ClientVersion::getByItemsVersion(new_ver.items_major, new_ver.client);
            }
            if (!target) {
				target = ClientVersion::getBestMatch(new_ver.client);
			}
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
	return true;
}
