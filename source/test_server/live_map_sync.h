#ifndef RME_TEST_SERVER_LIVE_MAP_SYNC_H_
#define RME_TEST_SERVER_LIVE_MAP_SYNC_H_

#include "test_server/live_patch.h"
#include "test_server/tile_patch_writer.h"

#include <wx/timer.h>

#include <chrono>
#include <deque>
#include <future>
#include <memory>
#include <string>
#include <vector>

class Editor;

// Keeps a running test server in step with the editor: every tile whose content
// changes (the map change tracker's area listeners) is sent to the server as a
// live map patch, in the background, a few times a second. Created before the
// map copy is written, so nothing edited while the server starts is lost; it
// sends once ConnectServer() is called. Owned by TestServerLauncher.
class LiveMapSync : public wxEvtHandler {
public:
	LiveMapSync(Editor& editor, std::string token);
	~LiveMapSync() override;

	LiveMapSync(const LiveMapSync&) = delete;
	LiveMapSync& operator=(const LiveMapSync&) = delete;

	// The server is ready on this HTTP port: start sending.
	void ConnectServer(int port);

	[[nodiscard]] bool IsFor(const Editor* other) const {
		return editor == other;
	}
	// Set once the map tab was found closed: the editor is gone, and a new one
	// at the same address is not this map.
	[[nodiscard]] bool EditorClosed() const {
		return editor_closed;
	}
	// The map changed as a whole (or too much at once) to be patched.
	[[nodiscard]] bool NeedsRestart() const {
		return dirty->needsRestart();
	}

	// Whether a map tab still shows this editor; a closed map's editor is gone.
	[[nodiscard]] static bool IsEditorOpen(const Editor* candidate);

	// Where the next login appears. Waits for the server's answer (a local
	// request); returns the error, if any.
	[[nodiscard]] std::string SendStartPosition(const TestServer::TilePosition& position);

	// Stops sending and removes the tracker listener while the editor is still
	// running (a test ends or restarts). The destructor alone does not touch the
	// map, because it also runs while the main frame is torn down.
	void Detach();

private:
	void OnTimer(wxTimerEvent& event);
	void CollectReply();
	void SendNextPatch();

	Editor* editor;
	std::string token;
	int http_port = 0;

	// Shared with the tracker listener: if the map is closed first, the tracker
	// (and the listener with it) is gone and must not be touched; if this object
	// goes first while the map stays open, the listener is removed. Either way the
	// set outlives whoever still writes to it.
	std::shared_ptr<TestServer::DirtyTileSet> dirty;
	uint32_t listener_id = 0;
	bool attached = false;
	bool editor_closed = false;

	std::deque<TestServer::TilePatch> queued;
	std::future<TestServer::ServerReply> in_flight;
	// What the request in flight carries, to be sent again if it fails.
	std::vector<TestServer::TilePosition> in_flight_positions;
	std::chrono::steady_clock::time_point retry_after;
	bool error_shown = false;
	bool restart_reported = false;
	wxTimer timer;
};

#endif // RME_TEST_SERVER_LIVE_MAP_SYNC_H_
