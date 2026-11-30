// SPDX-License-Identifier: MIT
// Second process for the interprocess lock tests.
//   lock_probe <path> try        exit 0 when the lock could be taken, 3 when another process holds it
//   lock_probe <path> crash      takes the lock and ends without releasing it (exit 5), as a crash would
//   lock_probe <path> hold <ms>  takes the lock, creates <path>.held, keeps the lock <ms> ms, exit 0

#include "util/interprocess_file_lock.h"

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <thread>

int main(int argc, char** argv) {
	if (argc != 3 && argc != 4) {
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
	if (mode == "hold" && argc == 4) {
		const std::string_view text(argv[3]);
		int ms = 0;
		if (std::from_chars(text.data(), text.data() + text.size(), ms).ec != std::errc {}) {
			return 2;
		}
		std::ofstream(std::filesystem::path(path).concat(".held")) << "held";
		std::this_thread::sleep_for(std::chrono::milliseconds(ms));
		return 0;
	}
	return mode == "try" && argc == 3 ? 0 : 2;
}
