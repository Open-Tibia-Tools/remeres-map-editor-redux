# New Map Client & OTBM Version Selection

## 1. Pattern & Key Files
- Decide (pure, `wx`-free): `source/app/client_config/client_version_selector.h` — `SelectNewMapClientId(saved, selected, default)` and `SelectNewestMapVersion<MapVersion>(supported)`.
- Apply: `ClientVersion::getForNewMap` (saved profiles → candidates → profile) and `ClientVersion::getPrefferedMapVersionID` (newest supported OTBM, else `MAP_OTBM_UNKNOWN`) in `source/app/client_version.cpp`.
- Event path: `WelcomeDialog::OnNewMap` puts the selected client id in the `WELCOME_DIALOG_ACTION` event string → `WelcomeManager::OnWelcomeDialogAction` → `GUI::NewMap` → `EditorManager::NewMap` → `EditorFactory::CreateEmpty`.
- Tests: `tests/test_client_version_selector.cpp`.

## 2. When to Use It
Do:
- Create empty maps through `EditorFactory::CreateEmpty(copybuffer, selectedClientId)`; pass the id the user picked, or nothing to keep the default profile (File > New, toolbar, startup).
- Ask a profile for its new-map OTBM version with `getPrefferedMapVersionID()`; it derives the value from `map_versions_supported`.
Don't:
- Don't read `ClientVersion::getLatestVersion()` directly for a new map; it ignores the user's selection.
- Don't capture `WelcomeDialog` pointers in the action handler: `NewMap` destroys the dialog first, so the id travels by value in the event.

## 3. Minimal Usage
```cpp
const ClientVersion* latest = ClientVersion::getLatestVersion();
const std::string defaultId = latest ? latest->getID() : std::string {};
const auto id = SelectNewMapClientId(saved, "8.60", defaultId);
// id == "8.60" when that profile is saved, else the default, else nullopt
if (ClientVersion* chosen = ClientVersion::getForNewMap("8.60")) {
	const MapVersionID otbm = SelectNewestMapVersion<MapVersionID>(chosen->getMapVersionsSupported())
		.value_or(MAP_OTBM_UNKNOWN);
}
```

## 4. Invariants & Pitfalls
- A saved user selection takes precedence; otherwise the default saved profile; `nullopt` when neither names a saved profile (the caller then tries `Config::DEFAULT_CLIENT_VERSION`).
- An empty supported-version list yields `nullopt`; `getPrefferedMapVersionID` keeps `MAP_OTBM_UNKNOWN` as its existing contract for that case.
- "Newest" is the maximum by numeric `MapVersionID` order (`MAP_OTBM_1 = 0` … `MAP_OTBM_5 = 4`).
- `JoinLive` and the Client Mismatch dialog read the same getter, so they also see the newest supported version.
