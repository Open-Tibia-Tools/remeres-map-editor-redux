// SPDX-License-Identifier: MIT
#include "app/client_config/client_version_selector.h"

namespace rme::app::client_config {

    std::optional<size_t>
    FindMatchingItemsVersionIndex(std::span<const ClientVersionCandidate> candidates, uint32_t major, uint32_t id) noexcept
    {
        for (size_t i = 0; i < candidates.size(); ++i) {
            const auto& c = candidates[i];
            if (c.visible && c.hasConfiguredPath && c.otbMajor == major && c.otbId == id) {
                return i;
            }
        }
        for (size_t i = 0; i < candidates.size(); ++i) {
            const auto& c = candidates[i];
            if (c.visible && c.otbMajor == major && c.otbId == id) {
                return i;
            }
        }
        for (size_t i = 0; i < candidates.size(); ++i) {
            const auto& c = candidates[i];
            if (c.otbMajor == major && c.otbId == id) {
                return i;
            }
        }
        return std::nullopt;
    }

    std::optional<size_t>
    FindBestMatchVersionIndex(std::span<const ClientVersionCandidate> candidates, uint32_t id, std::string_view preferredId) noexcept
    {
        if (!preferredId.empty()) {
            for (size_t i = 0; i < candidates.size(); ++i) {
                const auto& c = candidates[i];
                if (c.id == preferredId && c.hasConfiguredPath && c.otbId == id) {
                    return i;
                }
            }
        }
        for (size_t i = 0; i < candidates.size(); ++i) {
            const auto& c = candidates[i];
            if (c.visible && c.hasConfiguredPath && c.otbId == id) {
                return i;
            }
        }
        for (size_t i = 0; i < candidates.size(); ++i) {
            const auto& c = candidates[i];
            if (c.otbId == id) {
                return i;
            }
        }
        return std::nullopt;
    }

    std::optional<CatalogSelectionResult> SelectMatchingItemsVersionOrCatalog(
        std::span<const ClientVersionCandidate> saved, std::span<const ClientVersionCandidate> catalog, uint32_t major, uint32_t id
    ) noexcept
    {
        if (const auto idx = FindMatchingItemsVersionIndex(saved, major, id)) {
            return CatalogSelectionResult {.fromCatalog = false, .index = *idx};
        }
        if (const auto idx = FindMatchingItemsVersionIndex(catalog, major, id)) {
            return CatalogSelectionResult {.fromCatalog = true, .index = *idx};
        }
        return std::nullopt;
    }

    std::optional<CatalogSelectionResult> SelectBestMatchOrCatalog(
        std::span<const ClientVersionCandidate> saved, std::span<const ClientVersionCandidate> catalog, uint32_t id,
        std::string_view preferredId
    ) noexcept
    {
        if (const auto idx = FindBestMatchVersionIndex(saved, id, preferredId)) {
            return CatalogSelectionResult {.fromCatalog = false, .index = *idx};
        }
        if (const auto idx = FindBestMatchVersionIndex(catalog, id, {})) {
            return CatalogSelectionResult {.fromCatalog = true, .index = *idx};
        }
        return std::nullopt;
    }

    std::optional<std::string> SelectMapConversionTargetId(
        std::span<const ClientVersionCandidate> saved, std::string_view preferredClientId, uint32_t itemsMajor, uint32_t clientId,
        std::string_view latestSavedId
    )
    {
        if (!preferredClientId.empty()) {
            for (const auto& c : saved) {
                if (c.id == preferredClientId) {
                    return c.id;
                }
            }
        }
        if (const auto idx = FindMatchingItemsVersionIndex(saved, itemsMajor, clientId)) {
            return saved[*idx].id;
        }
        if (const auto idx = FindBestMatchVersionIndex(saved, clientId, latestSavedId)) {
            return saved[*idx].id;
        }
        return std::nullopt;
    }

    std::optional<std::string> SelectInitialMapPropertyVersionId(
        std::span<const ClientVersionCandidate> saved, const std::optional<ClientVersionCandidate>& loaded, uint32_t mapItemsMajor,
        uint32_t mapClientId, std::string_view latestSavedId
    )
    {
        if (loaded.has_value() && loaded->otbMajor == mapItemsMajor && loaded->otbId == mapClientId) {
            return loaded->id;
        }
        if (const auto idx = FindMatchingItemsVersionIndex(saved, mapItemsMajor, mapClientId)) {
            return saved[*idx].id;
        }
        if (const auto idx = FindBestMatchVersionIndex(saved, mapClientId, latestSavedId)) {
            return saved[*idx].id;
        }
        if (loaded.has_value()) {
            return loaded->id;
        }
        return std::nullopt;
    }

    std::optional<std::string> SelectNewMapClientId(
        std::span<const ClientVersionCandidate> saved, std::string_view selectedClientId, std::string_view defaultClientId
    )
    {
        for (const std::string_view preferred : {selectedClientId, defaultClientId}) {
            if (preferred.empty()) {
                continue;
            }
            for (const auto& c : saved) {
                if (c.id == preferred) {
                    return c.id;
                }
            }
        }
        return std::nullopt;
    }

} // namespace rme::app::client_config
