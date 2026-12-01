// SPDX-License-Identifier: MIT
#include "util/atomic_file_write.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <thread>

#ifdef _WIN32
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#include <windows.h>
#endif

namespace {

	class TempDir {
	public:
		TempDir() :
			path_(std::filesystem::temp_directory_path() / ("rme_atomic_write_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
			std::filesystem::create_directories(path_);
		}
		~TempDir() {
			std::error_code ignored;
			std::filesystem::remove_all(path_, ignored);
		}
		TempDir(const TempDir&) = delete;
		TempDir& operator=(const TempDir&) = delete;

		[[nodiscard]] const std::filesystem::path& path() const {
			return path_;
		}

	private:
		std::filesystem::path path_;
	};

	std::string readFile(const std::filesystem::path& path) {
		std::ifstream in(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
	}

	void writeFile(const std::filesystem::path& path, const std::string& contents) {
		std::ofstream out(path, std::ios::binary);
		out << contents;
	}

	std::size_t entryCount(const std::filesystem::path& dir) {
		std::size_t count = 0;
		for ([[maybe_unused]] const auto& entry : std::filesystem::directory_iterator(dir)) {
			++count;
		}
		return count;
	}

} // namespace

TEST_CASE("an atomic write creates or replaces the file and leaves no temporary file", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";

	REQUIRE(WriteFileAtomically(target, "first = 1\n"));
	CHECK(readFile(target) == "first = 1\n");

	REQUIRE(WriteFileAtomically(target, "second = 2\n"));
	CHECK(readFile(target) == "second = 2\n");
	CHECK(entryCount(dir.path()) == 1);
}

TEST_CASE("a failed write keeps the old file", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";
	writeFile(target, "kept = true\n");

	// The temporary file cannot be created: a folder holds its name.
	const auto temp = dir.path() / "config.toml.tmp";
	std::filesystem::create_directories(temp / "busy");
	CHECK(WriteFileThroughTemp(target, temp, "lost = true\n") == TempWriteResult::TempNotCreated);
	CHECK(readFile(target) == "kept = true\n");
}

TEST_CASE("without a temporary file the save fails and keeps the old file", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";
	writeFile(target, "old = true\n");

	// No in-place fallback: it would truncate the file before writing it.
	const auto temp = dir.path() / "config.toml.tmp";
	std::filesystem::create_directories(temp / "busy");
	CHECK_FALSE(WriteFileAtomically(target, temp, "new = true\n"));
	CHECK(readFile(target) == "old = true\n");
}

TEST_CASE("a failed replace removes the temporary file", "[atomic_file_write]") {
	const TempDir dir;
	// The target is a folder with contents, so the rename over it fails.
	const auto target = dir.path() / "config.toml";
	std::filesystem::create_directories(target / "busy");

	const auto temp = dir.path() / "config.toml.tmp";
	CHECK(WriteFileThroughTemp(target, temp, "lost = true\n") == TempWriteResult::ReplaceFailed);
	CHECK(std::filesystem::is_directory(target / "busy"));
	CHECK(entryCount(dir.path()) == 1);
	CHECK_FALSE(WriteFileAtomically(target, "lost = true\n"));
	CHECK(std::filesystem::is_directory(target / "busy"));
	CHECK(entryCount(dir.path()) == 1);
}

TEST_CASE("a leftover temporary file does not block the next save", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";
	std::filesystem::create_directories(dir.path() / "config.toml.tmp" / "busy");

	REQUIRE(WriteFileAtomically(target, "saved = true\n"));
	CHECK(readFile(target) == "saved = true\n");
}

TEST_CASE("an atomic write into a missing folder fails", "[atomic_file_write]") {
	const TempDir dir;
	CHECK_FALSE(WriteFileAtomically(dir.path() / "missing" / "config.toml", "x = 1\n"));
	CHECK_FALSE(WriteFileAtomically({}, "x = 1\n"));
}

TEST_CASE("only a transient Windows error retries the replace", "[atomic_file_write]") {
	const std::error_code none;
	const std::error_code access_denied(5, std::system_category());
	const std::error_code sharing_violation(32, std::system_category());
	const std::error_code lock_violation(33, std::system_category());
	const std::error_code not_found(2, std::system_category());

	CHECK_FALSE(ShouldRetryReplace(none, none));
	CHECK_FALSE(ShouldRetryReplace(not_found, sharing_violation));
	CHECK_FALSE(ShouldRetryReplace(std::make_error_code(std::errc::permission_denied), sharing_violation));
	// Access denied that opening the target shows to last: a read-only file (it opens), no
	// permission or a folder (access denied again).
	CHECK_FALSE(ShouldRetryReplace(access_denied, none));
	CHECK_FALSE(ShouldRetryReplace(access_denied, access_denied));
#ifdef _WIN32
	// Access denied while another process holds the target.
	CHECK(ShouldRetryReplace(access_denied, sharing_violation));
	CHECK(ShouldRetryReplace(access_denied, lock_violation));
	CHECK(ShouldRetryReplace(sharing_violation, none));
	CHECK(ShouldRetryReplace(lock_violation, none));
#else
	CHECK_FALSE(ShouldRetryReplace(access_denied, sharing_violation));
	CHECK_FALSE(ShouldRetryReplace(sharing_violation, none));
	CHECK_FALSE(ShouldRetryReplace(lock_violation, none));
#endif
}

TEST_CASE("a replace over a folder fails without waiting for retries", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";
	std::filesystem::create_directories(target / "busy");

	const auto start = std::chrono::steady_clock::now();
	CHECK(WriteFileThroughTemp(target, dir.path() / "config.toml.tmp", "lost = true\n") == TempWriteResult::ReplaceFailed);
	CHECK(std::chrono::steady_clock::now() - start < kReplaceRetryDelay * (kReplaceAttempts - 1));
}

#ifdef _WIN32
TEST_CASE("a replace over a read-only file fails without waiting for retries", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";
	writeFile(target, "old = true\n");
	std::filesystem::permissions(target, std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write, std::filesystem::perm_options::remove);

	const auto start = std::chrono::steady_clock::now();
	const TempWriteResult result = WriteFileThroughTemp(target, dir.path() / "config.toml.tmp", "new = true\n");
	const auto elapsed = std::chrono::steady_clock::now() - start;
	std::filesystem::permissions(target, std::filesystem::perms::owner_write, std::filesystem::perm_options::add); // lets TempDir remove it

	CHECK(result == TempWriteResult::ReplaceFailed);
	CHECK(elapsed < kReplaceRetryDelay * (kReplaceAttempts - 1));
	CHECK(readFile(target) == "old = true\n");
	CHECK(TargetOpenError(target).value() == 0); // opens fine: the denial is the read-only flag, not a holder
}

TEST_CASE("a replace waits for another process that holds the file open", "[atomic_file_write]") {
	const TempDir dir;
	const auto target = dir.path() / "config.toml";
	writeFile(target, "old = true\n");

	// Like a reader that does not share delete access (a virus scanner, another editor reading it).
	HANDLE holder = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	REQUIRE(holder != INVALID_HANDLE_VALUE);
	const std::error_code while_held = TargetOpenError(target);
	CHECK(while_held.value() == 32); // a sharing violation: someone holds it
	std::thread release([holder]() {
		std::this_thread::sleep_for(std::chrono::milliseconds(150));
		CloseHandle(holder);
	});

	const TempWriteResult result = WriteFileThroughTemp(target, dir.path() / "config.toml.tmp", "new = true\n");
	release.join();

	CHECK(result == TempWriteResult::Written);
	CHECK(readFile(target) == "new = true\n");
}
#endif
