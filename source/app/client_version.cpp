//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include <charconv>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>
#include <toml++/toml.h>

#include "app/settings.h"
#include "io/filehandle.h"

#include "ui/gui.h"

#include "app/client_asset_detector.h"
#include "app/client_config/client_version_selector.h"
#include "app/client_config/saved_clients_store.h"
#include "app/client_version.h"
#include "ui/dialog_util.h"
#include "util/file_system.h"
#include <format>

#include <wx/dir.h>
#include <wx/filename.h>

// Static methods to load/save

ClientVersion::VersionList ClientVersion::client_versions;
ClientVersion::VersionList ClientVersion::template_versions;
ClientVersion* ClientVersion::latest_version = nullptr;

namespace {

    std::unique_ptr<ClientVersion> BuildClientVersionFromRecord(const rme::app::client_config::ClientProfileRecord& rec)
    {
        OtbVersion otb;
        otb.name = rec.name;
        otb.id = static_cast<OtbVersionID>(rec.otbId);
        otb.format_version = static_cast<OtbFormatVersion>(rec.otbMajor);

        auto cv = std::make_unique<ClientVersion>(otb, rec.name, wxstr(rec.dataDirectory));
        cv->setVersion(rec.version);
        cv->setBaseTemplate(rec.baseTemplate);
        cv->setDescription(rec.description);
        cv->setConfigType(toString(rec.definitionMode));

        std::vector<MapVersionID> mapVers;
        for (int ver : rec.otbmVersions) {
            if (ver >= 1 && ver <= 5) {
                mapVers.push_back(static_cast<MapVersionID>(ver - 1));
            }
        }
        cv->setMapVersionsSupported(mapVers);

        cv->setClientData(rec.datSignature, rec.sprSignature, ClientVersion::getDatFormatForVersion(static_cast<int>(rec.version)));
        cv->setMetadataFile(rec.metadataFile);
        cv->setSpritesFile(rec.spritesFile);
        cv->setItemsDbFile(rec.itemsDbFile);
        cv->setTransparent(rec.transparency);
        cv->setExtended(rec.extended);
        cv->setFrameDurations(rec.frameDurations);
        cv->setFrameGroups(rec.frameGroups);
        cv->setVisible(true);

        if (!rec.clientPath.empty()) {
            cv->setClientPath(FileName::DirName(wxstr(rec.clientPath)));
        }
        cv->clearDirty();
        cv->backup();
        return cv;
    }

    rme::app::client_config::ClientProfileRecord ToClientProfileRecord(const ClientVersion& cv, const ClientVersion* latest)
    {
        rme::app::client_config::ClientProfileRecord rec;
        rec.name = cv.getName();
        rec.baseTemplate = cv.getBaseTemplate();
        rec.version = cv.getVersion();
        rec.otbId = cv.getOtbId();
        rec.otbMajor = cv.getOtbMajor();
        rec.description = cv.getDescription();
        rec.definitionMode = cv.getItemDefinitionMode();
        rec.metadataFile = cv.getMetadataFile();
        rec.spritesFile = cv.getSpritesFile();
        rec.itemsDbFile = cv.getItemsDbFile();
        rec.dataDirectory = cv.getDataDirectory();
        rec.datSignature = cv.getDatSignature();
        rec.sprSignature = cv.getSprSignature();
        rec.transparency = cv.isTransparent();
        rec.extended = cv.isExtended();
        rec.frameDurations = cv.hasFrameDurations();
        rec.frameGroups = cv.hasFrameGroups();
        rec.isDefault = (&cv == latest);

        for (auto v : cv.getMapVersionsSupported()) {
            rec.otbmVersions.push_back(static_cast<int>(v) + 1);
        }

        wxFileName cp = cv.getClientPath();
        if (cp.IsOk() && !cp.GetFullPath().IsEmpty()) {
            cp.Normalize();
            rec.clientPath = nstr(cp.GetFullPath());
        }
        return rec;
    }

    std::vector<rme::app::client_config::ClientVersionCandidate> ToCandidates(const std::vector<std::unique_ptr<ClientVersion>>& list)
    {
        std::vector<rme::app::client_config::ClientVersionCandidate> candidates;
        candidates.reserve(list.size());
        for (const auto& entry : list) {
            if (!entry) {
                candidates.push_back(rme::app::client_config::ClientVersionCandidate {.visible = false});
                continue;
            }
            candidates.push_back(rme::app::client_config::ClientVersionCandidate {
                .id = entry->getName(),
                .otbMajor = entry->getOtbMajor(),
                .otbId = static_cast<uint32_t>(entry->getOtbId()),
                .visible = entry->isVisible(),
                .hasConfiguredPath = entry->hasConfiguredClientPath(),
            });
        }
        return candidates;
    }

    ClientVersion* FindMatchingItemsVersion(const std::vector<std::unique_ptr<ClientVersion>>& list, uint32_t major, uint32_t minor)
    {
        const auto candidates = ToCandidates(list);
        if (const auto idx = rme::app::client_config::FindMatchingItemsVersionIndex(candidates, major, minor)) {
            return list[*idx].get();
        }
        return nullptr;
    }

    ClientVersion*
    FindBestMatchInList(const std::vector<std::unique_ptr<ClientVersion>>& list, OtbVersionID id, const ClientVersion* preferred)
    {
        const auto candidates = ToCandidates(list);
        const std::string_view preferredId = preferred ? std::string_view(preferred->getName()) : std::string_view {};
        if (const auto idx = rme::app::client_config::FindBestMatchVersionIndex(candidates, static_cast<uint32_t>(id), preferredId)) {
            return list[*idx].get();
        }
        return nullptr;
    }

} // namespace

void ClientVersion::loadVersions()
{
    ClientVersion::unloadVersions();

    loadVersionsFromTOML("clients.toml");

    std::vector<rme::app::client_config::ClientProfileRecord> catalogRecords;
    catalogRecords.reserve(template_versions.size());
    for (const auto& tpl : template_versions) {
        catalogRecords.push_back(ToClientProfileRecord(*tpl, nullptr));
    }

    std::error_code ec;
    const auto savedPath = FileSystem::GetSavedClientsFilePath();
    std::vector<rme::app::client_config::ClientProfileRecord> savedRecords;

    if (!savedPath.empty() && std::filesystem::exists(savedPath, ec)) {
        const auto loadRes = rme::app::client_config::LoadSavedClientsFromFile(savedPath);
        if (loadRes.ok) {
            savedRecords = std::move(loadRes.profiles);
            if (g_settings.getTable().contains("clients")) {
                g_settings.getTable().erase("clients");
                g_settings.save();
            }
        } else {
            spdlog::error("Failed to parse saved_clients.toml; preserving legacy config.toml entries.");
        }
    } else if (g_settings.getTable().contains("clients")) {
        toml::table scratch;
        if (const auto* legacyArr = g_settings.getTable()["clients"].as_array()) {
            scratch.insert_or_assign("clients", *legacyArr);
        }
        auto migration = rme::app::client_config::MigrateLegacyClientsFromConfigToml(scratch, catalogRecords);
        savedRecords = std::move(migration.migratedProfiles);
        if (rme::app::client_config::SaveSavedClientsToFile(FileSystem::GetSavedClientsSavePath(), savedRecords)) {
            if (migration.removedLegacyClientsKey) {
                g_settings.getTable().erase("clients");
                g_settings.save();
            }
        } else {
            wxLogError("Failed to migrate clients to saved_clients.toml; preserving legacy config.toml entries.");
        }
    }

    for (const auto& rec : savedRecords) {
        auto cv = BuildClientVersionFromRecord(rec);
        ClientVersion* rawPtr = cv.get();
        client_versions.push_back(std::move(cv));
        if (rec.isDefault && !latest_version) {
            latest_version = rawPtr;
        }
    }

    if (!latest_version && !client_versions.empty()) {
        latest_version = client_versions.front().get();
    }
}

void ClientVersion::loadVersionsFromTOML(const std::string& configName)
{
    wxFileName file_to_load;

    wxFileName exec_dir_client_toml;
    exec_dir_client_toml.Assign(FileSystem::GetExecDirectory());
    exec_dir_client_toml.SetFullName(configName);

    wxFileName data_dir_client_toml;
    data_dir_client_toml.Assign(FileSystem::GetDataDirectory());
    data_dir_client_toml.SetFullName(configName);

    wxFileName work_dir_client_toml;
    work_dir_client_toml.Assign(FileSystem::GetFoundDataDirectory());
    work_dir_client_toml.SetFullName(configName);

    file_to_load = data_dir_client_toml;
    if (!file_to_load.FileExists()) {
        file_to_load = exec_dir_client_toml;
        if (!file_to_load.FileExists()) {
            file_to_load = work_dir_client_toml;
            if (!file_to_load.FileExists()) {
                file_to_load.Clear();
            }
        }
    }

    if (!file_to_load.FileExists()) {
        return;
    }

    const std::filesystem::path catalogPath(file_to_load.GetFullPath().ToStdWstring());
    const auto records = rme::app::client_config::LoadCatalogFromFile(catalogPath);
    for (const auto& rec : records) {
        template_versions.push_back(BuildClientVersionFromRecord(rec));
    }
}

void ClientVersion::unloadVersions()
{
    client_versions.clear();
    template_versions.clear();
    latest_version = nullptr;
}

void ClientVersion::addVersion(std::unique_ptr<ClientVersion> version)
{
    client_versions.push_back(std::move(version));
}

void ClientVersion::removeVersion(const ClientVersionID& id)
{
    if (latest_version && latest_version->getName() == id) {
        latest_version = nullptr;
    }
    std::erase_if(client_versions, [&](const auto& cv) { return cv->getName() == id; });
}

DatFormat ClientVersion::getDatFormatForVersion(int version)
{
    // Using a map makes this more data-driven and easier to maintain.
    static const std::map<int, DatFormat, std::greater<int>> version_to_format = {
        {1057, DAT_FORMAT_1057}, {1050, DAT_FORMAT_1050}, {1010, DAT_FORMAT_1010}, {960, DAT_FORMAT_96},
        {860, DAT_FORMAT_86},    {780, DAT_FORMAT_78},    {750, DAT_FORMAT_755},   {710, DAT_FORMAT_74},
    };

    auto it = version_to_format.lower_bound(version);
    if (it != version_to_format.end()) {
        return it->second;
    }

    return DAT_FORMAT_UNKNOWN;
}

bool ClientVersion::isDefaultPath() const
{
    wxFileName clientPath = getClientPath();
    wxFileName dataPath = getDataPath();

    // Normalize both to ensure matching comparison and clean strings
    clientPath.Normalize();
    dataPath.Normalize();

    return clientPath.GetFullPath() == dataPath.GetFullPath();
}

std::vector<rme::app::client_config::ClientProfileRecord> ClientVersion::exportProfileRecords()
{
    std::vector<rme::app::client_config::ClientProfileRecord> records;
    records.reserve(client_versions.size());
    for (const auto& version : client_versions) {
        if (version) {
            records.push_back(ToClientProfileRecord(*version, latest_version));
        }
    }
    return records;
}

bool ClientVersion::saveProfileRecords(std::span<const rme::app::client_config::ClientProfileRecord> records)
{
    const auto savePath = FileSystem::GetSavedClientsSavePath();
    if (!rme::app::client_config::SaveSavedClientsToFile(savePath, records)) {
        spdlog::error("Failed to write saved_clients.toml: {}", FileSystem::PathToUtf8(savePath));
        return false;
    }
    return true;
}

bool ClientVersion::saveVersions()
{
    return saveProfileRecords(exportProfileRecords());
}

// Client version class

ClientVersion::ClientVersion(OtbVersion otb, std::string versionName, wxString path) :
    otb(otb),
    version(0),
    name(versionName),
    visible(false),
    is_transparent(false),
    is_extended(false),
    has_frame_durations(false),
    has_frame_groups(false),
    preferred_map_version(MAP_OTBM_UNKNOWN),
    data_path(path)
{
    ////
    // Default transparency check (can be updated later or in load)
    data_versions.push_back(ClientData());
}

void ClientVersion::setVersion(uint32_t v)
{
    version = v;
}

ClientVersion* ClientVersion::get(const ClientVersionID& id)
{
    for (const auto& cv : client_versions) {
        if (cv->name == id) {
            return cv.get();
        }
    }
    return nullptr;
}

ClientVersion* ClientVersion::getBestMatch(OtbVersionID id)
{
    return FindBestMatchInList(client_versions, id, latest_version);
}

ClientVersion* ClientVersion::getByItemsVersion(uint32_t major, uint32_t minor)
{
    return FindMatchingItemsVersion(client_versions, major, minor);
}

ClientVersion* ClientVersion::getBestMatchOrCatalog(OtbVersionID id)
{
    const auto savedCandidates = ToCandidates(client_versions);
    const auto catalogCandidates = ToCandidates(template_versions);
    const std::string_view preferredId = latest_version ? std::string_view(latest_version->getName()) : std::string_view {};
    if (const auto sel
        = rme::app::client_config::SelectBestMatchOrCatalog(savedCandidates, catalogCandidates, static_cast<uint32_t>(id), preferredId)) {
        return sel->fromCatalog ? template_versions[sel->index].get() : client_versions[sel->index].get();
    }
    return nullptr;
}

ClientVersion* ClientVersion::getByItemsVersionOrCatalog(uint32_t major, uint32_t minor)
{
    const auto savedCandidates = ToCandidates(client_versions);
    const auto catalogCandidates = ToCandidates(template_versions);
    if (const auto sel = rme::app::client_config::SelectMatchingItemsVersionOrCatalog(savedCandidates, catalogCandidates, major, minor)) {
        return sel->fromCatalog ? template_versions[sel->index].get() : client_versions[sel->index].get();
    }
    return nullptr;
}

ClientVersionList ClientVersion::getTemplates()
{
    ClientVersionList l;
    l.reserve(template_versions.size());
    for (const auto& tpl : template_versions) {
        l.push_back(tpl.get());
    }
    return l;
}

ClientVersionList ClientVersion::getAll()
{
    ClientVersionList l;
    for (const auto& cv : client_versions) {
        l.push_back(cv.get());
    }
    return l;
}

ClientVersionList ClientVersion::getAllVisible()
{
    ClientVersionList l;
    for (const auto& cv : client_versions) {
        if (cv->isVisible()) {
            l.push_back(cv.get());
        }
    }
    return l;
}

ClientVersionList ClientVersion::getConfiguredVisible()
{
    ClientVersionList configured_versions;
    for (const auto& client_version : client_versions) {
        if (client_version->isVisible() && client_version->hasConfiguredClientPath()) {
            configured_versions.push_back(client_version.get());
        }
    }
    return configured_versions;
}

ClientVersionList ClientVersion::getAllForOTBMVersion(MapVersionID id)
{
    ClientVersionList list;
    for (const auto& cv : client_versions) {
        if (cv->isVisible()) {
            if (std::ranges::find(cv->map_versions_supported, id) != cv->map_versions_supported.end()) {
                list.push_back(cv.get());
            }
        }
    }
    return list;
}

ClientVersion* ClientVersion::getLatestVersion()
{
    return latest_version;
}

void ClientVersion::setLatestVersion(ClientVersion* version)
{
    latest_version = version;
}

FileName ClientVersion::getDataPath() const
{
    const auto normalizeDir = [](const std::filesystem::path& p) -> FileName {
        wxString out(p.wstring());
        if (!out.IsEmpty() && !out.EndsWith(FileName::GetPathSeparator())) {
            out += FileName::GetPathSeparator();
        }
        return FileName::DirName(out);
    };

    const std::filesystem::path rawPath(data_path.ToStdWstring());
    if (!rawPath.empty() && rawPath.is_absolute()) {
        return normalizeDir(rawPath);
    }

    wxString basePath = FileSystem::GetDataDirectory();
    if (!wxFileName(basePath).DirExists()) {
        basePath = FileSystem::GetFoundDataDirectory();
    }
    const std::filesystem::path baseDir(basePath.ToStdWstring());
    std::error_code ec;

    if (!rawPath.empty()) {
        const auto directInData = (baseDir / rawPath).lexically_normal();
        if (std::filesystem::is_directory(directInData, ec)) {
            return normalizeDir(directInData);
        }

        const std::string utf8 = data_path.ToStdString();
        if (utf8.rfind("data/", 0) == 0 || utf8.rfind("data\\", 0) == 0) {
            const auto strippedInData = (baseDir / std::filesystem::path(utf8.substr(5))).lexically_normal();
            if (std::filesystem::is_directory(strippedInData, ec)) {
                return normalizeDir(strippedInData);
            }
        }

        const std::filesystem::path execDir(FileSystem::GetExecDirectory().ToStdWstring());
        if (!execDir.empty()) {
            const auto directInExec = (execDir / rawPath).lexically_normal();
            if (std::filesystem::is_directory(directInExec, ec)) {
                return normalizeDir(directInExec);
            }
        }
    }

    return normalizeDir(baseDir / rawPath);
}

FileName ClientVersion::getLocalDataPath() const
{
    FileName f = FileSystem::GetLocalDataDirectory() + data_path + FileName::GetPathSeparator();
    f.Mkdir(0755, wxPATH_MKDIR_FULL);
    return f;
}

FileName ClientVersion::getItemsOtbPath(const wxString& modular_data_path) const
{
    const std::string trimmed = items_db_file;
    if (!trimmed.empty()) {
        const auto u8 = std::u8string(reinterpret_cast<const char8_t*>(trimmed.data()), trimmed.size());
        const std::filesystem::path raw(u8);
        if (raw.is_absolute()) {
            return FileName(wxString(raw.lexically_normal().wstring()));
        }

        std::error_code ec;
        const std::filesystem::path execDir(FileSystem::GetExecDirectory().ToStdWstring());
        if (!execDir.empty() && std::filesystem::exists(execDir / raw, ec)) {
            return FileName(wxString((execDir / raw).lexically_normal().wstring()));
        }

        if (client_path.IsOk() && !client_path.GetFullPath().IsEmpty()) {
            const std::filesystem::path clientDir((client_path.IsDir() ? client_path.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR)
                                                                       : client_path.GetFullPath())
                                                      .ToStdWstring());
            if (!clientDir.empty() && std::filesystem::exists(clientDir / raw, ec)) {
                return FileName(wxString((clientDir / raw).lexically_normal().wstring()));
            }
        }

        const std::filesystem::path modDir(modular_data_path.ToStdWstring());
        if (!modDir.empty()) {
            return FileName(wxString((modDir / raw).lexically_normal().wstring()));
        }
        return FileName(wxString(raw.lexically_normal().wstring()));
    }

    return FileName(modular_data_path + "items.otb");
}

bool ClientVersion::hasValidPaths()
{
    const std::filesystem::path base_dir(
        (client_path.IsDir() ? client_path.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR) : client_path.GetFullPath()).ToStdWstring()
    );
    std::error_code dir_ec;
    if (base_dir.empty() || !std::filesystem::is_directory(base_dir, dir_ec)) {
        return false;
    }

    auto resolve_subpath = [&base_dir](const std::string& rel_utf8) -> wxFileName {
        if (rel_utf8.empty()) {
            return {};
        }
        const auto u8 = std::u8string(reinterpret_cast<const char8_t*>(rel_utf8.data()), rel_utf8.size());
        const std::filesystem::path rel(u8);
        const std::filesystem::path joined = rel.is_absolute() ? rel : (base_dir / rel);
        return wxFileName(wxString(joined.wstring()));
    };

    metadata_path = resolve_subpath(metadata_file);
    sprites_path = resolve_subpath(sprites_file);

    if (!metadata_path.FileExists() || !sprites_path.FileExists()) {
        // protobuf should stick to catalog-content.json and the appearances file it references,
        // whose hashed name changes with every client update
        if (isProtobuf()) {
            const auto detected = ClientAssetDetector::detect(*this);
            if (!detected.metadata_file_name || !detected.sprites_file_name) {
                return false;
            }
            metadata_file = *detected.metadata_file_name;
            sprites_file = *detected.sprites_file_name;
            metadata_path = resolve_subpath(metadata_file);
            sprites_path = resolve_subpath(sprites_file);
            return metadata_path.FileExists() && sprites_path.FileExists();
        }

        // Fallback to "Tibia.dat" / "Tibia.spr" if the configured files don't exist
        // This maintains some backward compatibility if the toml config is slightly off but files are standard
        metadata_path = resolve_subpath(std::string(ASSETS_NAME) + ".dat");
        sprites_path = resolve_subpath(std::string(ASSETS_NAME) + ".spr");
    }

    if (!metadata_path.FileExists() || !sprites_path.FileExists()) {
        return false;
    }

    // protobuf does not use signatures
    if (isProtobuf() || !g_settings.getInteger(Config::CHECK_SIGNATURES)) {
        return true;
    }

    // Peek the version of the files
    FileReadHandle dat_file(metadata_path.GetFullPath().ToStdString());
    if (!dat_file.isOk()) {
        wxLogError("Could not open metadata file.");
        return false;
    }

    uint32_t datSignature;
    dat_file.getU32(datSignature);
    dat_file.close();

    FileReadHandle spr_file(sprites_path.GetFullPath().ToStdString());
    if (!spr_file.isOk()) {
        wxLogError("Could not open sprites file.");
        return false;
    }

    uint32_t sprSignature;
    spr_file.getU32(sprSignature);
    spr_file.close();

    for (const auto& clientData : data_versions) {
        if (clientData.sprSignature == sprSignature && clientData.datSignature == datSignature) {
            return true;
        }
    }

    wxString message = wxstr(std::format(
        "Signatures are incorrect.\n"
        "Metadata signature: {:X}\n"
        "Sprites signature: {:X}",
        datSignature, sprSignature
    ));
    wxLogError(message);
    return false;
}

bool ClientVersion::loadValidPaths()
{
    while (!hasValidPaths()) {
        wxString message = wxstr(std::format(
            "Could not locate metadata and/or sprite files, please navigate to your client assets {} installation folder.\n"
            "Attempted metadata file: {}\n"
            "Attempted sprites file: {}\n",
            name, metadata_path.GetFullPath().ToStdString(), sprites_path.GetFullPath().ToStdString()
        ));

        DialogUtil::PopupDialog("Error", message, wxOK);

        wxString dirHelpText("Select assets directory.");
        wxDirDialog file_dlg(nullptr, dirHelpText, "", wxDD_DIR_MUST_EXIST);
        int ok = file_dlg.ShowModal();
        if (ok == wxID_CANCEL) {
            return false;
        }

        client_path.Assign(file_dlg.GetPath() + FileName::GetPathSeparator());
    }

    if (!ClientVersion::saveVersions()) {
        wxLogError("Failed to save client versions after locating valid paths.");
        return false;
    }

    return true;
}

DatFormat ClientVersion::getDatFormatForSignature(uint32_t signature) const
{
    for (const auto& data : data_versions) {
        if (data.datSignature == signature) {
            return data.datFormat;
        }
    }

    return DAT_FORMAT_UNKNOWN;
}

std::string ClientVersion::getName() const
{
    return name;
}

ClientVersionID ClientVersion::getID() const
{
    return name;
}

OtbVersionID ClientVersion::getProtocolID() const
{
    return otb.id;
}

bool ClientVersion::isVisible() const
{
    return visible;
}

void ClientVersion::setClientPath(const FileName& dir)
{
    client_path.Assign(dir);
}

bool ClientVersion::hasConfiguredClientPath() const
{
    return client_path.IsOk() && !client_path.GetFullPath().IsEmpty();
}

MapVersionID ClientVersion::getPrefferedMapVersionID() const
{
    return preferred_map_version;
}

OtbVersion ClientVersion::getOTBVersion() const
{
    return otb;
}

ClientVersionList ClientVersion::getExtensionsSupported() const
{
    return extension_versions;
}

ClientVersionList ClientVersion::getAllVersionsSupportedForClientVersion(ClientVersion* clientVersion)
{
    ClientVersionList versionList;
    for (const auto& versionEntry : client_versions) {
        ClientVersion* version = versionEntry.get();
        for (ClientVersion* checkVersion : version->getExtensionsSupported()) {
            if (clientVersion == checkVersion) {
                versionList.push_back(version);
            }
        }
    }
    std::sort(versionList.begin(), versionList.end(), VersionComparisonPredicate);
    return versionList;
}
void ClientVersion::backup()
{
    backup_data.version = version;
    backup_data.name = name;
    backup_data.base_template = base_template;
    backup_data.description = description;
    backup_data.item_definition_mode = item_definition_mode;
    backup_data.metadata_file = metadata_file;
    backup_data.sprites_file = sprites_file;
    backup_data.items_db_file = items_db_file;
    backup_data.is_transparent = is_transparent;
    backup_data.is_extended = is_extended;
    backup_data.has_frame_durations = has_frame_durations;
    backup_data.has_frame_groups = has_frame_groups;
    backup_data.client_path = client_path;
    backup_data.data_path = data_path;
    backup_data.preferred_map_version = preferred_map_version;
    backup_data.otb = otb;
    backup_data.data_versions = data_versions;
    backup_data.map_versions_supported = map_versions_supported;
    is_dirty = false;
}

void ClientVersion::restore()
{
    version = backup_data.version;
    name = backup_data.name;
    base_template = backup_data.base_template;
    description = backup_data.description;
    item_definition_mode = backup_data.item_definition_mode;
    metadata_file = backup_data.metadata_file;
    sprites_file = backup_data.sprites_file;
    items_db_file = backup_data.items_db_file;
    is_transparent = backup_data.is_transparent;
    is_extended = backup_data.is_extended;
    has_frame_durations = backup_data.has_frame_durations;
    has_frame_groups = backup_data.has_frame_groups;
    client_path = backup_data.client_path;
    data_path = backup_data.data_path;
    preferred_map_version = backup_data.preferred_map_version;
    otb = backup_data.otb;
    data_versions = backup_data.data_versions;
    map_versions_supported = backup_data.map_versions_supported;
    is_dirty = false;
}

std::unique_ptr<ClientVersion> ClientVersion::clone() const
{
    auto new_cv = std::make_unique<ClientVersion>(otb, name, data_path.ToStdString());
    new_cv->version = version;
    new_cv->base_template = base_template;
    new_cv->visible = visible;
    new_cv->is_transparent = is_transparent;
    new_cv->is_extended = is_extended;
    new_cv->has_frame_durations = has_frame_durations;
    new_cv->has_frame_groups = has_frame_groups;
    new_cv->metadata_file = metadata_file;
    new_cv->sprites_file = sprites_file;
    new_cv->items_db_file = items_db_file;
    new_cv->map_versions_supported = map_versions_supported;
    new_cv->preferred_map_version = preferred_map_version;
    new_cv->data_versions = data_versions;
    new_cv->client_path = client_path;
    new_cv->description = description;
    new_cv->item_definition_mode = item_definition_mode;
    return new_cv;
}

bool ClientVersion::isValid() const
{
    if (name.empty()) {
        return false;
    }
    return true;
}
