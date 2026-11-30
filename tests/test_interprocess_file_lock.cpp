// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "util/interprocess_file_lock.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifndef _WIN32
	#include <sys/wait.h>
#endif

namespace {

	std::filesystem::path LockPath(const char* name) {
		const auto dir = std::filesystem::temp_directory_path() / "rme_interprocess_lock_test";
		std::filesystem::create_directories(dir);
		const auto path = dir / name;
		std::error_code error;
		std::filesystem::remove(path, error);
		return path;
	}

	// Runs the lock_probe helper (a separate process) and returns its exit code.
	int RunProbe(const std::filesystem::path& path, const char* mode) {
		std::string command = "\"" + std::string(RME_LOCK_PROBE) + "\" \"" + path.string() + "\" " + mode;
#ifdef _WIN32
		command = "\"" + command + "\""; // cmd /c strips one outer pair of quotes
		return std::system(command.c_str());
#else
		const int status = std::system(command.c_str());
		return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
	}

} // namespace

TEST_CASE("a held lock cannot be taken again, even through another handle", "[interprocess_lock]") {
	const auto path = LockPath("held.lock");
	auto first = InterprocessFileLock::TryAcquire(path);
	REQUIRE(first.has_value());
	CHECK_FALSE(InterprocessFileLock::TryAcquire(path).has_value());

	first.reset();
	CHECK(InterprocessFileLock::TryAcquire(path).has_value());
}

// CodeRabbit on #1136: the old lock was taken over once its file was older than 10 s, while its
// owner could still be inside the save. The age of the lock file no longer matters at all.
TEST_CASE("an old lock file is not taken over while its owner runs", "[interprocess_lock]") {
	const auto path = LockPath("old.lock");
	auto owner = InterprocessFileLock::TryAcquire(path);
	REQUIRE(owner.has_value());
	std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() - std::chrono::hours(1));

	CHECK_FALSE(InterprocessFileLock::TryAcquire(path).has_value());
	const auto started = std::chrono::steady_clock::now();
	CHECK_FALSE(InterprocessFileLock::Acquire(path, std::chrono::milliseconds(200)).has_value());
	CHECK(std::chrono::steady_clock::now() - started >= std::chrono::milliseconds(200));
}

TEST_CASE("another process cannot take the lock while this one holds it", "[interprocess_lock]") {
	const auto path = LockPath("cross.lock");
	{
		auto owner = InterprocessFileLock::TryAcquire(path);
		REQUIRE(owner.has_value());
		CHECK(RunProbe(path, "try") == 3);
	}
	CHECK(RunProbe(path, "try") == 0);
}

TEST_CASE("the lock of a process that died without releasing it is free", "[interprocess_lock]") {
	const auto path = LockPath("crash.lock");
	REQUIRE(RunProbe(path, "crash") == 5);
	CHECK(InterprocessFileLock::TryAcquire(path).has_value());
}

TEST_CASE("a moved lock is released once, by its last owner", "[interprocess_lock]") {
	const auto path = LockPath("moved.lock");
	auto first = InterprocessFileLock::TryAcquire(path);
	REQUIRE(first.has_value());
	std::optional<InterprocessFileLock> second = std::move(first);
	first.reset(); // the moved-from lock holds nothing
	CHECK_FALSE(InterprocessFileLock::TryAcquire(path).has_value());
	second.reset();
	CHECK(InterprocessFileLock::TryAcquire(path).has_value());
}

TEST_CASE("a lock file that cannot be opened is an error, not a held lock", "[interprocess_lock]") {
	const auto path = std::filesystem::temp_directory_path() / "rme_interprocess_lock_test" / "no such folder" / "x.lock";
	std::error_code error;
	const auto started = std::chrono::steady_clock::now();
	CHECK_FALSE(InterprocessFileLock::Acquire(path, std::chrono::milliseconds(2000), &error).has_value());
	CHECK(error);
	// An open error does not wait for the timeout.
	CHECK(std::chrono::steady_clock::now() - started < std::chrono::milliseconds(1000));
}

TEST_CASE("a held lock leaves the open error clear", "[interprocess_lock]") {
	const auto path = LockPath("busy.lock");
	auto owner = InterprocessFileLock::TryAcquire(path);
	REQUIRE(owner.has_value());
	std::error_code error;
	CHECK_FALSE(InterprocessFileLock::TryAcquire(path, &error).has_value());
	CHECK_FALSE(error);
}

TEST_CASE("other programs may open a held lock file without taking the lock", "[interprocess_lock]") {
	const auto path = LockPath("shared.lock");
	auto owner = InterprocessFileLock::TryAcquire(path);
	REQUIRE(owner.has_value());
	// A reader such as a backup tool or a virus scanner.
	std::ifstream reader(path, std::ios::binary);
	CHECK(reader.is_open());
	CHECK_FALSE(InterprocessFileLock::TryAcquire(path).has_value());
}
