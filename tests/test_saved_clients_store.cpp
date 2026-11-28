// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <sstream>
#include <system_error>

#include "app/client_config/saved_clients_store.h"

namespace {

    using namespace rme::app::client_config;

    struct ScopedTempDir {
        std::filesystem::path root;

        ScopedTempDir()
        {
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            root = std::filesystem::temp_directory_path() / ("rme_test_saved_clients_" + std::to_string(stamp));
            std::filesystem::create_directories(root);
        }

        ~ScopedTempDir()
        {
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
        }
    };

    constexpr const char* kSampleCatalogToml = R"(
[[clients]]
configType = 'dat_otb'
datSignature = '439D5A33'
dataDirectory = '760'
description = 'Tibia 7.6'
extended = false
frameDurations = false
frameGroups = false
metadataFile = 'Tibia.dat'
name = '7.6'
otbId = 3
otbMajor = 1
otbmVersions = [ 1 ]
sprSignature = '439852BE'
spritesFile = 'Tibia.spr'
transparency = false
version = 760

[[clients]]
configType = 'protobuf_only'
datSignature = '0'
dataDirectory = '1525'
description = 'Tibia 15.25'
extended = true
frameDurations = true
frameGroups = true
metadataFile = 'appearances.dat'
name = '15.25'
otbId = 4
otbMajor = 4
otbmVersions = [ 5, 4, 3 ]
sprSignature = '0'
spritesFile = 'catalog-content.json'
transparency = true
version = 1525
)";

} // namespace

TEST_CASE("SavedClientsStore parses read-only catalog templates and round-trips saved_clients.toml", "[client_config][saved_clients]")
{
    std::istringstream catalogStream(kSampleCatalogToml);
    const auto catalog = ParseCatalogFromToml(catalogStream);
    REQUIRE(catalog.size() == 2u);
    REQUIRE(catalog[0].name == "7.6");
    REQUIRE(catalog[0].clientPath.empty());
    REQUIRE(catalog[0].datSignature == 0x439D5A33u);
    REQUIRE(catalog[1].name == "15.25");
    REQUIRE(catalog[1].definitionMode == ItemDefinitionMode::ProtobufOnly);
    REQUIRE(catalog[1].otbmVersions == std::vector<int> {5, 4, 3});

    ScopedTempDir temp;
    const auto savedPath = temp.root / "user" / "saved_clients.toml";

    ClientProfileRecord customProfile;
    customProfile.name = "1530 Custom";
    customProfile.baseTemplate = "15.25";
    customProfile.version = 1530;
    customProfile.description = "Custom 1530";
    customProfile.definitionMode = ItemDefinitionMode::ProtobufOnly;
    customProfile.metadataFile = "assets/appearances-123.dat";
    customProfile.spritesFile = "assets/catalog-content.json";
    customProfile.dataDirectory = "C:\\CustomBrushes\\1530";
    customProfile.clientPath = "C:\\Clients\\tibia-1530";
    customProfile.otbmVersions = {5, 4};
    customProfile.transparency = true;
    customProfile.extended = true;
    customProfile.frameDurations = true;
    customProfile.frameGroups = true;
    customProfile.isDefault = true;

    ClientProfileRecord emptyPathProfile;
    emptyPathProfile.name = "Draft Without Path";
    emptyPathProfile.version = 760;
    emptyPathProfile.definitionMode = ItemDefinitionMode::DatOtb;
    emptyPathProfile.metadataFile = "Tibia.dat";
    emptyPathProfile.spritesFile = "Tibia.spr";
    emptyPathProfile.isDefault = false;

    const std::vector<ClientProfileRecord> toSave = {customProfile, emptyPathProfile};
    REQUIRE(SaveSavedClientsToFile(savedPath, toSave));
    REQUIRE(std::filesystem::exists(savedPath));

    const auto loaded = LoadSavedClientsFromFile(savedPath);
    REQUIRE(loaded.size() == 2u);

    REQUIRE(loaded[0].name == "1530 Custom");
    REQUIRE(loaded[0].baseTemplate == "15.25");
    REQUIRE(loaded[0].version == 1530u);
    REQUIRE(loaded[0].metadataFile == "assets/appearances-123.dat");
    REQUIRE(loaded[0].spritesFile == "assets/catalog-content.json");
    REQUIRE(loaded[0].dataDirectory == "C:\\CustomBrushes\\1530");
    REQUIRE(loaded[0].clientPath == "C:\\Clients\\tibia-1530");
    REQUIRE(loaded[0].isDefault == true);

    // Profiles saved with empty clientPath are preserved and never silently dropped.
    REQUIRE(loaded[1].name == "Draft Without Path");
    REQUIRE(loaded[1].clientPath.empty());
    REQUIRE(loaded[1].isDefault == false);
}

TEST_CASE("MigrateLegacyClientsFromConfigToml migrates only configured entries and cleans config", "[client_config][saved_clients]")
{
    std::istringstream catalogStream(kSampleCatalogToml);
    const auto catalog = ParseCatalogFromToml(catalogStream);

    toml::table legacyConfig = toml::parse(R"(
[General]
welcome_dialog = true

[[clients]]
name = '7.4'
clientPath = ''
default = true

[[clients]]
name = '7.6'
clientPath = 'C:\Clients\Tibia760\'
default = false

[[clients]]
name = '15.25'
clientPath = 'C:\Clients\Tibia1525\'
default = true

[[clients]]
name = 'UnknownCustom'
clientPath = 'D:\Custom\OldClient'
default = false
)");

    const auto migrated = MigrateLegacyClientsFromConfigToml(legacyConfig, catalog);
    REQUIRE(migrated.removedLegacyClientsKey);
    REQUIRE_FALSE(legacyConfig.contains("clients"));
    REQUIRE(legacyConfig["General"]["welcome_dialog"].value_or(false) == true);

    REQUIRE(migrated.migratedProfiles.size() == 3u);
    REQUIRE(migrated.migratedProfiles[0].name == "7.6");
    REQUIRE(migrated.migratedProfiles[0].version == 760u);
    REQUIRE(migrated.migratedProfiles[0].otbId == 3u);
    REQUIRE(migrated.migratedProfiles[0].isDefault == false);

    REQUIRE(migrated.migratedProfiles[1].name == "15.25");
    REQUIRE(migrated.migratedProfiles[1].definitionMode == ItemDefinitionMode::ProtobufOnly);
    REQUIRE(migrated.migratedProfiles[1].isDefault == true);

    REQUIRE(migrated.migratedProfiles[2].name == "UnknownCustom");
    REQUIRE(migrated.migratedProfiles[2].clientPath == "D:\\Custom\\OldClient");
}
