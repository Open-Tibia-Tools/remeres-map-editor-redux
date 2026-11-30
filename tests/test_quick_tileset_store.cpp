// SPDX-License-Identifier: MIT
// Store::Save against a second process (lock_probe) that holds or crashed with the save lock.
#include <catch2/catch_test_macros.hpp>

#include "helpers/run_lock_probe.h"
#include "palette/quick_tilesets/quick_tileset_store.h"

#include <chrono>
#include <filesystem>
#include <future>
#include <string>
#include <thread>

namespace {

	using namespace std::chrono_literals;

	// A fresh Quick Tilesets file path in the temp folder, with no file, lock or marker left.
	std::filesystem::path StorePath(const char* name) {
		const auto dir = std::filesystem::temp_directory_path() / "rme_quick_tileset_store_test";
		std::filesystem::create_directories(dir);
		const auto path = dir / name;
		std::error_code error;
		for (const char* suffix : { "", ".lock", ".lock.held" }) {
			std::filesystem::remove(std::filesystem::path(path).concat(suffix), error);
		}
		return path;
	}

	std::filesystem::path LockOf(const std::filesystem::path& store) {
		return std::filesystem::path(store).concat(".lock");
	}

	QuickTilesets::Store::MutateResult AddFavorite(QuickTilesets::Store& store, const char* key) {
		return store.Mutate([key](QuickTilesets::State& state) {
			state.favorites.push_back({ key, 0 });
			return true;
		});
	}

} // namespace

// CodeRabbit on #1136: the old lock was taken over once it was 10 s old, so a save paused that long
// could be overwritten by another instance. Another process now holds the lock for longer than
// that, and a save of this process must not enter its transaction meanwhile.
TEST_CASE("a save does not enter while another process holds the lock past 10 s", "[quick_tileset_store][interprocess_lock]") {
	const auto path = StorePath("paused_owner.json");
	auto holder = std::async(std::launch::async, [&] { return RunLockProbe(LockOf(path), "hold 20000"); });

	const auto marker = std::filesystem::path(LockOf(path)).concat(".held");
	const auto wait_until = std::chrono::steady_clock::now() + 10s;
	while (!std::filesystem::exists(marker) && std::chrono::steady_clock::now() < wait_until) {
		std::this_thread::sleep_for(20ms);
	}
	REQUIRE(std::filesystem::exists(marker));
	std::this_thread::sleep_for(10500ms); // the holder has kept the lock longer than the old 10 s

	QuickTilesets::Store store;
	REQUIRE_FALSE(store.Load(wxString(path.wstring()), "1098").has_value());
	const auto blocked = AddFavorite(store, "s:100");
	CHECK(blocked.changed);
	REQUIRE(blocked.error.has_value());
	CHECK(blocked.error->find("Another editor instance is saving") != std::string::npos);
	CHECK_FALSE(std::filesystem::exists(path)); // nothing was written

	REQUIRE(holder.get() == 0);
	// Once the holder has ended, a save goes through.
	QuickTilesets::Store after;
	REQUIRE_FALSE(after.Load(wxString(path.wstring()), "1098").has_value());
	const auto saved = AddFavorite(after, "s:100");
	CHECK_FALSE(saved.error.has_value());
	CHECK(std::filesystem::exists(path));
}

TEST_CASE("a save goes through after the lock holder crashed", "[quick_tileset_store][interprocess_lock]") {
	const auto path = StorePath("crashed_owner.json");
	REQUIRE(RunLockProbe(LockOf(path), "crash") == 5);

	QuickTilesets::Store store;
	REQUIRE_FALSE(store.Load(wxString(path.wstring()), "1098").has_value());
	const auto saved = AddFavorite(store, "s:100");
	CHECK_FALSE(saved.error.has_value());
	CHECK(std::filesystem::exists(path));
}
