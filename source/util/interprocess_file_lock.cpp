//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "util/interprocess_file_lock.h"

#include <thread>
#include <utility>

#ifdef _WIN32
	#ifndef WIN32_LEAN_AND_MEAN
		#define WIN32_LEAN_AND_MEAN
	#endif
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#include <windows.h>
#else
	#include <cerrno>
	#include <fcntl.h>
	#include <sys/file.h>
	#include <unistd.h>
#endif

std::optional<InterprocessFileLock> InterprocessFileLock::TryAcquire(const std::filesystem::path& path, std::error_code* open_error) {
	if (open_error) {
		open_error->clear();
	}
#ifdef _WIN32
	// The handle shares the file, so other programs may open it; the byte-range lock is what
	// excludes, also against another handle in this process. Windows drops it with the handle,
	// when the process ends too.
	HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (handle == INVALID_HANDLE_VALUE) {
		if (open_error) {
			*open_error = std::error_code(static_cast<int>(GetLastError()), std::system_category());
		}
		return std::nullopt;
	}
	OVERLAPPED whole_file {};
	if (!LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD, &whole_file)) {
		CloseHandle(handle);
		return std::nullopt;
	}
	return InterprocessFileLock(handle);
#else
	// flock() locks belong to the open file description, so a second open() in this process
	// conflicts too; the kernel drops the lock when the descriptor closes or the process ends.
	const int fd = open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
	if (fd < 0) {
		if (open_error) {
			*open_error = std::error_code(errno, std::generic_category());
		}
		return std::nullopt;
	}
	if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
		close(fd);
		return std::nullopt;
	}
	return InterprocessFileLock(fd);
#endif
}

std::optional<InterprocessFileLock> InterprocessFileLock::Acquire(const std::filesystem::path& path, std::chrono::milliseconds timeout, std::error_code* open_error) {
	using namespace std::chrono;
	constexpr auto Step = milliseconds(25);
	const auto deadline = steady_clock::now() + timeout;
	std::error_code error;
	while (true) {
		if (auto lock = TryAcquire(path, &error)) {
			return lock;
		}
		if (error || steady_clock::now() >= deadline) {
			if (open_error) {
				*open_error = error;
			}
			return std::nullopt;
		}
		std::this_thread::sleep_for(Step);
	}
}

InterprocessFileLock::InterprocessFileLock(InterprocessFileLock&& other) noexcept :
	handle_(std::exchange(other.handle_, std::nullopt)) { }

InterprocessFileLock& InterprocessFileLock::operator=(InterprocessFileLock&& other) noexcept {
	if (this != &other) {
		Release();
		handle_ = std::exchange(other.handle_, std::nullopt);
	}
	return *this;
}

InterprocessFileLock::~InterprocessFileLock() {
	Release();
}

void InterprocessFileLock::Release() noexcept {
	if (!handle_) {
		return;
	}
#ifdef _WIN32
	OVERLAPPED whole_file {};
	UnlockFileEx(static_cast<HANDLE>(*handle_), 0, MAXDWORD, MAXDWORD, &whole_file);
	CloseHandle(static_cast<HANDLE>(*handle_));
#else
	flock(*handle_, LOCK_UN);
	close(*handle_);
#endif
	handle_.reset();
}
