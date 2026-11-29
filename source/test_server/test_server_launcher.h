#ifndef RME_TEST_SERVER_TEST_SERVER_LAUNCHER_H_
#define RME_TEST_SERVER_TEST_SERVER_LAUNCHER_H_

#include <wx/event.h>
#include <wx/timer.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>

class Editor;
class wxWindow;
class ChildProcess;
class LiveMapSync;

// Map > Test in Server: writes a copy of the open map (unsaved changes included)
// and a launch session next to it, starts the offline server on them and waits
// for its ready record, then starts the game client, which logs in at the
// centre of the map view. While the test runs, LiveMapSync sends every map
// change to the server. Pressing it again with the client closed only starts
// the client. See docs/editor/test-in-server.md.
class TestServerLauncher : public wxEvtHandler {
public:
	TestServerLauncher();
	// Kills the client and the server; the server also stops on its own once the
	// editor is gone (--parent-pid).
	~TestServerLauncher() override;

	TestServerLauncher(const TestServerLauncher&) = delete;
	TestServerLauncher& operator=(const TestServerLauncher&) = delete;

	void Launch(wxWindow* parent, Editor& editor);

private:
	friend class ChildProcess;
	void OnChildExited(const ChildProcess* process);

	enum class Phase {
		Idle,
		Starting,
		Running,
	};

	void StartSession(wxWindow* parent, Editor& editor);
	void OnReadyTimer(wxTimerEvent& event);
	void OnServerReady(int http_port);
	void FailStart(const wxString& message);
	void StartClient();
	// Stops the client, the server and the sync; true once both processes are gone.
	bool StopSession();

	Phase phase = Phase::Idle;
	wxWindow* parent = nullptr;
	Editor* session_editor = nullptr;

	// Self-deleting wxProcess objects; cleared when they exit or are let go.
	ChildProcess* server = nullptr;
	int server_pid = 0;
	ChildProcess* client = nullptr;
	int client_pid = 0;

	std::unique_ptr<LiveMapSync> sync;

	std::filesystem::path client_executable;
	std::filesystem::path session_file;
	std::filesystem::path ready_file;
	std::string ready_token;
	std::chrono::steady_clock::time_point start_time;
	wxTimer ready_timer;
};

#endif // RME_TEST_SERVER_TEST_SERVER_LAUNCHER_H_
