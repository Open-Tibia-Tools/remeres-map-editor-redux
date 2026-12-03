#ifndef RME_EDITOR_FACTORY_H
#define RME_EDITOR_FACTORY_H
#include "app/client_version.h"
#include "app/main.h"
#include "editor/persistence/map_load_options.h"
#include <memory>
#include <string_view>

class Editor;
class CopyBuffer;
class LiveClient;

class EditorFactory {
public:
	// Creates a new empty map with `selectedClientId` when it names a saved profile, else with the default profile
	static std::unique_ptr<Editor> CreateEmpty(CopyBuffer& copybuffer, std::string_view selectedClientId = {});

	// Loads a map from file, handles version checking/switching
	static std::unique_ptr<Editor> LoadFromFile(CopyBuffer& copybuffer, const FileName& fn, const MapLoadOptions& load_options = {});

	// Joins a live session
	static std::unique_ptr<Editor> JoinLive(CopyBuffer& copybuffer, std::unique_ptr<LiveClient> client);

private:
	// Helper to ensure the correct version is loaded in g_gui
	static bool EnsureVersion(ClientVersionID version);
};

#endif
