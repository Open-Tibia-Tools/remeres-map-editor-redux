// SPDX-License-Identifier: MIT
// Second process for test_interprocess_file_lock.
//   lock_probe <path> try    exit 0 when the lock could be taken, 3 when another process holds it
//   lock_probe <path> crash  takes the lock and ends without releasing it (exit 5), as a crash would

#include "util/interprocess_file_lock.h"

#include <cstdio>
#include <cstdlib>
#include <string_view>

int main(int argc, char** argv) {
	if (argc != 3) {
		return 2;
	}
	const std::filesystem::path path(argv[1]);
	const std::string_view mode(argv[2]);
	auto lock = InterprocessFileLock::TryAcquire(path);
	if (!lock) {
		return 3;
	}
	if (mode == "crash") {
		std::fflush(nullptr);
		std::_Exit(5); // no destructor runs: only the operating system can release the lock
	}
	return mode == "try" ? 0 : 2;
}
