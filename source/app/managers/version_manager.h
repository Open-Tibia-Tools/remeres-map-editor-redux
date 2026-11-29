//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_VERSION_MANAGER_H_
#define RME_VERSION_MANAGER_H_

#include <optional>

#include "app/client_config/client_config_types.h"
#include "app/client_version.h"
#include "app/main.h"
#include "item_definitions/core/missing_item_report.h"

struct MaterialManifestFiles;
struct PreparedVersionLoad;

class VersionManager {
public:
	VersionManager();
	~VersionManager();

	void UnloadVersion(bool full_clear = false);
	bool LoadVersion(ClientVersionID ver, wxString& error, std::vector<std::string>& warnings, bool force = false);
	[[nodiscard]] bool CheckModularClientData(const ClientVersion& client_version, wxString& error) const;
	[[nodiscard]] bool PrepareVersionLoad(
		ClientVersionID ver, PreparedVersionLoad& prepared, wxString& error, std::vector<std::string>& warnings
	) const;
	[[nodiscard]] bool CommitPreparedVersion(PreparedVersionLoad& prepared, wxString& error, std::vector<std::string>& warnings);

	// The current version loaded (returns CLIENT_VERSION_NONE if no version is loaded)
	const ClientVersion& GetCurrentVersion() const;
	ClientVersionID GetCurrentVersionID() const;

	// If any version is loaded at all
	bool IsVersionLoaded() const {
		return !loaded_version.empty();
	}

	ClientVersion* getLoadedVersion() const {
		return loaded_version.empty() ? nullptr : ClientVersion::get(loaded_version);
	}

	// Access the missing items report from the last version load
	const MissingItemReport& getLastMissingItems() const {
		return last_missing_items;
	}

	// Check if the last loaded version uses OTB
	bool lastLoadHasOtb() const {
		return last_load_has_otb;
	}

    [[nodiscard]] const std::optional<rme::app::client_config::LoadedClientAssetSnapshot>& getLoadedAssetSnapshot() const noexcept
    {
        return loaded_asset_snapshot;
    }

    [[nodiscard]] wxString GetModularDataPath() const;
	[[nodiscard]] wxString GetModularDataPath(const ClientVersion& client_version) const;

private:
	void FailDataLoad();
	void AppendMissingItemWarnings(std::vector<std::string>& warnings) const;
	bool LoadCreatureFiles(const MaterialManifestFiles& manifest_files, wxString& error, std::vector<std::string>& warnings);
	bool LoadModularMaterials(const FileName& materials_manifest, wxString& error, std::vector<std::string>& warnings);
	void RegisterCreaturesFromOpenMaps();

	ClientVersionID loaded_version;
	MissingItemReport last_missing_items;
	bool last_load_has_otb = true;
    std::optional<rme::app::client_config::LoadedClientAssetSnapshot> loaded_asset_snapshot;
};

extern VersionManager g_version;

#endif
