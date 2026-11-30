//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UTIL_INTERPROCESS_FILE_LOCK_H_
#define RME_UTIL_INTERPROCESS_FILE_LOCK_H_

#include <chrono>
#include <filesystem>
#include <optional>
#include <system_error>

// An exclusive lock shared by every process on the machine, held through an open handle to a
// lock file: LockFileEx on Windows, flock() elsewhere. Other programs may still open the file. The
// operating system keeps it while the owner runs, however long it pauses, and drops it when
// the owner exits or crashes, so nobody ever has to guess that a lock is stale. The lock file
// itself is left in place; only the open handle matters.
class InterprocessFileLock {
public:
	// The lock, or nothing when another holder has it. When the file cannot be opened at all
	// (permissions, missing folder) `open_error` is set; it stays clear for a held lock.
	[[nodiscard]] static std::optional<InterprocessFileLock> TryAcquire(const std::filesystem::path& path, std::error_code* open_error = nullptr);
	// Retries while another holder has the lock, until `timeout` has passed; an open error
	// returns at once.
	[[nodiscard]] static std::optional<InterprocessFileLock> Acquire(const std::filesystem::path& path, std::chrono::milliseconds timeout, std::error_code* open_error = nullptr);

	InterprocessFileLock(InterprocessFileLock&& other) noexcept;
	InterprocessFileLock& operator=(InterprocessFileLock&& other) noexcept;
	InterprocessFileLock(const InterprocessFileLock&) = delete;
	InterprocessFileLock& operator=(const InterprocessFileLock&) = delete;
	~InterprocessFileLock();

private:
#ifdef _WIN32
	using Handle = void*;
#else
	using Handle = int;
#endif
	explicit InterprocessFileLock(Handle handle) noexcept :
		handle_(handle) { }
	void Release() noexcept;

	std::optional<Handle> handle_;
};

#endif
