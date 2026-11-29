#include "app/main.h"

#include "test_server/test_server_launcher.h"

#include "app/managers/version_manager.h"
#include "app/settings.h"
#include "editor/editor.h"
#include "io/iomap_otbm.h"
#include "io/map_xml_io.h"
#include "map/map.h"
#include "test_server/live_map_sync.h"
#include "test_server/test_session.h"
#include "ui/dialog_util.h"
#include "ui/gui.h"
#include "ui/map_tab.h"
#include "util/file_system.h"

#include <nlohmann/json.hpp>
#include <wx/log.h>
#include <wx/process.h>
#include <wx/utils.h>

#include <format>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

// A child process the launcher started. wxWidgets keeps a wxProcess alive until
// the child exits, so the object owns itself: it deletes itself on termination
// and tells the launcher, unless the launcher let it go first.
class ChildProcess final : public wxProcess {
public:
	explicit ChildProcess(TestServerLauncher* owner) :
		owner(owner) { }

	void Release() {
		owner = nullptr;
	}

	void OnTerminate(int WXUNUSED(pid), int WXUNUSED(status)) override {
		if (owner) {
			owner->OnChildExited(this);
		}
		delete this;
	}

private:
	TestServerLauncher* owner;
};

namespace {

	constexpr const char* DIALOG_TITLE = "Test in Server";
	constexpr int READY_POLL_MS = 250;
	constexpr auto READY_TIMEOUT = std::chrono::minutes(3);
	constexpr int STOP_WAIT_MS = 5000;
	constexpr int STOP_POLL_MS = 100;

	std::filesystem::path toPath(const wxString& text) {
#ifdef _WIN32
		return std::filesystem::path(text.ToStdWstring());
#else
		return std::filesystem::path(text.ToStdString(wxConvUTF8));
#endif
	}

	wxString toWx(const std::filesystem::path& path) {
#ifdef _WIN32
		return wxString(path.wstring());
#else
		return wxString::FromUTF8(path.string());
#endif
	}

	std::string toUtf8(const std::filesystem::path& path) {
		const std::u8string text = path.u8string();
		return std::string(text.begin(), text.end());
	}

	bool isFile(const std::filesystem::path& path) {
		std::error_code ec;
		return !path.empty() && std::filesystem::is_regular_file(path, ec);
	}

	void showStatus(const wxString& text) {
		g_gui.SetStatusText("Test in Server: " + text);
	}

	std::string newToken() {
		std::random_device random;
		return std::format("{:08x}{:08x}{:08x}{:08x}", random(), random(), random(), random());
	}

	// The save picks gzip or plain OTBM from the map's compression setting; the
	// server only reads plain OTBM, so the copy is written uncompressed and the
	// map's own setting is put back afterwards.
	class ScopedPlainOtbm {
	public:
		explicit ScopedPlainOtbm(Map& map) :
			map(map), previous(map.getCompression()) {
			map.setCompression(OtbmCompression::None);
		}
		~ScopedPlainOtbm() {
			map.setCompression(previous);
		}
		ScopedPlainOtbm(const ScopedPlainOtbm&) = delete;
		ScopedPlainOtbm& operator=(const ScopedPlainOtbm&) = delete;

	private:
		Map& map;
		OtbmCompression previous;
	};

	// The sidecar files are written exactly where IOMapOTBM::saveMap puts them:
	// the configured name, or <map>-<suffix>.xml, resolved next to the map.
	std::filesystem::path sidecarPath(const wxFileName& map_file, const std::string& configured, std::string_view suffix) {
		const std::string name = configured.empty() ? nstr(map_file.GetName()) + std::string(suffix) : configured;
		return toPath(wxString(MapXMLIO::normalizeMapFilePaths(map_file, name).first));
	}

	bool writeTextFile(const std::filesystem::path& path, const std::string& text) {
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		if (!out) {
			return false;
		}
		out << text << '\n';
		return static_cast<bool>(out);
	}

	std::string readTextFile(const std::filesystem::path& path) {
		std::ifstream in(path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	}

	// Arguments are UTF-8. On Windows they become one command line quoted for
	// the C runtime's argv parser; elsewhere they are passed as they are.
	long startProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, const std::filesystem::path& working_dir, int flags, wxProcess* process) {
		wxExecuteEnv env;
		env.cwd = toWx(working_dir);

#ifdef _WIN32
		std::string command = TestServer::QuoteWindowsArgument(toUtf8(executable));
		for (const std::string& argument : arguments) {
			command += ' ';
			command += TestServer::QuoteWindowsArgument(argument);
		}
		return wxExecute(wxString::FromUTF8(command), wxEXEC_ASYNC | flags, process, &env);
#else
		std::vector<wxWCharBuffer> owned;
		owned.reserve(arguments.size() + 1);
		owned.emplace_back(toWx(executable).wc_str());
		for (const std::string& argument : arguments) {
			owned.emplace_back(wxString::FromUTF8(argument).wc_str());
		}
		std::vector<const wchar_t*> argv;
		for (const wxWCharBuffer& buffer : owned) {
			argv.push_back(buffer.data());
		}
		argv.push_back(nullptr);
		return wxExecute(argv.data(), wxEXEC_ASYNC | flags, process, &env);
#endif
	}

	// Kills a child the launcher owns and waits for it, pumping events: the exit
	// is reported through the event loop, and on Unix the child is only reaped
	// there. True once it is gone.
	bool stopChild(ChildProcess*& process, int& pid) {
		if (!process) {
			return true;
		}

		const int target = pid;
		{
			// A child that exited a moment ago makes wxKill log a system error dialog.
			wxLogNull no_kill_error;
			wxProcess::Kill(target, wxSIGKILL);
		}

		for (int waited = 0; waited < STOP_WAIT_MS; waited += STOP_POLL_MS) {
			wxSafeYield(nullptr, true);
			if (!process) {
				return true;
			}
			if (!wxProcess::Exists(target)) {
				break;
			}
			wxMilliSleep(STOP_POLL_MS);
		}
		if (wxProcess::Exists(target)) {
			return false;
		}

		// Gone, but the notification has not arrived yet; the process object
		// deletes itself when it does.
		process->Release();
		process = nullptr;
		pid = 0;
		return true;
	}

	// Kills without waiting: the editor is shutting down.
	void abandonChild(ChildProcess*& process, int pid) {
		if (!process) {
			return;
		}
		process->Release();
		process = nullptr;
		wxLogNull no_kill_error;
		wxProcess::Kill(pid, wxSIGKILL);
	}

	wxString joinProblems(const std::vector<std::string>& problems) {
		wxString text;
		for (const std::string& problem : problems) {
			if (!text.empty()) {
				text += "\n\n";
			}
			text += wxString::FromUTF8(problem);
		}
		return text;
	}

} // namespace

TestServerLauncher::TestServerLauncher() :
	ready_timer(this) {
	Bind(wxEVT_TIMER, &TestServerLauncher::OnReadyTimer, this, ready_timer.GetId());
}

TestServerLauncher::~TestServerLauncher() {
	ready_timer.Stop();
	sync.reset();
	abandonChild(client, client_pid);
	abandonChild(server, server_pid);
}

void TestServerLauncher::OnChildExited(const ChildProcess* process) {
	if (process == client) {
		client = nullptr;
		client_pid = 0;
		if (phase == Phase::Running) {
			showStatus("the game client was closed. The server keeps running with your changes; press F9 to start the client again.");
		}
		return;
	}

	if (process == server) {
		server = nullptr;
		server_pid = 0;
		if (sync) {
			sync->Detach();
			sync.reset();
		}
		if (phase == Phase::Starting) {
			ready_timer.Stop();
			phase = Phase::Idle;
			const auto record = TestServer::ParseReadyRecord(readTextFile(ready_file), ready_token);
			FailStart(record.status == TestServer::ReadyRecord::Status::Failed
				? wxString::FromUTF8(record.message)
				: wxString("The server stopped while it was starting up."));
			return;
		}
		phase = Phase::Idle;
		showStatus("the test server stopped.");
	}
}

void TestServerLauncher::Launch(wxWindow* launch_parent, Editor& editor) {
	if (!g_version.IsVersionLoaded()) {
		return;
	}
	parent = launch_parent;

	if (phase == Phase::Starting) {
		DialogUtil::PopupDialog(parent, DIALOG_TITLE, "The test server is still starting.", wxOK | wxICON_INFORMATION);
		return;
	}

	if (phase == Phase::Running) {
		const bool same_map = sync && !sync->EditorClosed() && sync->IsFor(&editor) && LiveMapSync::IsEditorOpen(&editor);
		if (same_map && !client) {
			if (!sync->NeedsRestart()) {
				// The server still has the map and every change since; only the client is missing.
				StartClient();
				return;
			}
			const long answer = DialogUtil::PopupDialog(
				parent, DIALOG_TITLE,
				"The map changed as a whole since the test started, so the server no longer matches it.\n"
				"Restart the test with a fresh copy of the map?\n\n"
				"No starts the game client on the server as it is.",
				wxYES_NO | wxCANCEL | wxICON_QUESTION
			);
			if (answer == wxID_NO) {
				StartClient();
				return;
			}
			if (answer != wxID_YES) {
				return;
			}
		} else {
			const wxString question = same_map
				? "A test of this map is running.\nRestart it with a fresh copy of the map?"
				: "A test of another map is running.\nStop it and test this map?";
			if (DialogUtil::PopupDialog(parent, DIALOG_TITLE, question, wxYES_NO | wxICON_QUESTION) != wxID_YES) {
				return;
			}
		}
		if (!StopSession()) {
			DialogUtil::PopupDialog(parent, DIALOG_TITLE, "The previous test did not stop. Close its game client and server and try again.", wxOK | wxICON_ERROR);
			return;
		}
	}

	StartSession(parent, editor);
}

void TestServerLauncher::StartSession(wxWindow* launch_parent, Editor& editor) {
	const ClientVersion& version = g_version.GetCurrentVersion();
	Map& map = editor.map;

	TestServer::LaunchFacts facts;
	facts.client_executable = toPath(wxstr(g_settings.getString(Config::TEST_SERVER_CLIENT_EXECUTABLE)));
	facts.client_executable_exists = isFile(facts.client_executable);
	facts.server_executable = toPath(wxstr(g_settings.getString(Config::TEST_SERVER_SERVER_EXECUTABLE)));
	if (facts.server_executable.empty() && !facts.client_executable.empty()) {
		facts.server_executable = TestServer::DefaultServerExecutable(facts.client_executable);
	}
	facts.server_executable_exists = isFile(facts.server_executable);
	facts.server_directory = toPath(wxstr(g_settings.getString(Config::TEST_SERVER_SERVER_DIRECTORY)));
	if (!facts.server_directory.empty()) {
		if (TestServer::IsServerRoot(facts.server_directory, isFile)) {
			facts.server_root = facts.server_directory;
		}
	} else if (facts.server_executable_exists) {
		facts.server_root = TestServer::FindServerRoot(facts.server_executable, isFile);
	}
	facts.client_version_name = version.getName();
	// The items.otb the editor loaded (a client may name its own), so the server reads items as the editor does.
	facts.items_otb = toPath(version.getItemsOtbPath(g_version.GetModularDataPath()).GetFullPath());
	facts.items_otb_exists = isFile(facts.items_otb);
	facts.map_otbm_version = map.getVersion().otbm;

	if (const auto problems = TestServer::CheckLaunch(facts); !problems.empty()) {
		DialogUtil::PopupDialog(launch_parent, DIALOG_TITLE, joinProblems(problems), wxOK | wxICON_WARNING);
		return;
	}

	// Map::open stores the name in the locale's encoding (ToStdString), so it is
	// decoded the same way.
	wxString map_stem = wxFileName(wxString(map.getName())).GetName();
	if (map_stem.empty()) {
		map_stem = "map";
	}
	const std::string map_stem_utf8 = map_stem.ToStdString(wxConvUTF8);
	const std::string session_id = TestServer::MakeSessionId(map_stem_utf8);

	// One folder per map file name (maps with equal names share it): the server
	// keeps its per-session database next to the session file, so characters do
	// not wander between maps.
	const std::filesystem::path session_dir = toPath(FileSystem::GetLocalDataDirectory()) / "test-server" / session_id;
	std::error_code ec;
	std::filesystem::create_directories(session_dir, ec);
	if (ec) {
		DialogUtil::PopupDialog(launch_parent, DIALOG_TITLE, "Could not create the test folder\n" + toWx(session_dir) + "\n" + wxString(ec.message()), wxOK | wxICON_ERROR);
		return;
	}

	// Same base name as the map, so the companion file names the save derives
	// from it are the ones a normal save would give.
	const wxFileName map_file(toWx(session_dir), map_stem, "otbm");

	TestServer::SessionFiles files;
	files.id = session_id;
	files.name = std::format("RME: {}", map_stem_utf8);
	const std::filesystem::path dat = toPath(version.getMetadataPath().GetFullPath());
	const std::filesystem::path spr = toPath(version.getSpritesPath().GetFullPath());
	const std::filesystem::path client_dir = toPath(version.getClientPath().GetFullPath());
	const bool is_asset_pair = TestServer::IsClientAssetPair(dat, spr) && isFile(dat) && isFile(spr);
	if (TestServer::ClientCanReadAssetFolder(version.getVersion(), is_asset_pair, isFile(client_dir / "catalog-content.json"))) {
		files.client_dir = client_dir;
		files.dat = dat;
		files.spr = spr;
	}
	files.asset_version = version.getVersion();
	files.items_otb = facts.items_otb;
	files.map = toPath(map_file.GetFullPath());
	files.spawns = sidecarPath(map_file, map.getSpawnFilename(), "-spawn.xml");
	files.houses = sidecarPath(map_file, map.getHouseFilename(), "-house.xml");
	files.ready_file = session_dir / "ready.json";
	files.ready_token = newToken();

	// Listening starts before the copy is written: whatever is edited while the
	// server loads reaches it once it is ready.
	auto new_sync = std::make_unique<LiveMapSync>(editor, files.ready_token);

	bool saved = false;
	bool cancelled = false;
	{
		ScopedPlainOtbm plain(map);
		ScopedLoadingBar bar("Writing the test map...", true, DIALOG_TITLE);
		IOMapOTBM saver(map.getVersion());
		saved = saver.saveMap(map, map_file);
		cancelled = bar.WasLoadCancelled();
	}
	if (!saved) {
		new_sync->Detach();
		if (!cancelled) {
			DialogUtil::PopupDialog(launch_parent, DIALOG_TITLE, "Could not write the test copy of the map to\n" + map_file.GetFullPath(), wxOK | wxICON_ERROR);
		}
		return;
	}

	const std::filesystem::path new_session_file = session_dir / "session.json";
	if (!writeTextFile(new_session_file, TestServer::BuildSessionJson(files).dump(2))) {
		new_sync->Detach();
		DialogUtil::PopupDialog(launch_parent, DIALOG_TITLE, "Could not write the launch session to\n" + toWx(new_session_file), wxOK | wxICON_ERROR);
		return;
	}

	// A record left by an earlier run must not be read as this one's (the token
	// guards that too).
	std::filesystem::remove(files.ready_file, ec);

	const std::vector<std::string> arguments = TestServer::ServerArguments(new_session_file, files.ready_file, files.ready_token, wxGetProcessId());

	// Registered before wxExecute: on Unix a child that exits at once can be
	// reported (and the process object deleted) before wxExecute returns.
	auto* process = new ChildProcess(this);
	server = process;
	const long pid = startProcess(facts.server_executable, arguments, *facts.server_root, wxEXEC_HIDE_CONSOLE, process);
	if (pid <= 0) {
		if (server == process) {
			// wxExecute never took the process object over.
			server = nullptr;
			delete process;
		}
		new_sync->Detach();
		DialogUtil::PopupDialog(launch_parent, DIALOG_TITLE, "Could not start the server\n" + toWx(facts.server_executable), wxOK | wxICON_ERROR);
		return;
	}
	if (!server) {
		new_sync->Detach();
		DialogUtil::PopupDialog(launch_parent, DIALOG_TITLE, "The server closed right after it started\n" + toWx(facts.server_executable), wxOK | wxICON_ERROR);
		return;
	}

	// wxProcess::Exists/Kill take the pid as int.
	server_pid = static_cast<int>(pid);
	sync = std::move(new_sync);
	session_editor = &editor;
	client_executable = facts.client_executable;
	session_file = new_session_file;
	ready_file = files.ready_file;
	ready_token = files.ready_token;
	start_time = std::chrono::steady_clock::now();
	phase = Phase::Starting;
	showStatus("the server is loading " + map_file.GetFullName() + "...");
	ready_timer.Start(READY_POLL_MS);
}

void TestServerLauncher::OnReadyTimer(wxTimerEvent& WXUNUSED(event)) {
	if (phase != Phase::Starting) {
		ready_timer.Stop();
		return;
	}

	const auto record = TestServer::ParseReadyRecord(readTextFile(ready_file), ready_token);
	switch (record.status) {
		case TestServer::ReadyRecord::Status::Ready:
			ready_timer.Stop();
			OnServerReady(record.http_port);
			return;
		case TestServer::ReadyRecord::Status::Failed:
			ready_timer.Stop();
			StopSession();
			FailStart(wxString::FromUTF8(record.message));
			return;
		case TestServer::ReadyRecord::Status::NotYet:
			break;
	}

	const auto elapsed = std::chrono::steady_clock::now() - start_time;
	if (elapsed > READY_TIMEOUT) {
		ready_timer.Stop();
		StopSession();
		FailStart("The server did not become ready in time.");
		return;
	}
	showStatus(wxstr(std::format("the server is loading the map ({}s)...", std::chrono::duration_cast<std::chrono::seconds>(elapsed).count())));
}

void TestServerLauncher::FailStart(const wxString& message) {
	phase = Phase::Idle;
	showStatus("the server did not start.");
	DialogUtil::PopupDialog(parent, DIALOG_TITLE, "The test server did not start:\n" + message, wxOK | wxICON_ERROR);
}

void TestServerLauncher::OnServerReady(int http_port) {
	if (!sync || sync->EditorClosed() || !LiveMapSync::IsEditorOpen(session_editor)) {
		StopSession();
		showStatus("the map was closed while the server was starting; the test was stopped.");
		return;
	}
	sync->ConnectServer(http_port);
	phase = Phase::Running;
	StartClient();
}

void TestServerLauncher::StartClient() {
	if (!sync) {
		return;
	}

	// The next login starts at the centre of the view of this map.
	if (MapTab* tab = g_gui.GetCurrentMapTab(); tab && tab->GetEditor() == session_editor) {
		const Position center = tab->GetScreenCenterPosition();
		const std::string error = sync->SendStartPosition(TestServer::TilePosition { .x = center.x, .y = center.y, .z = center.z });
		if (!error.empty()) {
			showStatus(wxString::FromUTF8("the start position was not set: " + error));
		}
	}

	auto* process = new ChildProcess(this);
	client = process;
	// OTClient joins its arguments with spaces and reads --session="<path>", so
	// the quotes have to reach it as part of the argument.
	const std::vector<std::string> arguments { "--session=\"" + toUtf8(session_file) + "\"" };
	const long pid = startProcess(client_executable, arguments, client_executable.parent_path(), 0, process);
	if (pid <= 0) {
		if (client == process) {
			client = nullptr;
			delete process;
		}
		DialogUtil::PopupDialog(parent, DIALOG_TITLE, "Could not start the game client\n" + toWx(client_executable), wxOK | wxICON_ERROR);
		return;
	}
	if (!client) {
		DialogUtil::PopupDialog(parent, DIALOG_TITLE, "The game client closed right after it started\n" + toWx(client_executable), wxOK | wxICON_ERROR);
		return;
	}

	client_pid = static_cast<int>(pid);
	showStatus("the game client is logging in. Map changes are sent to the server as you edit.");
}

bool TestServerLauncher::StopSession() {
	ready_timer.Stop();
	// Idle first: the exit notifications that arrive while waiting below must
	// not be taken for a failed start.
	phase = Phase::Idle;
	if (sync) {
		sync->Detach();
		sync.reset();
	}

	const bool client_stopped = stopChild(client, client_pid);
	const bool server_stopped = stopChild(server, server_pid);
	session_editor = nullptr;
	return client_stopped && server_stopped;
}
