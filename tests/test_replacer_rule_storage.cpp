// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "ui/replace_tool/rule_storage.h"

namespace {

	using rme::replace_tool::RuleStorage;

	struct ScopedTempDir {
		std::filesystem::path root;

		ScopedTempDir() {
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			root = std::filesystem::temp_directory_path() / ("rme_test_rule_storage_" + std::to_string(stamp));
			std::filesystem::create_directories(root);
		}

		~ScopedTempDir() {
			std::error_code ec;
			std::filesystem::remove_all(root, ec);
		}
	};

	void WriteRuleSet(const std::filesystem::path& dir, const std::string& name) {
		std::filesystem::create_directories(dir);
		std::ofstream(RuleStorage::PathFor(dir, name)) << "{}";
	}

} // namespace

TEST_CASE("Without a client folder rule sets go to the fallback folder", "[rule_storage]") {
	ScopedTempDir temp;
	const auto fallback = temp.root / "appdata" / "replacer_rules";
	const RuleStorage storage(std::nullopt, fallback);

	REQUIRE(storage.ReadDirs().empty());
	REQUIRE(storage.PrepareWritableDir() == fallback);
	REQUIRE(std::filesystem::is_directory(fallback));
	REQUIRE(storage.ReadDirs() == std::vector<std::filesystem::path> { fallback });
}

TEST_CASE("A writable client folder takes new rule sets", "[rule_storage]") {
	ScopedTempDir temp;
	const auto client = temp.root / "client" / "replacer_rules";
	const auto fallback = temp.root / "appdata" / "replacer_rules";
	const RuleStorage storage(client, fallback);

	REQUIRE(storage.PrepareWritableDir() == client);
	REQUIRE(std::filesystem::is_directory(client));
	REQUIRE_FALSE(std::filesystem::exists(fallback));
	REQUIRE(std::filesystem::is_empty(client));
}

TEST_CASE("A client folder that cannot be created falls back", "[rule_storage]") {
	ScopedTempDir temp;
	const auto blocker = temp.root / "not_a_folder";
	std::ofstream(blocker) << "file";
	const auto fallback = temp.root / "appdata" / "replacer_rules";
	const RuleStorage storage(blocker / "replacer_rules", fallback);

	REQUIRE(storage.PrepareWritableDir() == fallback);
}

TEST_CASE("Rule sets from both folders are listed, client copies first", "[rule_storage]") {
	ScopedTempDir temp;
	const auto client = temp.root / "client" / "replacer_rules";
	const auto fallback = temp.root / "appdata" / "replacer_rules";
	WriteRuleSet(client, "grass");
	WriteRuleSet(client, "Walls 2");
	WriteRuleSet(fallback, "grass");
	WriteRuleSet(fallback, "legacy");
	std::ofstream(fallback / "notes.txt") << "not a rule set";

	const RuleStorage storage(client, fallback);

	REQUIRE(storage.ListNames() == std::vector<std::string> { "grass", "legacy", "Walls 2" });
	REQUIRE(storage.Find("grass") == RuleStorage::PathFor(client, "grass"));
	REQUIRE(storage.Find("legacy") == RuleStorage::PathFor(fallback, "legacy"));
	REQUIRE_FALSE(storage.Find("missing").has_value());
	const std::vector<std::filesystem::path> bothCopies { RuleStorage::PathFor(client, "grass"), RuleStorage::PathFor(fallback, "grass") };
	REQUIRE(storage.FindAll("grass") == bothCopies);
}

TEST_CASE("A client folder that does not exist yet is not read", "[rule_storage]") {
	ScopedTempDir temp;
	const auto client = temp.root / "client" / "replacer_rules";
	const auto fallback = temp.root / "appdata" / "replacer_rules";
	WriteRuleSet(fallback, "legacy");

	const RuleStorage storage(client, fallback);

	REQUIRE(storage.ReadDirs() == std::vector<std::filesystem::path> { fallback });
	REQUIRE(storage.ListNames() == std::vector<std::string> { "legacy" });
	REQUIRE_FALSE(std::filesystem::exists(client));
}
