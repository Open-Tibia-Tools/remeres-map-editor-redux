// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "item_definitions/core/item_definition_types.h"

namespace rme::app::client_config {

    enum class DataSourceKind : uint8_t {
        Otb = 0,
        Srv = 1,
        Dat = 2,
        Proto = 3,
    };

    enum class FieldVisualState : uint8_t {
        None = 0,
        GuidedPulsing = 1,
        UnsavedPulsing = 2,
        SavedGreen = 3,
    };

    /// Pure POD mirror of ClientAssetDetectionResult free of any wxWidgets headers.
    struct DetectedClientAssets {
        std::optional<std::string> metadataFileName;
        std::optional<std::string> spritesFileName;
        std::optional<uint32_t> datSignature;
        std::optional<uint32_t> sprSignature;
        std::optional<bool> transparency;
        std::optional<bool> extended;
        std::optional<bool> frameDurations;
        std::optional<bool> frameGroups;
        std::vector<std::string> warnings;
    };

    /// Isolated transactional draft representing one ClientVersion in the UI.
    /// Global ClientVersion objects are never mutated until Apply or Save.
    struct ClientConfigDraft {
        uint64_t draftId = 0;
        std::string originalName;
        bool existedInRegistry = false;
        bool sessionAdded = false;
        bool dirty = false;
        bool isNewWorkflow = false;
        bool dataDirUserOverwritten = false;
        bool itemsDbUserOverwritten = false;

        ItemDefinitionMode definitionMode = ItemDefinitionMode::DatOtb;
        uint32_t version = 0;
        std::string name;
        std::string baseTemplate;
        std::string description;

        std::string clientPath;
        std::string dataDirectory;
        std::string metadataFile;
        std::string spritesFile;
        std::string itemsDbPath; // Custom or derived items.otb path (persisted when configured)

        uint32_t otbId = 0;
        uint32_t otbMajor = 0;
        std::vector<int> otbmVersions; // 1-based OTBM versions (1..5)

        uint32_t datSignature = 0;
        uint32_t sprSignature = 0;

        bool transparency = false;
        bool extended = false;
        bool frameDurations = false;
        bool frameGroups = false;
        bool isDefault = false;

        std::unordered_map<std::string, FieldVisualState> fieldStates;

        [[nodiscard]] bool isProtobuf() const noexcept
        {
            return definitionMode == ItemDefinitionMode::ProtobufOnly || definitionMode == ItemDefinitionMode::ProtobufOtb;
        }

        [[nodiscard]] bool hasConfiguredPath() const noexcept
        {
            return !clientPath.empty();
        }
    };

    struct ClientAssetResolveRequest {
        std::string rawClientPath;
        std::string rawDataDir;
        std::string rawMetadataFile;
        std::string rawSpritesFile;
        std::string fallbackDataDir;
        std::string fallbackMetadataFile;
        std::string fallbackSpritesFile;
        uint32_t clientVersion = 0;
        DataSourceKind dataSource = DataSourceKind::Otb;
        bool preserveProtobufOtb = false;
        std::filesystem::path appDir;
        std::filesystem::path dataRootDir;
        std::optional<DetectedClientAssets> detected;
    };

    struct ClientAssetResolveResult {
        bool valid = false;
        bool isError = false;
        std::string statusMessage;

        std::string resolvedClientPath;
        std::string resolvedDataDir;
        std::string resolvedMetadataFile;
        std::string resolvedSpritesFile;
        std::string resolvedItemsDb;
        bool itemsDbFromClientPath = false;

        std::optional<uint32_t> datSignature;
        std::optional<uint32_t> sprSignature;
        std::optional<bool> transparency;
        std::optional<bool> extended;
        std::optional<bool> frameDurations;
        std::optional<bool> frameGroups;
    };

    struct ClientValidationResult {
        bool valid = true;
        std::optional<size_t> invalidIndex;
        std::string title;
        std::string message;
    };

    /// Snapshot of the asset configuration that VersionManager actually loaded into memory.
    struct LoadedClientAssetSnapshot {
        std::string versionId;
        std::string clientPath;
        std::string dataDirectory;
        std::string metadataFile;
        std::string spritesFile;
        std::string itemsDbFile;
        ItemDefinitionMode definitionMode = ItemDefinitionMode::DatOtb;
        DatFormat datFormat = DAT_FORMAT_UNKNOWN;
        bool transparency = false;
        bool extended = false;
        bool frameDurations = false;
        bool frameGroups = false;
    };

    struct VersionComboEntry {
        uint32_t version = 0;
        std::string templateName;
        bool isCustomAction = false;
        bool isPlaceholder = false;
    };

    struct VersionComboResolution {
        std::vector<VersionComboEntry> entries;
        int selectedIndex = -1;
    };

} // namespace rme::app::client_config
