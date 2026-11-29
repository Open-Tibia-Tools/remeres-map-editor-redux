// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace rme::ui::welcome {

	inline constexpr std::size_t kMenuRecentFilesLimit = 10;
	inline constexpr std::size_t kWelcomeRecentMapsLimit = 100;

	/// Normalizes a filesystem path into a canonical comparison key for recent-map deduplication
	/// without collapsing `..` segments across potential symlinks.
	[[nodiscard]] inline std::string NormalizeRecentPathKey(
		std::string_view rawPath,
#ifdef _WIN32
		bool caseInsensitive = true
#else
		bool caseInsensitive = false
#endif
	)
	{
		if (rawPath.empty()) {
			return {};
		}

		std::string slashed(rawPath);
		for (char& ch : slashed) {
			if (ch == '\\') {
				ch = '/';
			}
		}

		std::string prefix;
		std::size_t pos = 0;
		if (slashed.size() >= 2 && std::isalpha(static_cast<unsigned char>(slashed[0])) && slashed[1] == ':') {
			if (slashed.size() >= 3 && slashed[2] == '/') {
				prefix = slashed.substr(0, 3);
				pos = 3;
			} else {
				prefix = slashed.substr(0, 2);
				pos = 2;
			}
		} else if (slashed.size() >= 2 && slashed[0] == '/' && slashed[1] == '/' && (slashed.size() == 2 || slashed[2] != '/')) {
			prefix = "//";
			pos = 2;
		} else if (slashed[0] == '/') {
			prefix = "/";
			pos = 1;
		}

		std::vector<std::string_view> segments;
		while (pos < slashed.size()) {
			while (pos < slashed.size() && slashed[pos] == '/') {
				++pos;
			}
			if (pos >= slashed.size()) {
				break;
			}
			const std::size_t nextSlash = slashed.find('/', pos);
			const std::string_view seg = (nextSlash == std::string::npos)
				? std::string_view(slashed).substr(pos)
				: std::string_view(slashed).substr(pos, nextSlash - pos);
			pos = (nextSlash == std::string::npos) ? slashed.size() : nextSlash + 1;

			if (!seg.empty() && seg != ".") {
				segments.push_back(seg);
			}
		}

		std::string normalized = prefix;
		for (std::size_t i = 0; i < segments.size(); ++i) {
			if (i > 0) {
				normalized.push_back('/');
			}
			normalized.append(segments[i]);
		}
		if (normalized.empty()) {
			normalized = ".";
		}

		if (caseInsensitive) {
			for (char& ch : normalized) {
				ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			}
		}
		return normalized;
	}

	/// Decoupled recent-map MRU store (preserves up to kWelcomeRecentMapsLimit entries independently of menu caps).
	class StartupRecentStore {
	public:
		explicit StartupRecentStore(std::size_t maxEntries = kWelcomeRecentMapsLimit) :
			m_maxEntries(maxEntries > 0 ? maxEntries : 1)
		{
		}

		void Load(std::span<const std::string> storedPaths)
		{
			m_entries.clear();
			std::unordered_set<std::string> seen;
			seen.reserve(std::min(storedPaths.size(), m_maxEntries));

			for (const std::string& raw : storedPaths) {
				if (raw.empty()) {
					continue;
				}
				const std::string key = NormalizeRecentPathKey(raw);
				if (key.empty() || !seen.emplace(key).second) {
					continue;
				}
				m_entries.push_back(raw);
				if (m_entries.size() >= m_maxEntries) {
					break;
				}
			}
		}

		void Touch(std::string_view rawPath)
		{
			const std::string key = NormalizeRecentPathKey(rawPath);
			if (key.empty()) {
				return;
			}

			std::erase_if(m_entries, [&key](const std::string& existing) {
				return NormalizeRecentPathKey(existing) == key;
			});

			m_entries.insert(m_entries.begin(), std::string(rawPath));
			if (m_entries.size() > m_maxEntries) {
				m_entries.resize(m_maxEntries);
			}
		}

		bool Remove(std::string_view rawPath)
		{
			const std::string key = NormalizeRecentPathKey(rawPath);
			if (key.empty()) {
				return false;
			}

			const std::size_t before = m_entries.size();
			std::erase_if(m_entries, [&key](const std::string& existing) {
				return NormalizeRecentPathKey(existing) == key;
			});
			return m_entries.size() != before;
		}

		template <typename ExistsFn>
		std::size_t ClearMissing(ExistsFn&& existsFn)
		{
			const std::size_t before = m_entries.size();
			std::erase_if(m_entries, [&existsFn](const std::string& existing) {
				return !existsFn(existing);
			});
			return before - m_entries.size();
		}

		[[nodiscard]] const std::vector<std::string>& Entries() const noexcept
		{
			return m_entries;
		}

		[[nodiscard]] std::vector<std::string> MenuEntries(std::size_t menuLimit = kMenuRecentFilesLimit) const
		{
			const std::size_t count = std::min(menuLimit, m_entries.size());
			return std::vector<std::string>(m_entries.begin(), m_entries.begin() + static_cast<std::ptrdiff_t>(count));
		}

		[[nodiscard]] std::size_t MaxEntries() const noexcept
		{
			return m_maxEntries;
		}

	private:
		std::size_t m_maxEntries;
		std::vector<std::string> m_entries;
	};

} // namespace rme::ui::welcome
