#include "test_server/test_session.h"

#include <algorithm>
#include <array>
#include <format>

#include <nlohmann/json.hpp>

namespace TestServer {

	namespace {

		// Session files are read by Lua and by the server's JSON parser: UTF-8 with
		// forward slashes on every platform.
		std::string toSessionPath(const std::filesystem::path& path) {
			const std::u8string text = path.generic_u8string();
			return std::string(text.begin(), text.end());
		}

		std::string toArgumentPath(const std::filesystem::path& path) {
			const std::u8string text = path.u8string();
			return std::string(text.begin(), text.end());
		}

		std::string displayPath(const std::filesystem::path& path) {
			return toArgumentPath(path);
		}

		bool isSessionIdChar(char c) {
			return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
		}

		std::string lowerExtension(const std::filesystem::path& path) {
			std::string extension = toArgumentPath(path.extension());
			for (char& c : extension) {
				if (c >= 'A' && c <= 'Z') {
					c = static_cast<char>(c - 'A' + 'a');
				}
			}
			return extension;
		}

	} // namespace

	std::vector<std::string> CheckLaunch(const LaunchFacts& facts) {
		std::vector<std::string> problems;

		if (facts.client_executable.empty()) {
			problems.emplace_back("No game client is set. Choose the OTClient executable in Preferences > General > Test in server.");
		} else if (!facts.client_executable_exists) {
			problems.push_back(std::format("The game client was not found: {}", displayPath(facts.client_executable)));
		}

		if (facts.server_executable.empty()) {
			// Without a client there is no default server either; the client problem above says what to do.
			if (!facts.client_executable.empty()) {
				problems.emplace_back("No server is set. Choose the TFS executable in Preferences > General > Test in server.");
			}
		} else if (!facts.server_executable_exists) {
			problems.push_back(std::format(
				"The server executable was not found: {}\nChoose it in Preferences > General > Test in server.",
				displayPath(facts.server_executable)
			));
		} else if (!facts.server_root) {
			problems.push_back(facts.server_directory.empty()
				? std::format(
					"The server's datapack (config.lua and data/) was not found above {}.\nChoose the server folder in Preferences > General > Test in server.",
					displayPath(facts.server_executable)
				)
				: std::format("The server folder has no config.lua or data/: {}", displayPath(facts.server_directory)));
		}

		if (!facts.items_otb_exists) {
			problems.push_back(std::format(
				"Client version {} has no items.otb, which the server needs to load the map.\nMissing file: {}",
				facts.client_version_name, displayPath(facts.items_otb)
			));
		}

		if (facts.map_otbm_version > MAX_SERVER_OTBM_VERSION) {
			problems.push_back(std::format(
				"The map is saved as OTBM {}; the test server reads OTBM {} at most.\nChange the map version in Map > Properties to test it.",
				facts.map_otbm_version + 1, MAX_SERVER_OTBM_VERSION + 1
			));
		}

		return problems;
	}

	std::filesystem::path DefaultServerExecutable(const std::filesystem::path& client_executable) {
#ifdef _WIN32
		constexpr std::string_view server_name = "tfs.exe";
#else
		constexpr std::string_view server_name = "tfs";
#endif
		return client_executable.parent_path() / "tfs_server" / server_name;
	}

	bool IsServerRoot(const std::filesystem::path& dir, const FileExists& file_exists) {
		static constexpr std::array<std::string_view, 3> markers = { "config.lua", "config.lua.dist", "data/XML/vocations.xml" };
		return std::ranges::any_of(markers, [&](std::string_view marker) {
			return file_exists(dir / std::filesystem::path(marker));
		});
	}

	std::optional<std::filesystem::path> FindServerRoot(const std::filesystem::path& server_executable, const FileExists& file_exists) {
		std::filesystem::path dir = server_executable.parent_path();
		for (int level = 0; level < 5 && !dir.empty(); ++level) {
			if (IsServerRoot(dir, file_exists)) {
				return dir;
			}
			const std::filesystem::path parent = dir.parent_path();
			if (parent == dir) {
				break;
			}
			dir = parent;
		}
		return std::nullopt;
	}

	std::string MakeSessionId(std::string_view map_name) {
		std::string id;
		id.reserve(map_name.size());
		for (const char c : map_name) {
			id.push_back(isSessionIdChar(c) ? c : '_');
		}
		if (id.empty()) {
			id = "map";
		}
		return "rme-" + id;
	}

	bool IsClientAssetPair(const std::filesystem::path& dat, const std::filesystem::path& spr) {
		if (dat.empty() || spr.empty()) {
			return false;
		}
		const std::string spr_extension = lowerExtension(spr);
		return lowerExtension(dat) == ".dat" && (spr_extension == ".spr" || spr_extension == ".cwm");
	}

	bool ClientCanReadAssetFolder(int asset_version, bool is_asset_pair, bool has_asset_catalog) {
		if (!is_asset_pair) {
			return false;
		}
		return asset_version < FIRST_CATALOG_ASSET_VERSION || has_asset_catalog;
	}

	nlohmann::json BuildSessionJson(const SessionFiles& files) {
		nlohmann::json client = {
			{ "assetVersion", files.asset_version },
		};
		if (!files.client_dir.empty()) {
			client["dir"] = toSessionPath(files.client_dir);
			client["dat"] = toSessionPath(files.dat);
			client["spr"] = toSessionPath(files.spr);
		}

		return {
			{ "schema", SESSION_SCHEMA },
			{ "id", files.id },
			{ "name", files.name },
			{ "client", std::move(client) },
			{
				"server",
				{
					{ "itemsOtb", toSessionPath(files.items_otb) },
					{ "map", toSessionPath(files.map) },
					{ "spawns", toSessionPath(files.spawns) },
					{ "houses", toSessionPath(files.houses) },
				},
			},
			{
				"launch",
				{
					{ "manageServer", false },
					{ "autoLogin", true },
					{ "readyFile", toSessionPath(files.ready_file) },
					{ "readyToken", files.ready_token },
				},
			},
		};
	}

	std::vector<std::string> ServerArguments(
		const std::filesystem::path& session_file,
		const std::filesystem::path& ready_file,
		std::string_view ready_token,
		long parent_pid
	) {
		return {
			"--offline",
			"--session=" + toArgumentPath(session_file),
			"--ready-file=" + toArgumentPath(ready_file),
			"--ready-token=" + std::string(ready_token),
			std::format("--parent-pid={}", parent_pid),
		};
	}

	std::string QuoteWindowsArgument(std::string_view argument) {
		if (!argument.empty() && argument.find_first_of(" \t\n\v\"") == std::string_view::npos) {
			return std::string(argument);
		}

		std::string quoted = "\"";
		size_t backslashes = 0;
		for (const char c : argument) {
			if (c == '\\') {
				++backslashes;
				continue;
			}
			if (c == '"') {
				// Backslashes before a quote are escapes: double them, then escape the quote.
				quoted.append(backslashes * 2 + 1, '\\');
			} else {
				quoted.append(backslashes, '\\');
			}
			backslashes = 0;
			quoted.push_back(c);
		}
		// Trailing backslashes would escape the closing quote.
		quoted.append(backslashes * 2, '\\');
		quoted.push_back('"');
		return quoted;
	}

	ReadyRecord ParseReadyRecord(std::string_view text, std::string_view expected_token) {
		const nlohmann::json record = nlohmann::json::parse(text, nullptr, false);
		if (!record.is_object() || record.value("schema", "") != READY_SCHEMA || record.value("token", "") != expected_token) {
			return {};
		}

		ReadyRecord result;
		const std::string status = record.value("status", "");
		if (status == "ready") {
			result.status = ReadyRecord::Status::Ready;
			result.http_port = record.value("httpPort", 0);
		} else if (status == "error") {
			result.status = ReadyRecord::Status::Failed;
			result.message = record.value("message", "The server failed to start.");
		}
		return result;
	}

} // namespace TestServer
