#ifndef RME_TEST_SERVER_TEST_SESSION_H_
#define RME_TEST_SERVER_TEST_SESSION_H_

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

// "Test in server": the decisions behind a launch, free of wxWidgets and of the
// editor state, so they can be unit-tested. The editor gathers the facts, these
// functions decide whether a launch may go ahead, how the server is started and
// what the session file says. The session format (otlocal.session/1) and the
// ready record (otlocal.ready/1) are owned by the offline TFS + OTClient stack;
// see docs/editor/test-in-server.md.
namespace TestServer {

	inline constexpr std::string_view SESSION_SCHEMA = "otlocal.session/1";
	inline constexpr std::string_view READY_SCHEMA = "otlocal.ready/1";

	// The offline server reads OTBM headers up to version 2, which is the editor's
	// MAP_OTBM_3. Kept as a plain number so this header does not pull in the
	// client version tables.
	inline constexpr int MAX_SERVER_OTBM_VERSION = 2;

	struct LaunchFacts {
		std::filesystem::path client_executable;
		bool client_executable_exists = false;
		std::filesystem::path server_executable;
		bool server_executable_exists = false;
		// The folder the user chose for the server's datapack; empty to search above the executable.
		std::filesystem::path server_directory;
		// The datapack root: the chosen folder when it is one, or the one found above the executable.
		std::optional<std::filesystem::path> server_root;
		std::string client_version_name;
		std::filesystem::path items_otb;
		bool items_otb_exists = false;
		// MapVersionID of the open map (MAP_OTBM_1 == 0).
		int map_otbm_version = 0;
	};

	// Every reason the launch cannot go ahead, in the order the user should fix
	// them. Empty when the launch may start.
	[[nodiscard]] std::vector<std::string> CheckLaunch(const LaunchFacts& facts);

	// The server used when none is configured: the layout of a deployed client,
	// <client folder>/tfs_server/tfs(.exe).
	[[nodiscard]] std::filesystem::path DefaultServerExecutable(const std::filesystem::path& client_executable);

	using FileExists = std::function<bool(const std::filesystem::path&)>;

	// The server resolves data/, config.lua and key.pem against its working
	// directory: a folder with config.lua, config.lua.dist or data/XML/vocations.xml.
	[[nodiscard]] bool IsServerRoot(const std::filesystem::path& dir, const FileExists& file_exists);

	// A build leaves the executable two levels below the datapack. Walks up at
	// most five folders, like the client's own launcher.
	[[nodiscard]] std::optional<std::filesystem::path> FindServerRoot(const std::filesystem::path& server_executable, const FileExists& file_exists);

	// A session id is also a file name (the per-session database is <id>.sqlite),
	// so only [A-Za-z0-9_-] survive. Never empty.
	[[nodiscard]] std::string MakeSessionId(std::string_view map_name);

	// The client reads external assets only as a .dat + .spr (or .cwm) pair; for
	// anything else (13.x appearances) it renders with its installed pack for the
	// asset version, so no client paths are passed.
	[[nodiscard]] bool IsClientAssetPair(const std::filesystem::path& dat, const std::filesystem::path& spr);

	// From this asset version on the client loads its things from the asset
	// catalog (catalog-content.json) of the folder it is given, never from the
	// dat/spr pair in it.
	inline constexpr int FIRST_CATALOG_ASSET_VERSION = 1281;

	// Whether the client is given the editor's client folder: only when it can
	// read it, that is a dat/spr pair below FIRST_CATALOG_ASSET_VERSION, or a folder
	// with the asset catalog from it on. Otherwise it renders with its installed pack.
	[[nodiscard]] bool ClientCanReadAssetFolder(int asset_version, bool is_asset_pair, bool has_asset_catalog);

	struct SessionFiles {
		std::string id;
		std::string name;

		// Empty when the client should use its installed pack.
		std::filesystem::path client_dir;
		std::filesystem::path dat;
		std::filesystem::path spr;
		uint32_t asset_version = 0;

		std::filesystem::path items_otb;
		std::filesystem::path map;
		std::filesystem::path spawns;
		std::filesystem::path houses;

		// The editor starts the server itself; the client waits for this record.
		std::filesystem::path ready_file;
		std::string ready_token;
	};

	// The session both programs read: the server its files (--session), the
	// client its assets and the ready record of the server the editor started.
	[[nodiscard]] nlohmann::json BuildSessionJson(const SessionFiles& files);

	[[nodiscard]] std::vector<std::string> ServerArguments(
		const std::filesystem::path& session_file,
		const std::filesystem::path& ready_file,
		std::string_view ready_token,
		long parent_pid
	);

	// One argument for a Windows command line, quoted so the C runtime's argv
	// parser gives it back unchanged.
	[[nodiscard]] std::string QuoteWindowsArgument(std::string_view argument);

	struct ReadyRecord {
		enum class Status {
			NotYet,
			Ready,
			Failed,
		};
		Status status = Status::NotYet;
		int http_port = 0;
		std::string message;
	};

	// A record that is missing, half written, for another schema or for another
	// launch (token) is NotYet: a stale file must never pass for this server.
	[[nodiscard]] ReadyRecord ParseReadyRecord(std::string_view text, std::string_view expected_token);

} // namespace TestServer

#endif // RME_TEST_SERVER_TEST_SESSION_H_
