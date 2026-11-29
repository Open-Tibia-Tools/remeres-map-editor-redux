// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace rme::app::client_config {

    /// Lightweight pure descriptor for client profile matching/selection rules.
    struct ClientVersionCandidate {
        std::string id;
        uint32_t otbMajor = 0;
        uint32_t otbId = 0;
        bool visible = true;
        bool hasConfiguredPath = false;
    };

    struct CatalogSelectionResult {
        bool fromCatalog = false;
        size_t index = 0;
    };

    [[nodiscard]] std::optional<size_t>
    FindMatchingItemsVersionIndex(std::span<const ClientVersionCandidate> candidates, uint32_t major, uint32_t id) noexcept;

    [[nodiscard]] std::optional<size_t>
    FindBestMatchVersionIndex(std::span<const ClientVersionCandidate> candidates, uint32_t id, std::string_view preferredId = {}) noexcept;

    [[nodiscard]] std::optional<CatalogSelectionResult> SelectMatchingItemsVersionOrCatalog(
        std::span<const ClientVersionCandidate> saved, std::span<const ClientVersionCandidate> catalog, uint32_t major, uint32_t id
    ) noexcept;

    [[nodiscard]] std::optional<CatalogSelectionResult> SelectBestMatchOrCatalog(
        std::span<const ClientVersionCandidate> saved, std::span<const ClientVersionCandidate> catalog, uint32_t id,
        std::string_view preferredId = {}
    ) noexcept;

    /// Selects target client ID for map version conversion in priority order:
    /// 1) explicit `preferredClientId`, 2) exact items major+id, 3) best match for `clientId`.
    [[nodiscard]] std::optional<std::string> SelectMapConversionTargetId(
        std::span<const ClientVersionCandidate> saved, std::string_view preferredClientId, uint32_t itemsMajor, uint32_t clientId,
        std::string_view latestSavedId = {}
    );

    /// Selects initial client version shown in MapPropertiesWindow, prioritizing compatible active `loaded` profile.
    [[nodiscard]] std::optional<std::string> SelectInitialMapPropertyVersionId(
        std::span<const ClientVersionCandidate> saved, const std::optional<ClientVersionCandidate>& loaded, uint32_t mapItemsMajor,
        uint32_t mapClientId, std::string_view latestSavedId = {}
    );

} // namespace rme::app::client_config
