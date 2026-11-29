// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <filesystem>
#include <istream>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <toml++/toml.h>

#include "app/client_config/client_config_types.h"
#include "item_definitions/core/item_definition_types.h"

namespace rme::app::client_config {

    /// Pure domain record representing either a shipped template (data/clients.toml)
    /// or a full user-configured profile persisted in saved_clients.toml.
    struct ClientProfileRecord {
        std::string name;
        std::string baseTemplate;
        uint32_t version = 0;
        std::string description;
        ItemDefinitionMode definitionMode = ItemDefinitionMode::DatOtb;
        std::string metadataFile;
        std::string spritesFile;
        std::string dataDirectory;
        std::string clientPath;
        std::string itemsDbFile;
        uint32_t otbId = 0;
        uint32_t otbMajor = 0;
        std::vector<int> otbmVersions; // 1..5
        uint32_t datSignature = 0;
        uint32_t sprSignature = 0;
        bool transparency = false;
        bool extended = false;
        bool frameDurations = false;
        bool frameGroups = false;
        bool isDefault = false;
    };

    struct SavedClientsLoadResult {
        bool ok = false;
        std::vector<ClientProfileRecord> profiles;
    };

    struct LegacyMigrationResult {
        std::vector<ClientProfileRecord> migratedProfiles;
        bool removedLegacyClientsKey = false;
    };

    [[nodiscard]] std::vector<ClientProfileRecord> ParseCatalogFromToml(std::istream& in, std::string_view sourceLabel = "clients.toml");
    [[nodiscard]] std::vector<ClientProfileRecord> LoadCatalogFromFile(const std::filesystem::path& path);

    [[nodiscard]] std::vector<ClientProfileRecord>
    ParseSavedClientsFromToml(std::istream& in, std::string_view sourceLabel = "saved_clients.toml");
    [[nodiscard]] SavedClientsLoadResult LoadSavedClientsFromFile(const std::filesystem::path& path);

    struct SavedFileBackup {
        bool existed = false;
        std::string contents;
    };

    /// Captures the on-disk state of `path` prior to writing; returns std::nullopt if reading an existing file fails.
    [[nodiscard]] std::optional<SavedFileBackup> CaptureSavedFileBackup(const std::filesystem::path& path);

    /// Restores a previously captured backup atomically, or removes `path` if it did not exist prior to saving.
    [[nodiscard]] bool RestoreSavedFileBackup(const std::filesystem::path& path, const SavedFileBackup& backup);

    [[nodiscard]] toml::table SerializeSavedClientsToToml(std::span<const ClientProfileRecord> records);
    [[nodiscard]] bool SaveSavedClientsToFile(const std::filesystem::path& path, std::span<const ClientProfileRecord> records);

    /// Migrates only configured (non-empty clientPath) legacy [[clients]] entries from config.toml,
    /// hydrating missing metadata from `catalog` by name, and strips "clients" from `configTable`.
    [[nodiscard]] LegacyMigrationResult
    MigrateLegacyClientsFromConfigToml(toml::table& configTable, std::span<const ClientProfileRecord> catalog);

    [[nodiscard]] std::optional<ClientProfileRecord>
    FindCatalogTemplate(std::span<const ClientProfileRecord> catalog, std::string_view name);

    struct StagedClientProfiles {
        std::vector<ClientProfileRecord> records;
        int defaultProtocolId = 0;
    };

    /// Builds staged persistence records from UI drafts before mutating global registry or disk files.
    [[nodiscard]] StagedClientProfiles StageProfileRecordsFromDrafts(std::span<const ClientConfigDraft> drafts);

} // namespace rme::app::client_config
