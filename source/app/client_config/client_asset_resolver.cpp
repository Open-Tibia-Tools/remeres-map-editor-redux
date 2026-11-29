// SPDX-License-Identifier: MIT
#include "app/client_config/client_asset_resolver.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <set>
#include <system_error>
#include <unordered_set>

namespace rme::app::client_config {

    namespace {

        std::string TrimCopy(std::string_view raw)
        {
            while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.front()))) {
                raw.remove_prefix(1);
            }
            while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back()))) {
                raw.remove_suffix(1);
            }
            return std::string(raw);
        }

        std::string LowercaseCopy(std::string_view raw)
        {
            std::string out(raw);
            for (char& ch : out) {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
            return out;
        }

        std::filesystem::path PathFromUtf8(std::string_view raw)
        {
            const std::u8string u8(reinterpret_cast<const char8_t*>(raw.data()), raw.size());
            return std::filesystem::path(u8);
        }

        std::string PathToUtf8(const std::filesystem::path& p)
        {
            const auto u8 = p.u8string();
            return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
        }

        std::string PathToGenericUtf8(const std::filesystem::path& p)
        {
            const auto u8 = p.generic_u8string();
            return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
        }

        std::filesystem::path NormalizeAbsolute(const std::filesystem::path& p)
        {
            std::error_code ec;
            auto abs = std::filesystem::absolute(p, ec);
            if (ec) {
                return p.lexically_normal();
            }
            return abs.lexically_normal();
        }

        std::string NormalizePathForCompare(std::string_view raw)
        {
            const std::filesystem::path norm = NormalizeAbsolute(PathFromUtf8(TrimCopy(raw)));
            std::string normalized = PathToGenericUtf8(norm);
#ifdef _WIN32
            normalized = LowercaseCopy(normalized);
#endif
            return normalized;
        }

    } // namespace

    DataSourceKind ToDataSourceKind(ItemDefinitionMode mode) noexcept
    {
        switch (mode) {
            case ItemDefinitionMode::DatSrv:
                return DataSourceKind::Srv;
            case ItemDefinitionMode::DatOnly:
                return DataSourceKind::Dat;
            case ItemDefinitionMode::ProtobufOtb:
            case ItemDefinitionMode::ProtobufOnly:
                return DataSourceKind::Proto;
            case ItemDefinitionMode::DatOtb:
            default:
                return DataSourceKind::Otb;
        }
    }

    ItemDefinitionMode ToItemDefinitionMode(DataSourceKind kind, bool preserveProtobufOtb) noexcept
    {
        switch (kind) {
            case DataSourceKind::Srv:
                return ItemDefinitionMode::DatSrv;
            case DataSourceKind::Dat:
                return ItemDefinitionMode::DatOnly;
            case DataSourceKind::Proto:
                return preserveProtobufOtb ? ItemDefinitionMode::ProtobufOtb : ItemDefinitionMode::ProtobufOnly;
            case DataSourceKind::Otb:
            default:
                return ItemDefinitionMode::DatOtb;
        }
    }

    const char* GetDataSourceBadge(ItemDefinitionMode mode) noexcept
    {
        switch (mode) {
            case ItemDefinitionMode::DatSrv:
                return "SRV";
            case ItemDefinitionMode::DatOnly:
                return "DAT";
            case ItemDefinitionMode::ProtobufOtb:
            case ItemDefinitionMode::ProtobufOnly:
                return "PROTO";
            case ItemDefinitionMode::DatOtb:
            default:
                return "OTB";
        }
    }

    std::string StripDataPrefix(std::string_view raw)
    {
        while (raw.starts_with("data/") || raw.starts_with("data\\")) {
            raw.remove_prefix(5);
        }
        return std::string(raw);
    }

    std::string
    NormalizeDataDirForStorage(std::string_view raw, const std::filesystem::path& dataRootDir, const std::filesystem::path& appDir)
    {
        const std::string trimmed = TrimCopy(raw);
        if (trimmed.empty()) {
            return {};
        }

        const std::filesystem::path chosen = PathFromUtf8(trimmed);
        std::error_code ec;

        const auto tryRelativeToDataRoot = [&](const std::filesystem::path& candidate) -> std::optional<std::string> {
            if (dataRootDir.empty()) {
                return std::nullopt;
            }
            const auto rel = std::filesystem::relative(candidate, dataRootDir, ec).lexically_normal();
            std::string relStr = PathToGenericUtf8(rel);
            while (relStr.size() > 1 && relStr.back() == '/') {
                relStr.pop_back();
            }
            if (!ec && !relStr.empty() && relStr != "." && !relStr.starts_with("..")) {
                return relStr;
            }
            return std::nullopt;
        };

        if (chosen.is_absolute()) {
            if (const auto relStr = tryRelativeToDataRoot(chosen)) {
                return *relStr;
            }
            return ToNativePathString(chosen);
        }

        if (!dataRootDir.empty()) {
            const auto candidateFromData = (dataRootDir / chosen).lexically_normal();
            if (std::filesystem::exists(candidateFromData, ec)) {
                if (const auto relStr = tryRelativeToDataRoot(candidateFromData)) {
                    return *relStr;
                }
            }
        }

        if (!appDir.empty() && !dataRootDir.empty()) {
            const auto candidateFromApp = (appDir / chosen).lexically_normal();
            if (std::filesystem::exists(candidateFromApp, ec)) {
                if (const auto relStr = tryRelativeToDataRoot(candidateFromApp)) {
                    return *relStr;
                }
            }
        }

        const std::string stripped = StripDataPrefix(trimmed);
        if (stripped != trimmed) {
            if (dataRootDir.empty() || std::filesystem::exists(dataRootDir / PathFromUtf8(stripped), ec) || appDir.empty()
                || !std::filesystem::exists(appDir / chosen, ec)) {
                return PathToGenericUtf8(PathFromUtf8(stripped));
            }
        }
        return PathToGenericUtf8(chosen);
    }

    std::string SanitizeAssetFilename(std::string_view raw, std::string_view fallback)
    {
        if (raw.empty()) {
            return std::string(fallback);
        }
        const std::filesystem::path p = PathFromUtf8(raw);
        const std::string fn = PathToUtf8(p.filename());
        return (fn.empty() || fn == ".") ? std::string(fallback) : fn;
    }

    std::string SanitizeAssetRelativePath(std::string_view raw, std::string_view clientRootDir, std::string_view fallback)
    {
        const std::string trimmed = TrimCopy(raw);
        if (trimmed.empty()) {
            return std::string(fallback);
        }

        const std::filesystem::path rawPath = PathFromUtf8(trimmed);
        if (!clientRootDir.empty()) {
            std::error_code ec;
            const std::filesystem::path rootAbs = NormalizeAbsolute(PathFromUtf8(TrimCopy(clientRootDir)));
            const std::filesystem::path fileAbs = rawPath.is_absolute() ? NormalizeAbsolute(rawPath) : NormalizeAbsolute(rootAbs / rawPath);
            auto rel = std::filesystem::relative(fileAbs, rootAbs, ec);
            const std::string relStr = PathToGenericUtf8(rel);
            if (!ec && !rel.empty() && relStr != "." && !relStr.starts_with("..")) {
                return relStr;
            }
        }

        if (!rawPath.is_absolute()) {
            const std::filesystem::path norm = rawPath.lexically_normal();
            const std::string normStr = PathToGenericUtf8(norm);
            if (!normStr.empty() && normStr != "." && !normStr.starts_with("..")) {
                return normStr;
            }
        }

        return SanitizeAssetFilename(trimmed, fallback);
    }

    std::string FormatHex8(uint32_t value)
    {
        if (value == 0) {
            return "00000000";
        }
        return std::format("{:08X}", value);
    }

    std::optional<uint32_t> ParseHex32(std::string_view raw)
    {
        std::string trimmed = TrimCopy(raw);
        if (trimmed.empty()) {
            return std::nullopt;
        }
        if (trimmed.starts_with("0x") || trimmed.starts_with("0X")) {
            trimmed.erase(0, 2);
        }
        if (trimmed.empty()) {
            return std::nullopt;
        }
        uint32_t value = 0;
        const char* begin = trimmed.data();
        const char* end = begin + trimmed.size();
        const auto [ptr, ec] = std::from_chars(begin, end, value, 16);
        if (ec == std::errc() && ptr == end) {
            return value;
        }
        return std::nullopt;
    }

    std::optional<uint32_t> ParseUInt32(std::string_view raw)
    {
        const std::string trimmed = TrimCopy(raw);
        if (trimmed.empty()) {
            return std::nullopt;
        }
        uint32_t value = 0;
        const char* begin = trimmed.data();
        const char* end = begin + trimmed.size();
        const auto [ptr, ec] = std::from_chars(begin, end, value, 10);
        if (ec == std::errc() && ptr == end) {
            return value;
        }
        return std::nullopt;
    }

    const char* GetParserDisplayName(uint32_t version, bool isProtobuf) noexcept
    {
        if (isProtobuf) {
            return "Protobuf (Appearances)";
        }
        if (version >= 1057) {
            return "DAT Parser 10.57+";
        }
        if (version >= 1050) {
            return "DAT Parser 10.50+";
        }
        if (version >= 1010) {
            return "DAT Parser 10.10+";
        }
        if (version >= 960) {
            return "DAT Parser 9.60+";
        }
        if (version >= 860) {
            return "DAT Parser 8.60";
        }
        if (version >= 780) {
            return "DAT Parser 7.80";
        }
        if (version >= 755) {
            return "DAT Parser 7.55";
        }
        if (version >= 740) {
            return "DAT Parser 7.40";
        }
        if (version >= 710) {
            return "DAT Parser 7.10";
        }
        return "Unknown Parser";
    }

    DatFormat ResolveDatFormatForVersion(uint32_t version) noexcept
    {
        if (version >= 1057) {
            return DAT_FORMAT_1057;
        }
        if (version >= 1050) {
            return DAT_FORMAT_1050;
        }
        if (version >= 1010) {
            return DAT_FORMAT_1010;
        }
        if (version >= 960) {
            return DAT_FORMAT_96;
        }
        if (version >= 860) {
            return DAT_FORMAT_86;
        }
        if (version >= 780) {
            return DAT_FORMAT_78;
        }
        if (version >= 750) {
            return DAT_FORMAT_755;
        }
        if (version >= 710) {
            return DAT_FORMAT_74;
        }
        return DAT_FORMAT_UNKNOWN;
    }

    std::vector<int> ParseOtbmVersions(std::string_view raw)
    {
        std::vector<int> versions;
        std::set<int> seen;
        size_t i = 0;
        while (i < raw.size()) {
            while (i < raw.size() && (raw[i] == ',' || std::isspace(static_cast<unsigned char>(raw[i])))) {
                ++i;
            }
            if (i >= raw.size()) {
                break;
            }
            size_t start = i;
            while (i < raw.size() && raw[i] != ',' && !std::isspace(static_cast<unsigned char>(raw[i]))) {
                ++i;
            }
            int v = 0;
            const auto token = raw.substr(start, i - start);
            const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), v);
            if (ec == std::errc() && ptr == token.data() + token.size() && v >= 1 && v <= 5) {
                if (seen.insert(v).second) {
                    versions.push_back(v);
                }
            }
        }
        return versions;
    }

    std::string FormatOtbmVersions(std::span<const int> versions)
    {
        std::string out;
        for (int v : versions) {
            if (v < 1 || v > 5) {
                continue;
            }
            if (!out.empty()) {
                out += ", ";
            }
            out += std::to_string(v);
        }
        return out;
    }

    std::string ToNativePathString(const std::filesystem::path& p)
    {
        if (p.empty()) {
            return {};
        }
        std::filesystem::path native = NormalizeAbsolute(p);
        native.make_preferred();
        return PathToUtf8(native);
    }

    std::string MakeRelativeIfInsideDir(const std::filesystem::path& p, const std::filesystem::path& baseDir)
    {
        if (p.empty()) {
            return {};
        }
        if (!baseDir.empty()) {
            std::error_code ec;
            auto rel = std::filesystem::relative(p, baseDir, ec);
            const std::string relStr = PathToUtf8(rel);
            if (!ec && !rel.empty() && relStr != "." && !relStr.starts_with("..")) {
                rel.make_preferred();
                return PathToUtf8(rel);
            }
        }
        return ToNativePathString(p);
    }

    ClientAssetResolveResult ResolveClientAssets(const ClientAssetResolveRequest& request)
    {
        ClientAssetResolveResult result;
        const bool isProto = (request.dataSource == DataSourceKind::Proto);
        const bool noOtb = (request.dataSource == DataSourceKind::Dat) || (isProto && !request.preserveProtobufOtb);

        const std::string defaultMeta = isProto ? "appearances.dat" : "Tibia.dat";
        const std::string defaultSpr = isProto ? "catalog-content.json" : "Tibia.spr";

        std::string pathStr = TrimCopy(request.rawClientPath);
        const std::string metaRaw = TrimCopy(request.rawMetadataFile);
        const std::string sprRaw = TrimCopy(request.rawSpritesFile);

        const auto resolveAgainstApp = [&](std::string_view raw) -> std::filesystem::path {
            std::filesystem::path p = PathFromUtf8(raw);
            if (p.is_relative() && !request.appDir.empty()) {
                p = request.appDir / p;
            }
            return p;
        };

        std::error_code ec;
        // 1. Infer Client Path from Metadata File or Sprites File if empty
        if (pathStr.empty()) {
            if (!metaRaw.empty()) {
                const auto mp = resolveAgainstApp(metaRaw);
                if (std::filesystem::exists(mp, ec)) {
                    pathStr = ToNativePathString(mp.parent_path());
                }
            } else if (!sprRaw.empty()) {
                const auto sp = resolveAgainstApp(sprRaw);
                if (std::filesystem::exists(sp, ec)) {
                    pathStr = ToNativePathString(sp.parent_path());
                }
            }
        }

        std::filesystem::path fsClientPath;
        if (!pathStr.empty()) {
            fsClientPath = resolveAgainstApp(pathStr);
            if (!std::filesystem::exists(fsClientPath, ec)) {
                result.valid = false;
                result.isError = true;
                result.statusMessage = std::format("Directory does not exist: {}", pathStr);
                return result;
            }
        }

        // 2. Resolve Data Directory
        const std::string dataDirRaw = TrimCopy(request.rawDataDir);
        std::filesystem::path resolvedDataPath;
        bool wasRelativeInput = false;
        if (!dataDirRaw.empty()) {
            const std::filesystem::path rawRel = PathFromUtf8(dataDirRaw);
            const std::filesystem::path strippedRel = PathFromUtf8(StripDataPrefix(dataDirRaw));
            if (rawRel.is_relative()) {
                wasRelativeInput = true;
                if (!request.dataRootDir.empty() && std::filesystem::exists(request.dataRootDir / rawRel, ec)) {
                    resolvedDataPath = request.dataRootDir / rawRel;
                } else if (!request.dataRootDir.empty() && std::filesystem::exists(request.dataRootDir / strippedRel, ec)) {
                    resolvedDataPath = request.dataRootDir / strippedRel;
                } else if (!request.appDir.empty() && std::filesystem::exists(request.appDir / rawRel, ec)) {
                    resolvedDataPath = request.appDir / rawRel;
                } else {
                    resolvedDataPath = rawRel;
                }
            } else if (std::filesystem::exists(rawRel, ec)) {
                resolvedDataPath = rawRel;
            }
        }
        if (resolvedDataPath.empty() && !request.fallbackDataDir.empty()) {
            const std::string fallbackTrimmed = TrimCopy(request.fallbackDataDir);
            const std::filesystem::path rawCandidate = PathFromUtf8(fallbackTrimmed);
            const std::filesystem::path strippedCandidate = PathFromUtf8(StripDataPrefix(fallbackTrimmed));
            if (rawCandidate.is_absolute()) {
                resolvedDataPath = rawCandidate;
            } else {
                wasRelativeInput = true;
                if (!request.dataRootDir.empty() && std::filesystem::exists(request.dataRootDir / rawCandidate, ec)) {
                    resolvedDataPath = request.dataRootDir / rawCandidate;
                } else if (!request.dataRootDir.empty() && std::filesystem::exists(request.dataRootDir / strippedCandidate, ec)) {
                    resolvedDataPath = request.dataRootDir / strippedCandidate;
                } else if (!request.appDir.empty() && std::filesystem::exists(request.appDir / rawCandidate, ec)) {
                    resolvedDataPath = request.appDir / rawCandidate;
                } else if (!request.dataRootDir.empty()) {
                    resolvedDataPath = request.dataRootDir / strippedCandidate;
                } else {
                    resolvedDataPath = rawCandidate;
                }
            }
        }
        if (!resolvedDataPath.empty()) {
            if (resolvedDataPath.is_absolute() && !request.dataRootDir.empty()) {
                std::error_code relEc;
                auto relToData = std::filesystem::relative(resolvedDataPath, request.dataRootDir, relEc);
                const std::string relStr = PathToUtf8(relToData);
                if (!relEc && !relStr.starts_with("..")) {
                    result.resolvedDataDir = MakeRelativeIfInsideDir(resolvedDataPath, request.appDir);
                } else if (wasRelativeInput && !request.appDir.empty()) {
                    result.resolvedDataDir = MakeRelativeIfInsideDir(resolvedDataPath, request.appDir);
                } else {
                    // Custom absolute data dir outside dataRootDir stays absolute.
                    result.resolvedDataDir = ToNativePathString(resolvedDataPath);
                }
            } else {
                result.resolvedDataDir = MakeRelativeIfInsideDir(resolvedDataPath, request.appDir);
            }
        }

        const std::string metaFallback = SanitizeAssetRelativePath(request.fallbackMetadataFile, {}, defaultMeta);
        const std::string sprFallback = SanitizeAssetRelativePath(request.fallbackSpritesFile, {}, defaultSpr);

        result.valid = true;
        if (!fsClientPath.empty() && std::filesystem::exists(fsClientPath, ec)) {
            result.resolvedClientPath = ToNativePathString(fsClientPath);

            std::string datName = metaFallback;
            std::string sprName = sprFallback;
            if (request.detected) {
                if (request.detected->metadataFileName) {
                    datName = SanitizeAssetRelativePath(*request.detected->metadataFileName, {}, metaFallback);
                }
                if (request.detected->spritesFileName) {
                    sprName = SanitizeAssetRelativePath(*request.detected->spritesFileName, {}, sprFallback);
                }
            }

            if (isProto && request.detected && (!request.detected->metadataFileName || !request.detected->spritesFileName)) {
                result.isError = true;
            } else {
                // Check if protobuf files live inside assets/
                std::filesystem::path metaCandidate = fsClientPath / PathFromUtf8(datName);
                if (isProto && !std::filesystem::exists(metaCandidate, ec)
                    && std::filesystem::exists(fsClientPath / "assets" / PathFromUtf8(datName), ec)) {
                    metaCandidate = fsClientPath / "assets" / PathFromUtf8(datName);
                }
                std::filesystem::path sprCandidate = fsClientPath / PathFromUtf8(sprName);
                if (isProto && !std::filesystem::exists(sprCandidate, ec)
                    && std::filesystem::exists(fsClientPath / "assets" / PathFromUtf8(sprName), ec)) {
                    sprCandidate = fsClientPath / "assets" / PathFromUtf8(sprName);
                }

                result.resolvedMetadataFile = ToNativePathString(metaCandidate);
                result.resolvedSpritesFile = ToNativePathString(sprCandidate);
            }

            if (!noOtb) {
                const std::filesystem::path clientOtb = fsClientPath / "items.otb";
                if (std::filesystem::exists(clientOtb, ec)) {
                    result.resolvedItemsDb = ToNativePathString(clientOtb);
                    result.itemsDbFromClientPath = true;
                } else if (!resolvedDataPath.empty() && std::filesystem::exists(resolvedDataPath / "items.otb", ec)) {
                    result.resolvedItemsDb = MakeRelativeIfInsideDir(resolvedDataPath / "items.otb", request.appDir);
                }
            }
        } else {
            if (!metaRaw.empty()) {
                const auto mp = resolveAgainstApp(metaRaw);
                if (std::filesystem::exists(mp, ec)) {
                    result.resolvedMetadataFile = ToNativePathString(mp);
                }
            }

            if (!sprRaw.empty()) {
                const auto sp = resolveAgainstApp(sprRaw);
                if (std::filesystem::exists(sp, ec)) {
                    result.resolvedSpritesFile = ToNativePathString(sp);
                }
            }

            if (!noOtb && !resolvedDataPath.empty() && std::filesystem::exists(resolvedDataPath / "items.otb", ec)) {
                result.resolvedItemsDb = MakeRelativeIfInsideDir(resolvedDataPath / "items.otb", request.appDir);
            }
        }

        if (request.detected) {
            result.datSignature = request.detected->datSignature;
            result.sprSignature = request.detected->sprSignature;
            result.transparency = request.detected->transparency;
            result.extended = request.detected->extended;
            result.frameDurations = request.detected->frameDurations;
            result.frameGroups = request.detected->frameGroups;
        }

        if (isProto) {
            result.datSignature = 0;
            result.sprSignature = 0;
        }

        if (request.detected && !request.detected->warnings.empty()) {
            result.statusMessage = std::format("Status: {} | {}", request.clientVersion, request.detected->warnings.front());
        } else {
            result.statusMessage = std::format("Status: {} | Auto-detected", request.clientVersion);
        }
        return result;
    }

    std::vector<size_t> FilterClientDrafts(std::span<const ClientConfigDraft> drafts, std::string_view searchFilter)
    {
        const std::string needle = LowercaseCopy(TrimCopy(searchFilter));
        std::vector<size_t> indices;
        indices.reserve(drafts.size());

        for (size_t i = 0; i < drafts.size(); ++i) {
            const auto& d = drafts[i];
            if (!needle.empty()) {
                const std::string nameLower = LowercaseCopy(d.name);
                const std::string verStr = std::to_string(d.version);
                const std::string otbStr = std::to_string(d.otbId);
                if (nameLower.find(needle) == std::string::npos && verStr.find(needle) == std::string::npos
                    && otbStr.find(needle) == std::string::npos) {
                    continue;
                }
            }
            indices.push_back(i);
        }
        return indices;
    }

    ClientValidationResult ValidateClientDrafts(std::span<const ClientConfigDraft> drafts)
    {
        std::unordered_set<std::string> seenNames;
        seenNames.reserve(drafts.size());

        for (size_t i = 0; i < drafts.size(); ++i) {
            const auto& d = drafts[i];
            const std::string trimmedName = TrimCopy(d.name);
            if (trimmedName.empty()) {
                return ClientValidationResult {
                    .valid = false,
                    .invalidIndex = i,
                    .title = "Invalid Client Data",
                    .message = "Client name cannot be empty.",
                };
            }
            if (!seenNames.insert(trimmedName).second) {
                return ClientValidationResult {
                    .valid = false,
                    .invalidIndex = i,
                    .title = "Duplicate Client Name",
                    .message = std::format("Client '{}' has a duplicate name. Rename one of them before saving.", trimmedName),
                };
            }
        }
        return {};
    }

    bool DidLoadedAssetsChange(const std::optional<LoadedClientAssetSnapshot>& baseline, const ClientConfigDraft& candidate) noexcept
    {
        if (!baseline.has_value()) {
            return false;
        }
        auto trimTrailingSeparators = [](std::string_view p) {
            while (p.size() > 1 && (p.back() == '/' || p.back() == '\\')) {
                p.remove_suffix(1);
            }
            return p;
        };
        const bool noOtb
            = (candidate.definitionMode == ItemDefinitionMode::DatOnly || candidate.definitionMode == ItemDefinitionMode::ProtobufOnly);
        const std::string nextItemsDb = noOtb ? std::string() : candidate.itemsDbPath;
        const bool datFormatChanged = !candidate.isProtobuf() && baseline->datFormat != ResolveDatFormatForVersion(candidate.version);
        return trimTrailingSeparators(baseline->clientPath) != trimTrailingSeparators(candidate.clientPath)
            || baseline->dataDirectory != candidate.dataDirectory || baseline->metadataFile != candidate.metadataFile
            || baseline->spritesFile != candidate.spritesFile || baseline->itemsDbFile != nextItemsDb
            || baseline->definitionMode != candidate.definitionMode || datFormatChanged || baseline->transparency != candidate.transparency
            || baseline->extended != candidate.extended || baseline->frameDurations != candidate.frameDurations
            || baseline->frameGroups != candidate.frameGroups;
    }

    std::string ResolveCommittedItemsDbPath(
        std::string_view rawItemsDbPath, bool itemsDbUserOverwritten, bool autoItemsDbFromClientPath, bool detectionPending,
        std::string_view clientRootDir
    )
    {
        const std::string trimmed = TrimCopy(rawItemsDbPath);
        if (itemsDbUserOverwritten) {
            return trimmed;
        }
        if (!autoItemsDbFromClientPath || detectionPending || trimmed.empty()) {
            return {};
        }
        if (!clientRootDir.empty()) {
            const std::filesystem::path expected = NormalizeAbsolute(PathFromUtf8(TrimCopy(clientRootDir)) / "items.otb");
            const std::filesystem::path actual = NormalizeAbsolute(PathFromUtf8(trimmed));
            if (actual != expected) {
                return {};
            }
        }
        return trimmed;
    }

    bool IsAutoItemsDbFromClientPath(const ClientConfigDraft& draft, const ClientAssetResolveResult& resolution)
    {
        if (draft.itemsDbUserOverwritten || !resolution.itemsDbFromClientPath || resolution.resolvedItemsDb.empty()) {
            return false;
        }
        const std::string draftPath = TrimCopy(draft.itemsDbPath);
        if (draftPath.empty()) {
            return false;
        }
        return NormalizePathForCompare(draftPath) == NormalizePathForCompare(resolution.resolvedItemsDb);
    }

    std::vector<VersionComboEntry>
    BuildVersionComboEntries(std::span<const ClientConfigDraft> templates, DataSourceKind source, bool includePlaceholder)
    {
        std::vector<VersionComboEntry> entries;
        if (includePlaceholder) {
            entries.push_back(VersionComboEntry {.version = 0, .isPlaceholder = true});
        }

        std::vector<const ClientConfigDraft*> matching;
        for (const auto& tpl : templates) {
            if (tpl.version > 0 && ToDataSourceKind(tpl.definitionMode) == source) {
                matching.push_back(&tpl);
            }
        }
        if (matching.empty()) {
            for (const auto& tpl : templates) {
                if (tpl.version > 0) {
                    matching.push_back(&tpl);
                }
            }
        }

        std::sort(matching.begin(), matching.end(), [](const ClientConfigDraft* a, const ClientConfigDraft* b) {
            if (a->version != b->version) {
                return a->version < b->version;
            }
            return a->name < b->name;
        });

        for (const auto* tpl : matching) {
            entries.push_back(VersionComboEntry {.version = tpl->version, .templateName = tpl->name});
        }

        entries.push_back(VersionComboEntry {.version = 0, .isCustomAction = true});
        return entries;
    }

    int FindVersionSelectionIndex(
        std::span<const VersionComboEntry> entries, std::string_view baseTemplate, uint32_t version, bool isPlaceholderNew
    ) noexcept
    {
        if (isPlaceholderNew && version == 0) {
            return entries.empty() ? -1 : 0;
        }
        if (!baseTemplate.empty()) {
            for (size_t i = 0; i < entries.size(); ++i) {
                if (!entries[i].isCustomAction && !entries[i].isPlaceholder && entries[i].templateName == baseTemplate) {
                    return static_cast<int>(i);
                }
            }
        }
        for (size_t i = 0; i < entries.size(); ++i) {
            if (!entries[i].isCustomAction && !entries[i].isPlaceholder && entries[i].version == version) {
                return static_cast<int>(i);
            }
        }
        return entries.empty() ? -1 : 0;
    }

    VersionComboResolution
    ResolveDataSourceSwitch(std::span<const ClientConfigDraft> templates, ClientConfigDraft& draft, DataSourceKind nextSource)
    {
        const bool preserveProtoOtb = (draft.definitionMode == ItemDefinitionMode::ProtobufOtb);
        draft.definitionMode = ToItemDefinitionMode(nextSource, preserveProtoOtb);
        if (nextSource == DataSourceKind::Proto) {
            draft.datSignature = 0;
            draft.sprSignature = 0;
            draft.transparency = true;
            draft.extended = true;
            draft.frameDurations = true;
            draft.frameGroups = true;
        }

        const uint32_t oldVer = draft.version;
        VersionComboResolution out;
        out.entries = BuildVersionComboEntries(templates, nextSource, draft.isNewWorkflow);

        int matchIdx = -1;
        for (size_t i = 0; i < out.entries.size(); ++i) {
            if (!out.entries[i].isPlaceholder && !out.entries[i].isCustomAction && out.entries[i].version == oldVer) {
                matchIdx = static_cast<int>(i);
                break;
            }
        }
        if (matchIdx >= 0) {
            out.selectedIndex = matchIdx;
        } else if (!draft.isNewWorkflow && oldVer > 0) {
            const size_t insertPos = out.entries.empty() ? 0 : (out.entries.size() - 1);
            out.entries.insert(out.entries.begin() + static_cast<ptrdiff_t>(insertPos), VersionComboEntry {.version = oldVer});
            out.selectedIndex = static_cast<int>(insertPos);
        } else if (!out.entries.empty()) {
            out.selectedIndex = 0;
        }
        return out;
    }

} // namespace rme::app::client_config
