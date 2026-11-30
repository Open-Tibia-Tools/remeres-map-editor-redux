// SPDX-License-Identifier: MIT
#ifndef RME_TESTS_HELPERS_RUN_LOCK_PROBE_H_
#define RME_TESTS_HELPERS_RUN_LOCK_PROBE_H_

#include <cstdlib>
#include <filesystem>
#include <string>

#ifndef _WIN32
	#include <sys/wait.h>
#endif

// Runs the lock_probe helper (a separate process, RME_LOCK_PROBE) and returns its exit code.
// `mode` holds the probe's mode and its arguments, e.g. "try" or "hold 16000".
inline int RunLockProbe(const std::filesystem::path& path, const std::string& mode) {
	std::string command = "\"" + std::string(RME_LOCK_PROBE) + "\" \"" + path.string() + "\" " + mode;
#ifdef _WIN32
	command = "\"" + command + "\""; // cmd /c strips one outer pair of quotes
	return std::system(command.c_str());
#else
	const int status = std::system(command.c_str());
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

#endif
