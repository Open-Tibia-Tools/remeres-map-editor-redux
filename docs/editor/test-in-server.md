# Test in Server (offline TFS + OTClient, live map patches)

## 1. Pattern & Key Files

- `source/test_server/test_session.*` (pure): `CheckLaunch()` lists every reason a launch cannot start; `BuildSessionJson()` writes the `otlocal.session/1` file; `ServerArguments()`, `QuoteWindowsArgument()`, `FindServerRoot()`/`IsServerRoot()`, `ParseReadyRecord()`. Tests: `tests/test_test_server_session.cpp`.
- `source/test_server/live_patch.*` (pure): `DirtyTileSet` (changed tiles in patch order, or "restart needed"), the editor-link request bodies and `ParseServerReply()`. Tests: `tests/test_test_server_live_patch.cpp`.
- `source/test_server/tile_patch_writer.*`: `WriteTilePatches()` writes changed tiles with `TileSerializationOTBM::serializeTile` into OTBM trees under the server's 1 MiB request limit. Test: `tests/test_tile_patch_writer.cpp` (full editor link).
- `source/test_server/live_map_sync.*`: listens to `SpatialChangeTracker` area listeners from before the map copy is written, sends patches from a background `std::async` every 250 ms once the server is ready, and sends a failed patch again after 2 s.
- `source/test_server/test_server_launcher.*`: map copy, session, server and client processes, ready polling.
- `SpatialChangeTracker::markTileContentDirty()` / `addAreaListener()`: content changes only (the non-selection branches of `Action::commit`/`undo` and `Tile::modify`), live-editing nodes and whole-map loads. `markTileDirty()` stays a pure redraw, so selection changes are never sent. Test: `tests/test_spatial_change_tracker.cpp`.
- Menu `Map > Test in Server` (F9); settings `TEST_SERVER_CLIENT_EXECUTABLE`, `TEST_SERVER_SERVER_EXECUTABLE`, `TEST_SERVER_SERVER_DIRECTORY` in `Preferences > General > Test in server`.
- The session format, the ready record and the editor-link requests belong to the offline TFS + OTClient stack (`session/README.md` there, "Editor link").

## 2. When to Use It (Do's & Don'ts)

- Do keep every launch precondition in `CheckLaunch()` with a test: one dialog lists them all.
- Do pass every server file explicitly (`itemsOtb`, `map`, `spawns`, `houses`): a missing key makes the server fall back to its own 13.10 files.
- Don't write the copy with `EditorPersistence::saveMap()`: it points the open map at the new file and makes `~` backups. `IOMapOTBM::saveMap()` writes the in-memory map without renaming it.
- Don't drain `SpatialChangeTracker`'s chunk set for anything but rendering; register an area listener.
- Don't infer the asset version from the protocol: the session carries `ClientVersion::getVersion()`. Client files are passed only as a `.dat`/`.spr` pair, the only external format the client reads; otherwise it renders with its installed pack.

## 3. Minimal C++ Usage Snippet

```cpp
if (const auto problems = TestServer::CheckLaunch(facts); !problems.empty()) { /* show all */ }
writeTextFile(session_file, TestServer::BuildSessionJson(files).dump(2));
// tfs --offline --session=... --ready-file=... --ready-token=<nonce> --parent-pid=<editor>
// ready record with our token -> LiveMapSync(editor, httpPort, token)
//   -> editor_start_position (view centre) -> otclient --session="<file>"
```

## 4. Invariants & Pitfalls

- Flow: the editor starts the server (hidden console, working directory = datapack root), polls the ready record for its own token, then sends the start position and starts the client with `launch.manageServer = false` and the token. F9 with the client closed only restarts the client: the server keeps the map and every change.
- The server reads plain OTBM up to header version 2 (`MAP_OTBM_3`): the copy is written uncompressed (`ScopedPlainOtbm`) and OTBM 4/5 maps are refused. `items.otb` must exist in the client version's data folder.
- A patch replaces every map item of a listed position and keeps creatures; items the server cannot remove (depot lockers, house beds) stay and are not added twice; house membership, spawns, houses, towns and waypoints are not patched. A whole-map change (or more than `DirtyTileSet::MAX_TILES` tiles) asks for a restart in the status bar, and F9 then offers it.
- A tool that changes tiles without an action or `Tile::modify` must report it: exact tiles with `markTileContentDirty` (remove items on map, remove unreachable tiles) or `markMapContentChanged` for whole-map tools (borderize/randomize map, clean invalid tiles/zones, clear invalid house tiles, import). Otherwise the test server silently differs from the editor.
- A failed patch is sent again only when it did not get through (no answer, timeout); a patch the server read and partly refused (HTTP 422) is not, since the server applied every other tile.
- The tracker listener shares its `DirtyTileSet` through a `shared_ptr`: a closed map destroys the tracker first, so the sync never removes a listener from a map that is gone (`LiveMapSync::IsEditorOpen` scans the map tabs).
- One folder per map file name under the user data directory (`test-server/rme-<name>`), with the per-session SQLite database next to the session; equal names share it.
- OTClient joins its arguments with spaces and reads `--session="<path>"` only with the quotes, so they are part of the argument; Windows command lines are built with `QuoteWindowsArgument()`.
- Stopping kills the client and the server and waits, pumping events (exit notifications and Unix reaping arrive through the event loop); the destructor only kills, as it runs while the frame is torn down. The server also stops by itself when the editor exits (`--parent-pid`).
