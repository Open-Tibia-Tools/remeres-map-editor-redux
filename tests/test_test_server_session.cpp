#include "test_server/test_session.h"

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <set>
#include <string>

namespace {
	TestServer::LaunchFacts ReadyFacts() {
		TestServer::LaunchFacts facts;
		facts.client_executable = std::filesystem::path("clients") / "otclient.exe";
		facts.client_executable_exists = true;
		facts.server_executable = std::filesystem::path("clients") / "tfs_server" / "tfs.exe";
		facts.server_executable_exists = true;
		facts.server_root = std::filesystem::path("clients") / "tfs_server";
		facts.client_version_name = "7.4";
		facts.items_otb = std::filesystem::path("data") / "740" / "items.otb";
		facts.items_otb_exists = true;
		facts.map_otbm_version = 0;
		return facts;
	}

	bool Mentions(const std::vector<std::string>& problems, std::string_view text) {
		return std::ranges::any_of(problems, [text](const std::string& problem) {
			return problem.find(text) != std::string::npos;
		});
	}
} // namespace

TEST_CASE("a complete setup may launch", "[test_server]") {
	CHECK(TestServer::CheckLaunch(ReadyFacts()).empty());
}

TEST_CASE("a missing items.otb blocks the launch and names the file", "[test_server]") {
	auto facts = ReadyFacts();
	facts.items_otb_exists = false;

	const auto problems = TestServer::CheckLaunch(facts);
	REQUIRE(problems.size() == 1);
	CHECK(Mentions(problems, "items.otb"));
	CHECK(Mentions(problems, "7.4"));
	CHECK(Mentions(problems, "740"));
}

TEST_CASE("an unset client points the user at the preferences", "[test_server]") {
	auto facts = ReadyFacts();
	facts.client_executable.clear();
	facts.client_executable_exists = false;
	facts.server_executable.clear();
	facts.server_executable_exists = false;
	facts.server_root.reset();

	const auto problems = TestServer::CheckLaunch(facts);
	REQUIRE(problems.size() == 1);
	CHECK(Mentions(problems, "Preferences"));
}

TEST_CASE("server problems: missing executable, missing datapack", "[test_server]") {
	auto facts = ReadyFacts();
	facts.server_executable_exists = false;
	facts.server_root.reset();
	CHECK(Mentions(TestServer::CheckLaunch(facts), "server executable was not found"));

	facts.server_executable_exists = true;
	const auto problems = TestServer::CheckLaunch(facts);
	REQUIRE(problems.size() == 1);
	CHECK(Mentions(problems, "datapack"));
	CHECK(Mentions(problems, "server folder"));

	facts.server_directory = std::filesystem::path("somewhere");
	const auto chosen = TestServer::CheckLaunch(facts);
	REQUIRE(chosen.size() == 1);
	CHECK(Mentions(chosen, "somewhere"));
}

TEST_CASE("a server root holds config.lua, its template or the datapack", "[test_server]") {
	const std::filesystem::path dir("srv");
	CHECK(TestServer::IsServerRoot(dir, [&](const std::filesystem::path& p) { return p == dir / "config.lua"; }));
	CHECK(TestServer::IsServerRoot(dir, [&](const std::filesystem::path& p) { return p == dir / "data" / "XML" / "vocations.xml"; }));
	CHECK_FALSE(TestServer::IsServerRoot(dir, [](const std::filesystem::path&) { return false; }));
}

TEST_CASE("OTBM versions above the server's limit are refused", "[test_server]") {
	auto facts = ReadyFacts();

	facts.map_otbm_version = TestServer::MAX_SERVER_OTBM_VERSION;
	CHECK(TestServer::CheckLaunch(facts).empty());

	facts.map_otbm_version = TestServer::MAX_SERVER_OTBM_VERSION + 1;
	const auto problems = TestServer::CheckLaunch(facts);
	REQUIRE(problems.size() == 1);
	CHECK(Mentions(problems, "OTBM 4"));
}

TEST_CASE("every problem is reported at once", "[test_server]") {
	auto facts = ReadyFacts();
	facts.client_executable_exists = false;
	facts.items_otb_exists = false;
	facts.map_otbm_version = 4;

	CHECK(TestServer::CheckLaunch(facts).size() == 3);
}

TEST_CASE("the default server sits in tfs_server next to the client", "[test_server]") {
	const auto server = TestServer::DefaultServerExecutable(std::filesystem::path("clients") / "otclient.exe");
	CHECK(server.parent_path() == std::filesystem::path("clients") / "tfs_server");
	CHECK(server.stem() == "tfs");
}

TEST_CASE("the server root is the nearest folder above the executable with a datapack", "[test_server]") {
	const std::filesystem::path root = std::filesystem::path("work") / "src_server";
	const std::set<std::filesystem::path> files {
		root / "config.lua.dist",
		std::filesystem::path("work") / "config.lua",
	};
	const auto exists = [&files](const std::filesystem::path& path) {
		return files.contains(path);
	};

	const auto found = TestServer::FindServerRoot(root / "build" / "RelWithDebInfo" / "tfs.exe", exists);
	REQUIRE(found);
	CHECK(*found == root);

	CHECK_FALSE(TestServer::FindServerRoot(std::filesystem::path("elsewhere") / "tfs.exe", exists));
}

TEST_CASE("a session id is a safe file name", "[test_server]") {
	CHECK(TestServer::MakeSessionId("Tibia74") == "rme-Tibia74");
	CHECK(TestServer::MakeSessionId("my map (v2)") == "rme-my_map__v2_");
	CHECK(TestServer::MakeSessionId("../../evil") == "rme-______evil");
	CHECK(TestServer::MakeSessionId("") == "rme-map");
}

TEST_CASE("client assets are passed only as a dat/spr pair", "[test_server]") {
	CHECK(TestServer::IsClientAssetPair("Tibia.dat", "Tibia.spr"));
	CHECK(TestServer::IsClientAssetPair("Tibia.DAT", "Tibia.cwm"));
	CHECK_FALSE(TestServer::IsClientAssetPair("appearances.dat", "catalog-content.json"));
	CHECK_FALSE(TestServer::IsClientAssetPair("", "Tibia.spr"));
}

TEST_CASE("from 12.81 the client gets the editor's folder only when it has the asset catalog", "[test_server]") {
	CHECK(TestServer::ClientCanReadAssetFolder(860, true, false));
	CHECK(TestServer::ClientCanReadAssetFolder(1280, true, false));
	CHECK_FALSE(TestServer::ClientCanReadAssetFolder(1281, true, false));
	CHECK_FALSE(TestServer::ClientCanReadAssetFolder(1310, true, false));
	CHECK(TestServer::ClientCanReadAssetFolder(1310, true, true));
	CHECK_FALSE(TestServer::ClientCanReadAssetFolder(860, false, true));
}

TEST_CASE("the session names the server's files and the ready record of the server the editor starts", "[test_server]") {
	TestServer::SessionFiles files;
	files.id = "rme-Tibia74";
	files.name = "RME: Tibia74";
	files.client_dir = std::filesystem::path("clients") / "Tibia740";
	files.dat = files.client_dir / "Tibia.dat";
	files.spr = files.client_dir / "Tibia.spr";
	files.asset_version = 740;
	files.items_otb = std::filesystem::path("data") / "740" / "items.otb";
	files.map = std::filesystem::path("session") / "Tibia74.otbm";
	files.spawns = std::filesystem::path("session") / "Tibia74-spawn.xml";
	files.houses = std::filesystem::path("session") / "Tibia74-house.xml";
	files.ready_file = std::filesystem::path("session") / "ready.json";
	files.ready_token = "abc123";

	const nlohmann::json session = TestServer::BuildSessionJson(files);

	CHECK(session["schema"] == "otlocal.session/1");
	CHECK(session["id"] == "rme-Tibia74");
	CHECK(session["client"]["dir"] == "clients/Tibia740");
	CHECK(session["client"]["dat"] == "clients/Tibia740/Tibia.dat");
	CHECK(session["client"]["spr"] == "clients/Tibia740/Tibia.spr");
	CHECK(session["client"]["assetVersion"] == 740);
	CHECK_FALSE(session["server"].contains("executable"));
	CHECK(session["server"]["itemsOtb"] == "data/740/items.otb");
	CHECK(session["server"]["map"] == "session/Tibia74.otbm");
	CHECK(session["server"]["spawns"] == "session/Tibia74-spawn.xml");
	CHECK(session["server"]["houses"] == "session/Tibia74-house.xml");
	CHECK(session["launch"]["manageServer"] == false);
	CHECK(session["launch"]["autoLogin"] == true);
	CHECK(session["launch"]["readyFile"] == "session/ready.json");
	CHECK(session["launch"]["readyToken"] == "abc123");
}

TEST_CASE("without client files the session only names the asset version", "[test_server]") {
	TestServer::SessionFiles files;
	files.asset_version = 1310;

	const nlohmann::json session = TestServer::BuildSessionJson(files);
	CHECK(session["client"]["assetVersion"] == 1310);
	CHECK_FALSE(session["client"].contains("dir"));
	CHECK_FALSE(session["client"].contains("dat"));
	CHECK_FALSE(session["client"].contains("spr"));
}

TEST_CASE("the server is started offline with the session, ready record and parent", "[test_server]") {
	const auto args = TestServer::ServerArguments(std::filesystem::path("s") / "session.json", std::filesystem::path("s") / "ready.json", "tok", 4242);
	REQUIRE(args.size() == 5);
	CHECK(args[0] == "--offline");
	CHECK(args[1].starts_with("--session="));
	CHECK(args[1].ends_with("session.json"));
	CHECK(args[2].starts_with("--ready-file="));
	CHECK(args[3] == "--ready-token=tok");
	CHECK(args[4] == "--parent-pid=4242");
}

TEST_CASE("Windows arguments survive the C runtime's argv parser", "[test_server]") {
	CHECK(TestServer::QuoteWindowsArgument("plain") == "plain");
	CHECK(TestServer::QuoteWindowsArgument("") == "\"\"");
	CHECK(TestServer::QuoteWindowsArgument("with space") == "\"with space\"");
	CHECK(TestServer::QuoteWindowsArgument(R"(C:\a b\c)") == R"("C:\a b\c")");
	// A trailing backslash would otherwise escape the closing quote.
	CHECK(TestServer::QuoteWindowsArgument(R"(C:\a b\)") == R"("C:\a b\\")");
	// OTClient's --session="<path>": the quotes reach argv as part of the argument.
	CHECK(TestServer::QuoteWindowsArgument(R"(--session="C:\Remere's Map Editor\s.json")") == R"("--session=\"C:\Remere's Map Editor\s.json\"")");
	CHECK(TestServer::QuoteWindowsArgument(R"(a\"b)") == R"("a\\\"b")");
}

TEST_CASE("ready records: only this launch's token counts", "[test_server]") {
	using Status = TestServer::ReadyRecord::Status;

	const auto ready = TestServer::ParseReadyRecord(R"({"schema":"otlocal.ready/1","status":"ready","token":"tok","httpPort":8081})", "tok");
	CHECK(ready.status == Status::Ready);
	CHECK(ready.http_port == 8081);

	const auto failed = TestServer::ParseReadyRecord(R"({"schema":"otlocal.ready/1","status":"error","token":"tok","message":"bad map"})", "tok");
	CHECK(failed.status == Status::Failed);
	CHECK(failed.message == "bad map");

	CHECK(TestServer::ParseReadyRecord(R"({"schema":"otlocal.ready/1","status":"ready","token":"old","httpPort":8080})", "tok").status == Status::NotYet);
	CHECK(TestServer::ParseReadyRecord(R"({"schema":"otlocal.ready/1","status":"re)", "tok").status == Status::NotYet);
	CHECK(TestServer::ParseReadyRecord("", "tok").status == Status::NotYet);
	CHECK(TestServer::ParseReadyRecord(R"({"schema":"other","status":"ready","token":"tok"})", "tok").status == Status::NotYet);
}
