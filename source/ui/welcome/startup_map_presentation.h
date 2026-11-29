// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace rme::ui::welcome {

	struct StartupPathDisplay {
		std::string fileName;
		std::string folderSummary;
	};

	enum class ClientMatchMode {
		Auto,
		Manual,
	};

	enum class FieldCompatHighlight {
		Neutral,
		Match,
		Mismatch,
	};

	struct StartupClientCandidate {
		uint32_t otbMajor = 0;
		uint32_t otbMinor = 0;
		bool isDefault = false;
	};

	/// Splits a map path into a prominent filename and a compact trailing folder summary.
	[[nodiscard]] inline StartupPathDisplay FormatMapListDisplay(std::string_view fullPath)
	{
		if (fullPath.empty()) {
			return {};
		}

		const std::filesystem::path parsed(fullPath);
		std::string fileName = parsed.filename().string();
		if (fileName.empty()) {
			fileName = std::string(fullPath);
		}

		const std::filesystem::path parent = parsed.parent_path();
		if (parent.empty()) {
			return {std::move(fileName), {}};
		}

		std::vector<std::string> segments;
		for (const auto& part : parent) {
			const std::string text = part.string();
			if (text.empty() || text == "/" || text == "\\") {
				continue;
			}
			segments.push_back(text);
		}

		const char sep = static_cast<char>(std::filesystem::path::preferred_separator);
		if (segments.empty()) {
			return {std::move(fileName), parent.string()};
		}

		if (segments.size() <= 2) {
			return {std::move(fileName), parent.string()};
		}

		const std::string& secondLast = segments[segments.size() - 2];
		const std::string& last = segments[segments.size() - 1];
		return {
			std::move(fileName),
			std::string("...") + sep + secondLast + sep + last,
		};
	}

	/// Builds the secondary line shown underneath the map filename in Recent Maps.
	[[nodiscard]] inline std::string FormatSecondaryRecentLine(
		std::string_view folderSummary,
		std::string_view modifiedLabel,
		bool exists
	)
	{
		if (!exists) {
			return folderSummary.empty()
				? std::string("Missing on disk")
				: std::string("Missing on disk | ") + std::string(folderSummary);
		}

		if (folderSummary.empty()) {
			return std::string(modifiedLabel);
		}
		if (modifiedLabel.empty()) {
			return std::string(folderSummary);
		}
		return std::string(folderSummary) + " | " + std::string(modifiedLabel);
	}

	/// Case-insensitive substring filter over the map path/name.
	[[nodiscard]] inline bool MatchesRecentFilter(std::string_view fullPath, std::string_view query)
	{
		const auto isSpace = [](unsigned char ch) { return std::isspace(ch) != 0; };
		while (!query.empty() && isSpace(static_cast<unsigned char>(query.front()))) {
			query.remove_prefix(1);
		}
		while (!query.empty() && isSpace(static_cast<unsigned char>(query.back()))) {
			query.remove_suffix(1);
		}
		if (query.empty()) {
			return true;
		}

		const auto it = std::search(
			fullPath.begin(),
			fullPath.end(),
			query.begin(),
			query.end(),
			[](char a, char b) {
				return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
			}
		);
		return it != fullPath.end();
	}

	[[nodiscard]] constexpr FieldCompatHighlight EvaluateVersionFieldCompat(
		uint32_t expected,
		uint32_t actual,
		bool hasMap,
		bool hasClient
	) noexcept
	{
		if (!hasMap || !hasClient || expected == 0 || actual == 0) {
			return FieldCompatHighlight::Neutral;
		}
		return expected == actual ? FieldCompatHighlight::Match : FieldCompatHighlight::Mismatch;
	}

	[[nodiscard]] inline FieldCompatHighlight EvaluateOtbmSupportedCompat(
		uint32_t mapOtbm,
		std::span<const uint32_t> clientSupportedOtbm,
		bool hasMap,
		bool hasClient
	) noexcept
	{
		if (!hasMap || !hasClient || mapOtbm == 0 || clientSupportedOtbm.empty()) {
			return FieldCompatHighlight::Neutral;
		}
		const bool supported = std::find(clientSupportedOtbm.begin(), clientSupportedOtbm.end(), mapOtbm) != clientSupportedOtbm.end();
		return supported ? FieldCompatHighlight::Match : FieldCompatHighlight::Mismatch;
	}

	/// Chooses the active client index honoring Manual mode or matching the selected map in Auto mode.
	[[nodiscard]] inline std::optional<std::size_t> SelectStartupClientIndex(
		std::span<const StartupClientCandidate> clients,
		std::optional<uint32_t> mapItemsMajor,
		std::optional<uint32_t> mapItemsMinor,
		std::optional<std::size_t> currentManualIndex,
		ClientMatchMode mode
	) noexcept
	{
		if (clients.empty()) {
			return std::nullopt;
		}

		if (mode == ClientMatchMode::Manual && currentManualIndex.has_value() && *currentManualIndex < clients.size()) {
			return *currentManualIndex;
		}

		if (mapItemsMajor.has_value() && mapItemsMinor.has_value()) {
			for (std::size_t i = 0; i < clients.size(); ++i) {
				if (clients[i].otbMajor == *mapItemsMajor && clients[i].otbMinor == *mapItemsMinor) {
					return i;
				}
			}
		}

		if (mapItemsMinor.has_value()) {
			for (std::size_t i = 0; i < clients.size(); ++i) {
				if (clients[i].otbMinor == *mapItemsMinor) {
					return i;
				}
			}
		}

		for (std::size_t i = 0; i < clients.size(); ++i) {
			if (clients[i].isDefault) {
				return i;
			}
		}

		return std::size_t {0};
	}

} // namespace rme::ui::welcome
