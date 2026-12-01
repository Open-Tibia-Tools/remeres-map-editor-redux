// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_ATOMIC_FILE_WRITE_H_
#define RME_UTIL_ATOMIC_FILE_WRITE_H_

#include <chrono>
#include <filesystem>
#include <string_view>
#include <system_error>

enum class TempWriteResult {
	Written,
	TempNotCreated, // the folder takes no new file; `target` is untouched
	WriteFailed, // e.g. the disk is full; `target` is untouched
	ReplaceFailed, // the rename over `target` failed, e.g. another process holds it open
};

// How often and how far apart a rename over `target` is tried again after a transient failure.
inline constexpr int kReplaceAttempts = 10;
inline constexpr std::chrono::milliseconds kReplaceRetryDelay { 50 };

// True when a failed rename over `target` may succeed a moment later, on Windows only: a sharing or
// lock violation, or access denied while another process holds `target` open. `target_open_error`
// is the result of opening `target` for deletion right after the failure (TargetOpenError): a
// sharing or lock violation there means a holder; success or access denied mean the denial lasts
// (read-only file, no permission, a folder). Elsewhere, and for every other error, the failure is final.
[[nodiscard]] bool ShouldRetryReplace(const std::error_code& replace_error, const std::error_code& target_open_error) noexcept;

// Windows: the error of opening `target` with delete access while sharing everything (no error when
// it opens). Elsewhere: no error. Only asked after an access-denied rename.
[[nodiscard]] std::error_code TargetOpenError(const std::filesystem::path& target) noexcept;

// Writes `contents` to `temp_path` (in the folder of `target`), flushes and
// closes it, then renames it over `target`. When a step fails, `target`
// keeps its old contents and the temporary file is removed.
[[nodiscard]] TempWriteResult WriteFileThroughTemp(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents);

// Saves `contents` to `target` without ever leaving it cut off by a failed
// write: through WriteFileThroughTemp with a uniquely named temporary file.
// Returns false when any step fails; `target` then keeps its old contents.
// There is no in-place fallback, because it would truncate `target` first.
// A symlinked `target` is written through to the file it points at, and an
// existing file's permissions are kept. The data is not forced to the disk,
// so a power loss right after a save is not covered.
// See docs/util/atomic-file-write.md.
[[nodiscard]] bool WriteFileAtomically(const std::filesystem::path& target, std::string_view contents);

// The same with a given temporary file path (for tests).
[[nodiscard]] bool WriteFileAtomically(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents);

#endif
