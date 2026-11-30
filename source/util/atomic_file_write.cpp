// SPDX-License-Identifier: MIT
#include "util/atomic_file_write.h"

#include <chrono>
#include <format>
#include <fstream>
#include <random>
#include <system_error>
#include <thread>

namespace {

	// The file a save really replaces: the end of a symlink chain, or `target` itself.
	std::filesystem::path resolveTarget(const std::filesystem::path& target) {
		std::error_code ec;
		if (!std::filesystem::is_symlink(target, ec)) {
			return target;
		}
		const std::filesystem::path resolved = std::filesystem::weakly_canonical(target, ec);
		return ec ? target : resolved;
	}

	// Two editor instances may save at the same moment; each gets its own temporary file.
	std::filesystem::path uniqueTempPath(const std::filesystem::path& target) {
		std::random_device device;
		const unsigned long long token = (static_cast<unsigned long long>(device()) << 32) ^ device()
			^ static_cast<unsigned long long>(std::chrono::steady_clock::now().time_since_epoch().count());
		std::filesystem::path temp_path = target;
		temp_path += std::format(".{:016x}.tmp", token);
		return temp_path;
	}

	bool writeInPlace(const std::filesystem::path& target, std::string_view contents) {
		std::ofstream out(target, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) {
			return false;
		}
		out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
		out.flush();
		out.close();
		return !out.fail();
	}

} // namespace

TempWriteResult WriteFileThroughTemp(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents) {
	if (target.empty() || !target.has_filename() || temp_path.empty()) {
		return TempWriteResult::TempNotCreated;
	}

	const auto remove_temp = [&temp_path]() {
		std::error_code ignored;
		std::filesystem::remove(temp_path, ignored);
	};

	{
		std::ofstream out(temp_path, std::ios::binary | std::ios::trunc);
		if (!out.is_open()) {
			return TempWriteResult::TempNotCreated;
		}
		out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
		out.flush();
		out.close();
		if (out.fail()) {
			remove_temp();
			return TempWriteResult::WriteFailed;
		}
	}

	std::error_code ec;
	const std::filesystem::file_status old_status = std::filesystem::status(target, ec);
	if (!ec && std::filesystem::is_regular_file(old_status)) {
		std::filesystem::permissions(temp_path, old_status.permissions(), ec);
	}

	// Replaces an existing target in one step (MoveFileExW with MOVEFILE_REPLACE_EXISTING on
	// Windows, rename(2) elsewhere). On Windows a process reading the file for a moment
	// (another editor instance, a virus scanner) makes the replace fail, so it is retried.
	constexpr int kAttempts = 10;
	for (int attempt = 0; attempt < kAttempts; ++attempt) {
		ec.clear();
		std::filesystem::rename(temp_path, target, ec);
		if (!ec) {
			return TempWriteResult::Written;
		}
		if (attempt + 1 < kAttempts) {
			std::this_thread::sleep_for(std::chrono::milliseconds(50));
		}
	}
	remove_temp();
	return TempWriteResult::ReplaceFailed;
}

bool WriteFileAtomically(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents) {
	switch (WriteFileThroughTemp(target, temp_path, contents)) {
		case TempWriteResult::Written:
			return true;
		case TempWriteResult::WriteFailed:
			// The same write into the real file would fail as well and cut it off.
			return false;
		case TempWriteResult::TempNotCreated:
		case TempWriteResult::ReplaceFailed:
			// The complete contents could be written, only not next to or over `target`.
			return !target.empty() && target.has_filename() && writeInPlace(target, contents);
	}
	return false;
}

bool WriteFileAtomically(const std::filesystem::path& target, std::string_view contents) {
	if (target.empty() || !target.has_filename()) {
		return false;
	}
	const std::filesystem::path real_target = resolveTarget(target);
	return WriteFileAtomically(real_target, uniqueTempPath(real_target), contents);
}
