// SPDX-License-Identifier: MIT
#include "util/atomic_file_write.h"

#include <chrono>
#include <format>
#include <fstream>
#include <random>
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

	// Windows error codes the replace decision reads.
	constexpr int kAccessDenied = 5;
	constexpr int kSharingViolation = 32;
	constexpr int kLockViolation = 33;

	[[nodiscard]] bool IsWindowsError(const std::error_code& ec, int code) noexcept {
		return ec && ec.category() == std::system_category() && ec.value() == code;
	}

	[[maybe_unused]] [[nodiscard]] bool IsHeldByAnotherProcess(const std::error_code& ec) noexcept {
		return IsWindowsError(ec, kSharingViolation) || IsWindowsError(ec, kLockViolation);
	}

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
	// (another editor instance, a virus scanner) makes the replace fail; only that is retried.
	for (int attempt = 0; attempt < kReplaceAttempts; ++attempt) {
		ec.clear();
		std::filesystem::rename(temp_path, target, ec);
		if (!ec) {
			return TempWriteResult::Written;
		}
		if (attempt + 1 >= kReplaceAttempts) {
			break;
		}
		const std::error_code open_error = IsWindowsError(ec, kAccessDenied) ? TargetOpenError(target) : std::error_code {};
		if (!ShouldRetryReplace(ec, open_error)) {
			break;
		}
		std::this_thread::sleep_for(kReplaceRetryDelay);
	}
	remove_temp();
	return TempWriteResult::ReplaceFailed;
}

bool ShouldRetryReplace(const std::error_code& replace_error, const std::error_code& target_open_error) noexcept {
#ifdef _WIN32
	// ERROR_SHARING_VIOLATION, ERROR_LOCK_VIOLATION: another process has the file open for a moment.
	if (IsHeldByAnotherProcess(replace_error)) {
		return true;
	}
	// ERROR_ACCESS_DENIED also comes from a holder that did not share delete access, but equally from
	// a read-only file, a missing permission or a folder, which waiting does not change. Opening the
	// target for deletion tells them apart: only a holder makes that open a sharing violation too.
	return IsWindowsError(replace_error, kAccessDenied) && IsHeldByAnotherProcess(target_open_error);
#else
	// rename(2) replaces a file other processes have open, so a failure does not go away by waiting.
	(void)replace_error;
	(void)target_open_error;
	return false;
#endif
}

std::error_code TargetOpenError(const std::filesystem::path& target) noexcept {
#ifdef _WIN32
	const HANDLE handle = CreateFileW(target.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (handle == INVALID_HANDLE_VALUE) {
		return { static_cast<int>(GetLastError()), std::system_category() };
	}
	CloseHandle(handle);
	return {};
#else
	(void)target;
	return {};
#endif
}

bool WriteFileAtomically(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents) {
	// No in-place fallback: writing the real file truncates it first, so a failed write would
	// leave it cut off. A failed save keeps the old file on every path.
	return WriteFileThroughTemp(target, temp_path, contents) == TempWriteResult::Written;
}

bool WriteFileAtomically(const std::filesystem::path& target, std::string_view contents) {
	if (target.empty() || !target.has_filename()) {
		return false;
	}
	const std::filesystem::path real_target = resolveTarget(target);
	return WriteFileAtomically(real_target, uniqueTempPath(real_target), contents);
}
