// SPDX-License-Identifier: MIT
#include "app/client_config/saved_clients_store.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <fstream>
#include <unordered_set>

#include "app/client_config/client_asset_resolver.h"

namespace rme::app::client_config {

    namespace {

        uint32_t ParseHexNode(const toml::node_view<const toml::node>& node)
        {
            if (node.is_string()) {
                std::string s = node.as_string()->get();
                if (s.starts_with("0x") || s.starts_with("0X")) {
                    s = s.substr(2);
                }
                uint32_t val = 0;
                const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val, 16);
                return (ec == std::errc() && ptr == s.data() + s.size()) ? val : 0u;
            }
            if (node.is_integer()) {
                return static_cast<uint32_t>(node.as_integer()->get());
            }
            return 0u;
        }

        std::string TrimUtf8(std::string_view raw)
        {
            const auto first = raw.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) {
                return {};
            }
            const auto last = raw.find_last_not_of(" \t\r\n");
            return std::string(raw.substr(first, last - first + 1));
        }

        std::vector<ClientProfileRecord> ParseRecordsArray(const toml::table& root, bool preserveEmptyClientPath)
        {
            std::vector<ClientProfileRecord> records;
            const auto* clients = root["clients"].as_array();
            if (!clients) {
                return records;
            }

            bool seenDefault = false;
            for (const auto& elem : *clients) {
                const auto* tbl = elem.as_table();
                if (!tbl) {
                    continue;
                }

                ClientProfileRecord rec;
                rec.name = TrimUtf8((*tbl)["name"].value_or(std::string()));
                if (rec.name.empty()) {
                    continue;
                }

                rec.baseTemplate = TrimUtf8((*tbl)["baseTemplate"].value_or(std::string()));
                rec.version = static_cast<uint32_t>(std::max<int64_t>(0, (*tbl)["version"].value_or<int64_t>(0)));
                rec.otbId = static_cast<uint32_t>(std::max<int64_t>(0, (*tbl)["otbId"].value_or<int64_t>(0)));
                rec.otbMajor = static_cast<uint32_t>(std::max<int64_t>(0, (*tbl)["otbMajor"].value_or<int64_t>(0)));
                rec.description = (*tbl)["description"].value_or(std::string());
                rec.dataDirectory = (*tbl)["dataDirectory"].value_or(std::string());
                rec.clientPath = TrimUtf8((*tbl)["clientPath"].value_or(std::string()));
                rec.itemsDbFile = TrimUtf8((*tbl)["itemsDbFile"].value_or(std::string()));

                if (!preserveEmptyClientPath) {
                    rec.baseTemplate = rec.name;
                    rec.clientPath.clear();
                    rec.itemsDbFile.clear();
                }

                const std::string cfgType = (*tbl)["configType"].value_or(std::string("dat_otb"));
                rec.definitionMode = parseItemDefinitionMode(cfgType).value_or(ItemDefinitionMode::DatOtb);

                if (const auto* otbmArr = (*tbl)["otbmVersions"].as_array()) {
                    for (const auto& v : *otbmArr) {
                        if (const auto ver = v.value<int64_t>(); ver.has_value() && *ver >= 1 && *ver <= 5) {
                            rec.otbmVersions.push_back(static_cast<int>(*ver));
                        }
                    }
                }

                rec.datSignature = ParseHexNode((*tbl)["datSignature"]);
                rec.sprSignature = ParseHexNode((*tbl)["sprSignature"]);
                rec.metadataFile = (*tbl)["metadataFile"].value_or(
                    (rec.definitionMode == ItemDefinitionMode::ProtobufOnly || rec.definitionMode == ItemDefinitionMode::ProtobufOtb)
                        ? std::string("appearances.dat")
                        : std::string("Tibia.dat")
                );
                rec.spritesFile = (*tbl)["spritesFile"].value_or(
                    (rec.definitionMode == ItemDefinitionMode::ProtobufOnly || rec.definitionMode == ItemDefinitionMode::ProtobufOtb)
                        ? std::string("catalog-content.json")
                        : std::string("Tibia.spr")
                );

                rec.transparency = (*tbl)["transparency"].value_or(rec.version >= 1010);
                rec.extended = (*tbl)["extended"].value_or(rec.version >= 860);
                rec.frameDurations = (*tbl)["frameDurations"].value_or(rec.version >= 1050);
                rec.frameGroups = (*tbl)["frameGroups"].value_or(rec.version >= 1057);

                const bool requestedDefault = (*tbl)["default"].value_or(false);
                if (requestedDefault && !seenDefault) {
                    rec.isDefault = true;
                    seenDefault = true;
                }

                records.push_back(std::move(rec));
            }
            return records;
        }

    } // namespace

    std::vector<ClientProfileRecord> ParseCatalogFromToml(std::istream& in, std::string_view sourceLabel)
    {
        try {
            const toml::table root = toml::parse(in, sourceLabel);
            return ParseRecordsArray(root, false);
        } catch (const toml::parse_error&) {
            return {};
        }
    }

    std::vector<ClientProfileRecord> LoadCatalogFromFile(const std::filesystem::path& path)
    {
        std::error_code ec;
        if (path.empty() || !std::filesystem::exists(path, ec)) {
            return {};
        }
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) {
            return {};
        }
        return ParseCatalogFromToml(in, ToNativePathString(path));
    }

    std::vector<ClientProfileRecord> ParseSavedClientsFromToml(std::istream& in, std::string_view sourceLabel)
    {
        try {
            const toml::table root = toml::parse(in, sourceLabel);
            return ParseRecordsArray(root, true);
        } catch (const toml::parse_error&) {
            return {};
        }
    }

    SavedClientsLoadResult LoadSavedClientsFromFile(const std::filesystem::path& path)
    {
        SavedClientsLoadResult result;
        std::error_code ec;
        if (path.empty()) {
            return result;
        }
        if (!std::filesystem::exists(path, ec)) {
            if (!ec) {
                result.ok = true;
            }
            return result;
        }
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) {
            return result;
        }
        try {
            const toml::table root = toml::parse(in, ToNativePathString(path));
            result.profiles = ParseRecordsArray(root, true);
            result.ok = true;
            return result;
        } catch (const toml::parse_error&) {
            return {};
        }
    }

    toml::table SerializeSavedClientsToToml(std::span<const ClientProfileRecord> records)
    {
        toml::table root;
        toml::array arr;

        bool seenDefault = false;
        for (const auto& rec : records) {
            if (rec.name.empty()) {
                continue;
            }
            toml::table obj;
            obj.insert_or_assign("name", rec.name);
            if (!rec.baseTemplate.empty()) {
                obj.insert_or_assign("baseTemplate", rec.baseTemplate);
            }
            obj.insert_or_assign("version", static_cast<int64_t>(rec.version));
            obj.insert_or_assign("otbId", static_cast<int64_t>(rec.otbId));
            obj.insert_or_assign("otbMajor", static_cast<int64_t>(rec.otbMajor));
            obj.insert_or_assign("description", rec.description);
            obj.insert_or_assign("configType", toString(rec.definitionMode));
            obj.insert_or_assign("metadataFile", rec.metadataFile);
            obj.insert_or_assign("spritesFile", rec.spritesFile);
            obj.insert_or_assign("dataDirectory", rec.dataDirectory);
            obj.insert_or_assign("clientPath", rec.clientPath);
            if (!rec.itemsDbFile.empty()) {
                obj.insert_or_assign("itemsDbFile", rec.itemsDbFile);
            }
            obj.insert_or_assign("datSignature", std::format("{:X}", rec.datSignature));
            obj.insert_or_assign("sprSignature", std::format("{:X}", rec.sprSignature));
            obj.insert_or_assign("transparency", rec.transparency);
            obj.insert_or_assign("extended", rec.extended);
            obj.insert_or_assign("frameDurations", rec.frameDurations);
            obj.insert_or_assign("frameGroups", rec.frameGroups);

            toml::array otbmArr;
            for (int v : rec.otbmVersions) {
                if (v >= 1 && v <= 5) {
                    otbmArr.push_back(static_cast<int64_t>(v));
                }
            }
            obj.insert_or_assign("otbmVersions", std::move(otbmArr));

            const bool markDefault = rec.isDefault && !seenDefault;
            if (markDefault) {
                seenDefault = true;
            }
            obj.insert_or_assign("default", markDefault);

            arr.push_back(std::move(obj));
        }

        root.insert_or_assign("clients", std::move(arr));
        return root;
    }

    bool SaveSavedClientsToFile(const std::filesystem::path& path, std::span<const ClientProfileRecord> records)
    {
        if (path.empty()) {
            return false;
        }
        std::error_code ec;
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path(), ec);
            if (ec) {
                return false;
            }
        }

        const toml::table doc = SerializeSavedClientsToToml(records);
        const std::filesystem::path tmpPath = path.parent_path() / (path.filename().string() + ".tmp");

        {
            std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
            if (!out.is_open()) {
                return false;
            }
            out << doc << '\n';
            out.flush();
            out.close();
            if (!out.good()) {
                std::error_code removeEc;
                std::filesystem::remove(tmpPath, removeEc);
                return false;
            }
        }

        std::filesystem::rename(tmpPath, path, ec);
        if (ec) {
            std::error_code removeEc;
            std::filesystem::remove(tmpPath, removeEc);
            return false;
        }
        return true;
    }

    std::optional<SavedFileBackup> CaptureSavedFileBackup(const std::filesystem::path& path)
    {
        if (path.empty()) {
            return std::nullopt;
        }
        std::error_code ec;
        const bool exists = std::filesystem::exists(path, ec);
        if (ec) {
            return std::nullopt;
        }
        if (!exists) {
            return SavedFileBackup {.existed = false, .contents = {}};
        }

        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in.is_open()) {
            return std::nullopt;
        }
        const std::ifstream::pos_type endPos = in.tellg();
        if (endPos < 0) {
            return std::nullopt;
        }
        SavedFileBackup backup {.existed = true, .contents = {}};
        backup.contents.resize(static_cast<size_t>(endPos));
        in.seekg(0, std::ios::beg);
        if (!backup.contents.empty()) {
            in.read(backup.contents.data(), static_cast<std::streamsize>(backup.contents.size()));
            if (!in.good() && !in.eof()) {
                return std::nullopt;
            }
            if (static_cast<size_t>(in.gcount()) != backup.contents.size()) {
                return std::nullopt;
            }
        }
        return backup;
    }

    bool RestoreSavedFileBackup(const std::filesystem::path& path, const SavedFileBackup& backup)
    {
        if (path.empty()) {
            return false;
        }
        std::error_code ec;
        if (!backup.existed) {
            std::filesystem::remove(path, ec);
            if (ec) {
                return false;
            }
            std::error_code existsEc;
            return !std::filesystem::exists(path, existsEc) && !existsEc;
        }

        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path(), ec);
            if (ec) {
                return false;
            }
        }

        const std::filesystem::path tmpPath = path.parent_path() / (path.filename().string() + ".tmp");
        {
            std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
            if (!out.is_open()) {
                return false;
            }
            if (!backup.contents.empty()) {
                out.write(backup.contents.data(), static_cast<std::streamsize>(backup.contents.size()));
            }
            out.flush();
            out.close();
            if (!out.good()) {
                std::error_code removeEc;
                std::filesystem::remove(tmpPath, removeEc);
                return false;
            }
        }

        std::filesystem::rename(tmpPath, path, ec);
        if (ec) {
            std::error_code removeEc;
            std::filesystem::remove(tmpPath, removeEc);
            return false;
        }
        return true;
    }

    LegacyMigrationResult MigrateLegacyClientsFromConfigToml(toml::table& configTable, std::span<const ClientProfileRecord> catalog)
    {
        LegacyMigrationResult result;
        const auto* legacyArr = configTable["clients"].as_array();
        if (!legacyArr) {
            return result;
        }

        std::unordered_set<std::string> seenNames;
        bool seenDefault = false;

        for (const auto& elem : *legacyArr) {
            const auto* tbl = elem.as_table();
            if (!tbl) {
                continue;
            }
            const std::string name = TrimUtf8((*tbl)["name"].value_or(std::string()));
            const std::string clientPath = TrimUtf8((*tbl)["clientPath"].value_or(std::string()));
            // Ignore unconfigured template placeholders stored in old config.toml files.
            if (name.empty() || clientPath.empty() || !seenNames.insert(name).second) {
                continue;
            }

            ClientProfileRecord rec;
            if (const auto tpl = FindCatalogTemplate(catalog, name)) {
                rec = *tpl;
            } else {
                rec.name = name;
                rec.otbmVersions = {4};
                rec.metadataFile = "Tibia.dat";
                rec.spritesFile = "Tibia.spr";
            }

            rec.clientPath = clientPath;
            rec.itemsDbFile = TrimUtf8((*tbl)["itemsDbFile"].value_or(std::string()));
            const bool requestedDefault = (*tbl)["default"].value_or(false);
            if (requestedDefault && !seenDefault) {
                rec.isDefault = true;
                seenDefault = true;
            } else {
                rec.isDefault = false;
            }

            result.migratedProfiles.push_back(std::move(rec));
        }

        if (!result.migratedProfiles.empty() && !seenDefault) {
            result.migratedProfiles.front().isDefault = true;
        }

        configTable.erase("clients");
        result.removedLegacyClientsKey = true;
        return result;
    }

    std::optional<ClientProfileRecord> FindCatalogTemplate(std::span<const ClientProfileRecord> catalog, std::string_view name)
    {
        for (const auto& tpl : catalog) {
            if (tpl.name == name) {
                return tpl;
            }
        }
        return std::nullopt;
    }

    StagedClientProfiles StageProfileRecordsFromDrafts(std::span<const ClientConfigDraft> drafts)
    {
        StagedClientProfiles staged;
        staged.records.reserve(drafts.size());

        std::optional<size_t> defaultIndex;
        for (size_t i = 0; i < drafts.size(); ++i) {
            const auto& d = drafts[i];
            ClientProfileRecord rec;
            rec.name = d.name;
            rec.baseTemplate = d.baseTemplate;
            rec.version = d.version;
            rec.otbId = d.otbId;
            rec.otbMajor = d.otbMajor;
            rec.description = d.description;
            rec.definitionMode = d.definitionMode;
            rec.metadataFile = d.metadataFile;
            rec.spritesFile = d.spritesFile;
            const bool noOtb = (d.definitionMode == ItemDefinitionMode::DatOnly || d.definitionMode == ItemDefinitionMode::ProtobufOnly);
            rec.itemsDbFile = noOtb ? std::string() : d.itemsDbPath;
            rec.dataDirectory = d.dataDirectory;
            rec.clientPath = d.clientPath;
            rec.datSignature = d.datSignature;
            rec.sprSignature = d.sprSignature;
            rec.transparency = d.transparency;
            rec.extended = d.extended;
            rec.frameDurations = d.frameDurations;
            rec.frameGroups = d.frameGroups;
            for (const int ver : d.otbmVersions) {
                if (ver >= 1 && ver <= 5) {
                    rec.otbmVersions.push_back(ver);
                }
            }
            if (rec.otbmVersions.empty()) {
                rec.otbmVersions.push_back(4);
            }
            if (d.isDefault) {
                defaultIndex = i;
                staged.defaultProtocolId = static_cast<int>(d.otbId);
            }
            staged.records.push_back(std::move(rec));
        }

        if (defaultIndex.has_value()) {
            staged.records[*defaultIndex].isDefault = true;
        }
        return staged;
    }

} // namespace rme::app::client_config
