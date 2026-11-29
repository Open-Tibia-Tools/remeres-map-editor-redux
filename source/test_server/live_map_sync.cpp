#include "app/main.h"

#include "test_server/live_map_sync.h"

#include "editor/editor.h"
#include "map/map.h"
#include "ui/gui.h"
#include "ui/map_tab.h"

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>
#include <wx/base64.h>

#include <format>

namespace {

	constexpr int SYNC_INTERVAL_MS = 250;
	constexpr int32_t START_POSITION_TIMEOUT_MS = 5000;
	// Longer than the server's own wait for its game thread (10 s), so its answer arrives.
	constexpr int32_t PATCH_TIMEOUT_MS = 15000;
	constexpr auto RETRY_DELAY = std::chrono::seconds(2);

	TestServer::ServerReply post(int http_port, const std::string& body, int32_t timeout_ms) {
		const cpr::Response response = cpr::Post(
			cpr::Url { std::format("http://127.0.0.1:{}/", http_port) },
			cpr::Header { { "Content-Type", "application/json" } },
			cpr::Body { body },
			cpr::Timeout { timeout_ms }
		);
		if (response.error) {
			TestServer::ServerReply reply;
			reply.error = "Could not reach the test server: " + response.error.message;
			reply.retry = true;
			return reply;
		}
		return TestServer::ParseServerReply(response.status_code, response.text);
	}

	void showStatus(const std::string& text) {
		g_gui.SetStatusText(wxString::FromUTF8("Test in Server: " + text));
	}

} // namespace

LiveMapSync::LiveMapSync(Editor& editor, std::string token) :
	editor(&editor),
	token(std::move(token)),
	dirty(std::make_shared<TestServer::DirtyTileSet>()),
	timer(this) {
	listener_id = editor.map.getChangeTracker().addAreaListener([dirty = dirty](const SpatialChangeTracker::DirtyArea& area) {
		if (area.whole_map) {
			dirty->addWholeMap();
		} else {
			dirty->addArea(area.start_x, area.start_y, area.end_x, area.end_y, area.z);
		}
	});
	attached = true;

	Bind(wxEVT_TIMER, &LiveMapSync::OnTimer, this, timer.GetId());
	timer.Start(SYNC_INTERVAL_MS);
}

LiveMapSync::~LiveMapSync() {
	timer.Stop();
	// No tab scan here: this runs while the main frame is torn down. A listener
	// left behind on an open map only fills the shared set nobody reads.
	if (in_flight.valid()) {
		in_flight.wait();
	}
}

void LiveMapSync::ConnectServer(int port) {
	http_port = port;
}

bool LiveMapSync::IsEditorOpen(const Editor* candidate) {
	if (!candidate) {
		return false;
	}
	for (int i = 0; i < g_gui.GetTabCount(); ++i) {
		const auto* tab = dynamic_cast<MapTab*>(g_gui.GetTab(i));
		if (tab && tab->GetEditor() == candidate) {
			return true;
		}
	}
	return false;
}

void LiveMapSync::Detach() {
	timer.Stop();
	if (!attached) {
		return;
	}
	attached = false;
	if (!editor_closed && IsEditorOpen(editor)) {
		editor->map.getChangeTracker().removeAreaListener(listener_id);
	}
}

std::string LiveMapSync::SendStartPosition(const TestServer::TilePosition& position) {
	if (http_port == 0) {
		return "the server is not ready";
	}
	const TestServer::ServerReply reply = post(http_port, TestServer::BuildStartPositionRequest(token, position).dump(), START_POSITION_TIMEOUT_MS);
	return reply.error;
}

void LiveMapSync::OnTimer(wxTimerEvent& WXUNUSED(event)) {
	if (!IsEditorOpen(editor)) {
		// The tracker went with the map; there is nothing to remove any more.
		editor_closed = true;
		attached = false;
		timer.Stop();
		showStatus("the map was closed; changes are no longer sent to the server.");
		return;
	}

	if (http_port == 0) {
		return; // still starting: changes are collected and sent once it is ready
	}

	CollectReply();
	if (in_flight.valid() || std::chrono::steady_clock::now() < retry_after) {
		return;
	}

	if (dirty->needsRestart()) {
		if (!restart_reported) {
			restart_reported = true;
			showStatus("the map changed as a whole; press F9 to restart the test with the current map.");
		}
		return;
	}

	if (queued.empty() && !dirty->empty()) {
		const std::vector<TestServer::TilePosition> positions = dirty->take();
		for (TestServer::TilePatch& patch : TestServer::WriteTilePatches(editor->map, positions)) {
			queued.push_back(std::move(patch));
		}
	}
	SendNextPatch();
}

void LiveMapSync::CollectReply() {
	if (!in_flight.valid() || in_flight.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
		return;
	}

	const TestServer::ServerReply reply = in_flight.get();
	if (!reply.ok) {
		error_shown = true;
		if (reply.retry) {
			// It did not get through: sent again with the next changes, after a
			// pause; the current state of those tiles is written then.
			for (const TestServer::TilePosition& position : in_flight_positions) {
				dirty->addArea(position.x, position.y, position.x, position.y, position.z);
			}
			retry_after = std::chrono::steady_clock::now() + RETRY_DELAY;
			showStatus("a map change did not reach the server and will be sent again: " + reply.error);
		} else {
			// The server read the patch and applied every tile it could; sending
			// the same tiles again would only rebuild them. Editing a tile sends it again.
			showStatus("the server refused part of a map change: " + reply.error);
		}
		in_flight_positions.clear();
		return;
	}

	in_flight_positions.clear();
	if (queued.empty()) {
		std::string text = std::format("{} tile(s) updated in the game.", reply.replaced + reply.cleared);
		if (reply.kept_items > 0) {
			text += std::format(" {} item(s) that cannot be removed (depot lockers, house beds) were kept.", reply.kept_items);
		}
		if (error_shown) {
			text += " The earlier error is resolved.";
			error_shown = false;
		}
		showStatus(text);
	}
}

void LiveMapSync::SendNextPatch() {
	if (queued.empty()) {
		return;
	}

	TestServer::TilePatch patch = std::move(queued.front());
	queued.pop_front();

	const wxString otbm_base64 = wxBase64Encode(patch.otbm.data(), patch.otbm.size());
	std::string body = TestServer::BuildMapPatchRequest(token, patch.positions, otbm_base64.ToStdString()).dump();
	in_flight_positions = std::move(patch.positions);

	in_flight = std::async(std::launch::async, [port = http_port, body = std::move(body)]() {
		return post(port, body, PATCH_TIMEOUT_MS);
	});
}
