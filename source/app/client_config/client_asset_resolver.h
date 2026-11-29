// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "app/client_config/client_config_types.h"

namespace rme::app::client_config {

    [[nodiscard]] DataSourceKind ToDataSourceKind(ItemDefinitionMode mode) noexcept;
    [[nodiscard]] ItemDefinitionMode ToItemDefinitionMode(DataSourceKind kind, bool preserveProtobufOtb = false) noexcept;
    [[nodiscard]] const char* GetDataSourceBadge(ItemDefinitionMode mode) noexcept;

    [[nodiscard]] std::string StripDataPrefix(std::string_view raw);
    [[nodiscard]] std::string
    NormalizeDataDirForStorage(std::string_view raw, const std::filesystem::path& dataRootDir, const std::filesystem::path& appDir);
    [[nodiscard]] std::string SanitizeAssetFilename(std::string_view raw, std::string_view fallback);
    [[nodiscard]] std::string SanitizeAssetRelativePath(std::string_view raw, std::string_view clientRootDir, std::string_view fallback);
    [[nodiscard]] std::string FormatHex8(uint32_t value);
    [[nodiscard]] std::optional<uint32_t> ParseHex32(std::string_view raw);
    [[nodiscard]] std::optional<uint32_t> ParseUInt32(std::string_view raw);
    [[nodiscard]] const char* GetParserDisplayName(uint32_t version, bool isProtobuf) noexcept;
    [[nodiscard]] DatFormat ResolveDatFormatForVersion(uint32_t version) noexcept;

    [[nodiscard]] std::vector<int> ParseOtbmVersions(std::string_view raw);
    [[nodiscard]] std::string FormatOtbmVersions(std::span<const int> versions);

    [[nodiscard]] std::string ToNativePathString(const std::filesystem::path& p);
    [[nodiscard]] std::string MakeRelativeIfInsideDir(const std::filesystem::path& p, const std::filesystem::path& baseDir);

    /// Pure path & asset resolution logic (zero wxWidgets dependencies).
    [[nodiscard]] ClientAssetResolveResult ResolveClientAssets(const ClientAssetResolveRequest& request);

    /// Returns indices into `drafts` matching configured/session visibility and search text.
    [[nodiscard]] std::vector<size_t> FilterClientDrafts(std::span<const ClientConfigDraft> drafts, std::string_view searchFilter);

    /// Validates non-empty and unique names across all drafts before committing.
    [[nodiscard]] ClientValidationResult ValidateClientDrafts(std::span<const ClientConfigDraft> drafts);

    /// Returns true if committing `candidate` diverges from the active `baseline` loaded by VersionManager.
    [[nodiscard]] bool
    DidLoadedAssetsChange(const std::optional<LoadedClientAssetSnapshot>& baseline, const ClientConfigDraft& candidate) noexcept;

    /// Returns the committed `itemsDbPath`, stripping stale automatic client-dir provenance if detection is
    /// pending or the file does not belong to `clientRootDir / items.otb`.
    [[nodiscard]] std::string ResolveCommittedItemsDbPath(
        std::string_view rawItemsDbPath, bool itemsDbUserOverwritten, bool autoItemsDbFromClientPath, bool detectionPending,
        std::string_view clientRootDir
    );

    /// Returns true when a draft's retained `itemsDbPath` automatically came from `clientPath / items.otb`.
    [[nodiscard]] bool
    IsAutoItemsDbFromClientPath(const ClientConfigDraft& draft, const ClientAssetResolveResult& resolution);

    [[nodiscard]] std::vector<VersionComboEntry>
    BuildVersionComboEntries(std::span<const ClientConfigDraft> templates, DataSourceKind source, bool includePlaceholder);

    [[nodiscard]] int FindVersionSelectionIndex(
        std::span<const VersionComboEntry> entries, std::string_view baseTemplate, uint32_t version, bool isPlaceholderNew
    ) noexcept;

    /// Updates `draft.definitionMode` for `nextSource`, rebuilds combo options, and preserves unmatched existing `draft.version`.
    [[nodiscard]] VersionComboResolution
    ResolveDataSourceSwitch(std::span<const ClientConfigDraft> templates, ClientConfigDraft& draft, DataSourceKind nextSource);

    /// Returns true when switching, adding, duplicating, or committing drafts is allowed (blocked during active detection).
    [[nodiscard]] constexpr bool CanSwitchOrCommitClientDraft(bool detectionPending) noexcept
    {
        return !detectionPending;
    }

} // namespace rme::app::client_config
