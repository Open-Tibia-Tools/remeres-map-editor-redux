#ifndef RME_MAP_LOAD_OPTIONS_H_
#define RME_MAP_LOAD_OPTIONS_H_

#include "map/map_version_id.h"

#include <optional>
#include <string>

struct MapLoadOptions {
	std::string selected_client_id;
	bool force_client_mismatch = false;
    // OTBM format of the already open map a force-loaded map must be converted to.
    std::optional<MapVersionID> reference_otbm;

	[[nodiscard]] bool hasSelectedClient() const {
		return !selected_client_id.empty();
	}
};

#endif
