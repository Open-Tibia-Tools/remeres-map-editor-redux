#include "ui/replace_tool/rule_storage.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>
#include <utility>

namespace rme::replace_tool {

	namespace {

		constexpr std::string_view kRuleSetExtension = ".json";
		constexpr std::string_view kWriteProbeName = ".rme_write_probe";

		std::string PathToUtf8(const std::filesystem::path& path) {
			const std::u8string text = path.u8string();
			return std::string(text.begin(), text.end());
		}

		bool IsDirectory(const std::filesystem::path& dir) {
			std::error_code ec;
			return std::filesystem::is_directory(dir, ec);
		}

	} // namespace

	RuleStorage::RuleStorage(std::optional<std::filesystem::path> clientDir, std::filesystem::path fallbackDir) :
		clientDir(std::move(clientDir)), fallbackDir(std::move(fallbackDir)) {
	}

	std::filesystem::path RuleStorage::PathFor(const std::filesystem::path& dir, std::string_view name) {
		return dir / std::filesystem::path(std::u8string(name.begin(), name.end()) + u8".json");
	}

	bool RuleStorage::IsWritableDir(const std::filesystem::path& dir) {
		if (dir.empty()) {
			return false;
		}

		std::error_code ec;
		std::filesystem::create_directories(dir, ec);
		if (!IsDirectory(dir)) {
			return false;
		}

		// A real write is the only reliable check: on Windows the permission bits
		// do not show that a folder under Program Files needs elevation.
		const std::filesystem::path probe = dir / kWriteProbeName;
		bool written = false;
		{
			std::ofstream out(probe, std::ios::binary | std::ios::trunc);
			written = out.is_open() && static_cast<bool>(out << 'x');
		}
		std::filesystem::remove(probe, ec);
		return written;
	}

	std::filesystem::path RuleStorage::PrepareWritableDir() const {
		if (clientDir && IsWritableDir(*clientDir)) {
			return *clientDir;
		}
		if (IsWritableDir(fallbackDir)) {
			return fallbackDir;
		}
		return {};
	}

	std::vector<std::filesystem::path> RuleStorage::ReadDirs() const {
		std::vector<std::filesystem::path> dirs;
		if (clientDir && IsDirectory(*clientDir)) {
			dirs.push_back(*clientDir);
		}
		if (!fallbackDir.empty() && IsDirectory(fallbackDir) && (dirs.empty() || dirs.front() != fallbackDir)) {
			dirs.push_back(fallbackDir);
		}
		return dirs;
	}

	std::vector<std::filesystem::path> RuleStorage::FindAll(std::string_view name) const {
		std::vector<std::filesystem::path> found;
		for (const std::filesystem::path& dir : ReadDirs()) {
			const std::filesystem::path file = PathFor(dir, name);
			std::error_code ec;
			if (std::filesystem::is_regular_file(file, ec)) {
				found.push_back(file);
			}
		}
		return found;
	}

	std::optional<std::filesystem::path> RuleStorage::Find(std::string_view name) const {
		std::vector<std::filesystem::path> found = FindAll(name);
		if (found.empty()) {
			return std::nullopt;
		}
		return std::move(found.front());
	}

	std::vector<std::string> RuleStorage::ListNames() const {
		std::vector<std::string> names;
		for (const std::filesystem::path& dir : ReadDirs()) {
			std::error_code ec;
			for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
				std::error_code type_ec;
				if (!it->is_regular_file(type_ec) || it->path().extension() != std::filesystem::path(kRuleSetExtension)) {
					continue;
				}
				names.push_back(PathToUtf8(it->path().stem()));
			}
		}
		std::ranges::sort(names);
		const auto duplicates = std::ranges::unique(names);
		names.erase(duplicates.begin(), duplicates.end());
		std::ranges::stable_sort(names, [](const std::string& a, const std::string& b) {
			return std::ranges::lexicographical_compare(a, b, [](unsigned char x, unsigned char y) {
				return std::tolower(x) < std::tolower(y);
			});
		});
		return names;
	}

} // namespace rme::replace_tool
