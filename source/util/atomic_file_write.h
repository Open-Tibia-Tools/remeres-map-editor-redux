// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_ATOMIC_FILE_WRITE_H_
#define RME_UTIL_ATOMIC_FILE_WRITE_H_

#include <filesystem>
#include <string_view>

enum class TempWriteResult {
	Written,
	TempNotCreated, // the folder takes no new file; `target` is untouched
	WriteFailed, // e.g. the disk is full; `target` is untouched
	ReplaceFailed, // the rename over `target` failed, e.g. another process holds it open
};

// Writes `contents` to `temp_path` (in the folder of `target`), flushes and
// closes it, then renames it over `target`. When a step fails, `target`
// keeps its old contents and the temporary file is removed.
[[nodiscard]] TempWriteResult WriteFileThroughTemp(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents);

// Saves `contents` to `target` without ever leaving it cut off by a failed
// write: through WriteFileThroughTemp with a uniquely named temporary file.
// Only when no temporary file can be created, or the complete file cannot be
// renamed over `target`, it writes `target` in place, as a plain save would.
// A symlinked `target` is written through to the file it points at, and an
// existing file's permissions are kept. The data is not forced to the disk,
// so a power loss right after a save is not covered.
// See docs/util/atomic-file-write.md.
[[nodiscard]] bool WriteFileAtomically(const std::filesystem::path& target, std::string_view contents);

// The same with a given temporary file path (for tests).
[[nodiscard]] bool WriteFileAtomically(const std::filesystem::path& target, const std::filesystem::path& temp_path, std::string_view contents);

#endif
