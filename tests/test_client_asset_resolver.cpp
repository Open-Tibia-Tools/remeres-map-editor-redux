// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <system_error>

#include "app/client_config/client_asset_resolver.h"

namespace {

    using namespace rme::app::client_config;

    struct ScopedTempDir {
        std::filesystem::path root;

        ScopedTempDir()
        {
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            root = std::filesystem::temp_directory_path() / ("rme_test_resolver_" + std::to_string(stamp));
            std::filesystem::create_directories(root);
        }

        ~ScopedTempDir()
        {
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
        }
    };

    void TouchFile(const std::filesystem::path& path)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary);
        out << "stub";
    }

} // namespace

TEST_CASE("ClientAssetResolver formatting and parser helpers", "[client_config]")
{
    REQUIRE(StripDataPrefix("data/1098") == "1098");
    REQUIRE(StripDataPrefix("data\\data/860") == "860");
    REQUIRE(StripDataPrefix("custom") == "custom");

    ScopedTempDir pathTemp;
    const auto root1525 = pathTemp.root / "Tibia1525";
    const auto rootAssets1525 = root1525 / "assets";
    const auto absAppearances = ToNativePathString(rootAssets1525 / "appearances-123.dat");

    REQUIRE(SanitizeAssetFilename((root1525 / "Tibia.dat").string(), "fallback.dat") == "Tibia.dat");
    REQUIRE(SanitizeAssetFilename("", "appearances.dat") == "appearances.dat");
    REQUIRE(SanitizeAssetRelativePath(absAppearances, ToNativePathString(root1525), "appearances.dat") == "assets/appearances-123.dat");
    REQUIRE(SanitizeAssetRelativePath(absAppearances, ToNativePathString(rootAssets1525), "appearances.dat") == "appearances-123.dat");
#ifdef _WIN32
    REQUIRE(
        SanitizeAssetRelativePath("C:/Tibia1525/assets/appearances-123.dat", "C:/Tibia1525", "appearances.dat")
        == "assets/appearances-123.dat"
    );
#endif
    REQUIRE(SanitizeAssetRelativePath("assets/catalog-content.json", "", "catalog-content.json") == "assets/catalog-content.json");

    REQUIRE(FormatHex8(0) == "00000000");
    REQUIRE(FormatHex8(0x4A1B2C) == "004A1B2C");
    REQUIRE(ParseHex32(" 0x57618D8D ") == 0x57618D8Du);
    REQUIRE(ParseHex32("0") == 0u);
    REQUIRE_FALSE(ParseHex32("").has_value());
    REQUIRE_FALSE(ParseHex32("0x").has_value());
    REQUIRE_FALSE(ParseHex32("invalid").has_value());

    REQUIRE(ParseUInt32(" 1098 ") == 1098u);
    REQUIRE(ParseUInt32("0") == 0u);
    REQUIRE_FALSE(ParseUInt32("").has_value());
    REQUIRE_FALSE(ParseUInt32("1098abc").has_value());
    REQUIRE_FALSE(ParseUInt32("4294967296").has_value());

    REQUIRE(std::string(GetParserDisplayName(1098, false)) == "DAT Parser 10.57+");
    REQUIRE(std::string(GetParserDisplayName(860, false)) == "DAT Parser 8.60");
    REQUIRE(std::string(GetParserDisplayName(1320, true)) == "Protobuf (Appearances)");
    REQUIRE(std::string(GetParserDisplayName(0, false)) == "Unknown Parser");

    const auto otbm = ParseOtbmVersions("1, 2, 4, 4, 9, 5");
    REQUIRE(otbm == std::vector<int> {1, 2, 4, 5});
    REQUIRE(FormatOtbmVersions(otbm) == "1, 2, 4, 5");
}

TEST_CASE("ResolveClientAssets resolves client folder, data dir, and items.otb rules", "[client_config]")
{
    ScopedTempDir temp;
    const auto appDir = temp.root / "app";
    const auto dataRoot = appDir / "data";
    const auto data1098 = dataRoot / "1098";
    const auto clientDir = temp.root / "Tibia1098";

    TouchFile(data1098 / "items.otb");
    TouchFile(clientDir / "Tibia.dat");
    TouchFile(clientDir / "Tibia.spr");

    SECTION("Client folder without items.otb falls back to relative data items.otb")
    {
        ClientAssetResolveRequest req;
        req.rawClientPath = clientDir.string();
        req.fallbackDataDir = "1098";
        req.clientVersion = 1098;
        req.dataSource = DataSourceKind::Otb;
        req.appDir = appDir;
        req.dataRootDir = dataRoot;

        DetectedClientAssets det;
        det.datSignature = 0x12345678u;
        det.sprSignature = 0xABCDEF01u;
        det.transparency = true;
        req.detected = det;

        const auto res = ResolveClientAssets(req);
        REQUIRE(res.valid);
        REQUIRE_FALSE(res.isError);
        REQUIRE(std::filesystem::path(res.resolvedClientPath) == std::filesystem::absolute(clientDir));
        REQUIRE(std::filesystem::path(res.resolvedMetadataFile) == std::filesystem::absolute(clientDir / "Tibia.dat"));
        REQUIRE(std::filesystem::path(res.resolvedSpritesFile) == std::filesystem::absolute(clientDir / "Tibia.spr"));
        REQUIRE(res.resolvedDataDir == (std::filesystem::path("data") / "1098").make_preferred().string());
        REQUIRE(res.resolvedItemsDb == (std::filesystem::path("data") / "1098" / "items.otb").make_preferred().string());
        REQUIRE_FALSE(res.itemsDbFromClientPath);
        REQUIRE(res.datSignature == 0x12345678u);
        REQUIRE(res.transparency == true);
    }

    SECTION("Client folder with its own items.otb uses full path to client items.otb")
    {
        TouchFile(clientDir / "items.otb");

        ClientAssetResolveRequest req;
        req.rawClientPath = clientDir.string();
        req.fallbackDataDir = "1098";
        req.clientVersion = 1098;
        req.dataSource = DataSourceKind::Otb;
        req.appDir = appDir;
        req.dataRootDir = dataRoot;

        const auto res = ResolveClientAssets(req);
        REQUIRE(res.valid);
        REQUIRE(std::filesystem::path(res.resolvedItemsDb) == std::filesystem::absolute(clientDir / "items.otb"));
        REQUIRE(res.itemsDbFromClientPath);
    }

    SECTION("DAT-only and PROTO-only omit items.otb and infers client path from metadata file")
    {
        const auto protoDir = temp.root / "Tibia1525" / "assets";
        TouchFile(protoDir / "catalog-content.json");
        TouchFile(protoDir / "appearances.dat");

        ClientAssetResolveRequest datReq;
        datReq.rawMetadataFile = (clientDir / "Tibia.dat").string();
        datReq.fallbackDataDir = "1098";
        datReq.clientVersion = 1098;
        datReq.dataSource = DataSourceKind::Dat;
        datReq.appDir = appDir;
        datReq.dataRootDir = dataRoot;

        const auto datRes = ResolveClientAssets(datReq);
        REQUIRE(datRes.valid);
        REQUIRE(std::filesystem::path(datRes.resolvedClientPath) == std::filesystem::absolute(clientDir));
        REQUIRE(datRes.resolvedItemsDb.empty());

        ClientAssetResolveRequest protoReq;
        protoReq.rawClientPath = (temp.root / "Tibia1525").string();
        protoReq.fallbackDataDir = "1525";
        protoReq.clientVersion = 1525;
        protoReq.dataSource = DataSourceKind::Proto;
        protoReq.appDir = appDir;
        protoReq.dataRootDir = dataRoot;

        const auto protoRes = ResolveClientAssets(protoReq);
        REQUIRE(protoRes.valid);
        REQUIRE(protoRes.resolvedItemsDb.empty());
        REQUIRE(protoRes.datSignature == 0u);
        REQUIRE(protoRes.sprSignature == 0u);
        REQUIRE(std::filesystem::path(protoRes.resolvedMetadataFile) == std::filesystem::absolute(protoDir / "appearances.dat"));
        REQUIRE(std::filesystem::path(protoRes.resolvedSpritesFile) == std::filesystem::absolute(protoDir / "catalog-content.json"));
    }

    SECTION("Data directory never populates metadata or sprites and only resolves existing items.otb")
    {
        const auto emptyData = dataRoot / "empty_brushes";
        std::filesystem::create_directories(emptyData);

        ClientAssetResolveRequest noOtbReq;
        noOtbReq.rawDataDir = emptyData.string();
        noOtbReq.dataSource = DataSourceKind::Otb;
        noOtbReq.appDir = appDir;
        noOtbReq.dataRootDir = dataRoot;

        const auto noOtbRes = ResolveClientAssets(noOtbReq);
        REQUIRE(noOtbRes.valid);
        REQUIRE(noOtbRes.resolvedMetadataFile.empty());
        REQUIRE(noOtbRes.resolvedSpritesFile.empty());
        REQUIRE(noOtbRes.resolvedItemsDb.empty());

        ClientAssetResolveRequest withOtbReq;
        withOtbReq.rawDataDir = data1098.string();
        withOtbReq.dataSource = DataSourceKind::Otb;
        withOtbReq.appDir = appDir;
        withOtbReq.dataRootDir = dataRoot;

        const auto withOtbRes = ResolveClientAssets(withOtbReq);
        REQUIRE(withOtbRes.valid);
        REQUIRE(withOtbRes.resolvedMetadataFile.empty());
        REQUIRE(withOtbRes.resolvedSpritesFile.empty());
        REQUIRE(withOtbRes.resolvedItemsDb == (std::filesystem::path("data") / "1098" / "items.otb").make_preferred().string());
    }

    SECTION("Direct relative data path takes precedence over stripped data/ prefix")
    {
        const auto nestedData = dataRoot / "data" / "1098";
        TouchFile(nestedData / "items.otb");

        ClientAssetResolveRequest req;
        req.rawDataDir = "data/1098";
        req.dataSource = DataSourceKind::Otb;
        req.appDir = appDir;
        req.dataRootDir = dataRoot;

        const auto res = ResolveClientAssets(req);
        REQUIRE(res.resolvedDataDir == (std::filesystem::path("data") / "data" / "1098").make_preferred().string());
    }

    SECTION("DAT and SPR profiles preserve relative subdirectories")
    {
        TouchFile(clientDir / "custom" / "Custom.dat");
        TouchFile(clientDir / "custom" / "Custom.spr");

        ClientAssetResolveRequest req;
        req.rawClientPath = clientDir.string();
        req.fallbackMetadataFile = "custom/Custom.dat";
        req.fallbackSpritesFile = "custom/Custom.spr";
        req.dataSource = DataSourceKind::Dat;
        req.appDir = appDir;
        req.dataRootDir = dataRoot;

        const auto res = ResolveClientAssets(req);
        REQUIRE(res.valid);
        REQUIRE(std::filesystem::path(res.resolvedMetadataFile) == std::filesystem::absolute(clientDir / "custom" / "Custom.dat"));
        REQUIRE(std::filesystem::path(res.resolvedSpritesFile) == std::filesystem::absolute(clientDir / "custom" / "Custom.spr"));

        DetectedClientAssets det;
        det.metadataFileName = "custom/Custom.dat";
        det.spritesFileName = "custom/Custom.spr";
        req.detected = det;
        const auto detRes = ResolveClientAssets(req);
        REQUIRE(std::filesystem::path(detRes.resolvedMetadataFile) == std::filesystem::absolute(clientDir / "custom" / "Custom.dat"));
        REQUIRE(std::filesystem::path(detRes.resolvedSpritesFile) == std::filesystem::absolute(clientDir / "custom" / "Custom.spr"));
    }

    SECTION("Missing client directory or missing proto catalog reports error cleanly")
    {
        ClientAssetResolveRequest req;
        req.rawClientPath = (temp.root / "DoesNotExist").string();
        req.appDir = appDir;
        req.dataRootDir = dataRoot;

        const auto res = ResolveClientAssets(req);
        REQUIRE_FALSE(res.valid);
        REQUIRE(res.isError);

        ClientAssetResolveRequest badProtoReq;
        badProtoReq.rawClientPath = clientDir.string();
        badProtoReq.dataSource = DataSourceKind::Proto;
        badProtoReq.detected = DetectedClientAssets {.warnings = {"catalog-content.json not found"}};
        badProtoReq.appDir = appDir;
        badProtoReq.dataRootDir = dataRoot;

        const auto badProtoRes = ResolveClientAssets(badProtoReq);
        REQUIRE(badProtoRes.isError);
        REQUIRE(badProtoRes.resolvedMetadataFile.empty());
        REQUIRE(badProtoRes.resolvedSpritesFile.empty());
    }
}

TEST_CASE("FilterClientDrafts and ValidateClientDrafts enforce visibility and uniqueness", "[client_config]")
{
    ClientConfigDraft unconfigured;
    unconfigured.name = "7.4";
    unconfigured.version = 740;

    ClientConfigDraft configured;
    configured.name = "10.98";
    configured.version = 1098;
    configured.clientPath = "C:\\Tibia1098";

    ClientConfigDraft sessionNew;
    sessionNew.name = "Custom 13.20";
    sessionNew.version = 1320;
    sessionNew.sessionAdded = true;

    std::vector<ClientConfigDraft> drafts = {unconfigured, configured, sessionNew};

    const auto allVisible = FilterClientDrafts(drafts, "");
    REQUIRE(allVisible == std::vector<size_t> {0, 1, 2});

    const auto filteredByVer = FilterClientDrafts(drafts, "1098");
    REQUIRE(filteredByVer == std::vector<size_t> {1});

    const auto validOk = ValidateClientDrafts(drafts);
    REQUIRE(validOk.valid);

    drafts[2].name = "10.98";
    const auto dupErr = ValidateClientDrafts(drafts);
    REQUIRE_FALSE(dupErr.valid);
    REQUIRE(dupErr.invalidIndex == 2u);

    drafts[2].name = "   ";
    const auto emptyErr = ValidateClientDrafts(drafts);
    REQUIRE_FALSE(emptyErr.valid);
    REQUIRE(emptyErr.invalidIndex == 2u);
}

TEST_CASE("NormalizeDataDirForStorage preserves relative and custom user data paths", "[client_config]")
{
    ScopedTempDir temp;
    const auto appDir = temp.root / "app";
    const auto dataRoot = appDir / "data";
    const auto builtInData = dataRoot / "1525";
    const auto customRelData = appDir / "custom_brushes";
    const auto externalData = temp.root / "external_data" / "1525-Custom";
    std::filesystem::create_directories(builtInData);
    std::filesystem::create_directories(customRelData);
    std::filesystem::create_directories(externalData);

    REQUIRE(NormalizeDataDirForStorage((builtInData).string(), dataRoot, appDir) == "1525");
    REQUIRE(NormalizeDataDirForStorage("data/1525", dataRoot, appDir) == "1525");
    REQUIRE(NormalizeDataDirForStorage("data\\1525", dataRoot, appDir) == "1525");
    REQUIRE(NormalizeDataDirForStorage("custom_brushes", dataRoot, appDir) == "custom_brushes");
    REQUIRE(NormalizeDataDirForStorage(externalData.string(), dataRoot, appDir) == ToNativePathString(externalData));

    ClientAssetResolveRequest customRelReq;
    customRelReq.rawDataDir = "custom_brushes";
    customRelReq.dataSource = DataSourceKind::Proto;
    customRelReq.appDir = appDir;
    customRelReq.dataRootDir = dataRoot;
    REQUIRE(ResolveClientAssets(customRelReq).resolvedDataDir == "custom_brushes");

    ClientAssetResolveRequest externalReq;
    externalReq.rawDataDir = externalData.string();
    externalReq.dataSource = DataSourceKind::Proto;
    externalReq.appDir = appDir;
    externalReq.dataRootDir = dataRoot;
    REQUIRE(ResolveClientAssets(externalReq).resolvedDataDir == ToNativePathString(externalData));

    SECTION("dataRootDir raw relative match takes precedence over appDir data/ prefix")
    {
        const auto nestedData = dataRoot / "data" / "1525";
        std::filesystem::create_directories(nestedData);
        REQUIRE(NormalizeDataDirForStorage("data/1525", dataRoot, appDir) == "data/1525");
        REQUIRE(NormalizeDataDirForStorage("1525", dataRoot, appDir) == "1525");
    }

    SECTION("SanitizeAssetRelativePath preserves UTF-8 relative paths")
    {
        const std::string utf8Rel = "zas\xC3\xB3\xC5\x82/appearances-1.dat";
        REQUIRE(SanitizeAssetRelativePath(utf8Rel, {}, "appearances.dat") == utf8Rel);
    }
}

TEST_CASE("DidLoadedAssetsChange keeps reload warning pending across repeated Apply until reload or revert", "[client_config]")
{
    LoadedClientAssetSnapshot baseline;
    baseline.versionId = "10.98";
    baseline.clientPath = "C:\\Clients\\Tibia1098\\";
    baseline.dataDirectory = "1098";
    baseline.metadataFile = "Tibia.dat";
    baseline.spritesFile = "Tibia.spr";
    baseline.itemsDbFile = "";
    baseline.definitionMode = ItemDefinitionMode::DatOtb;
    baseline.extended = true;

    ClientConfigDraft unchanged;
    unchanged.name = "10.98";
    unchanged.clientPath = "C:\\Clients\\Tibia1098";
    unchanged.dataDirectory = "1098";
    unchanged.metadataFile = "Tibia.dat";
    unchanged.spritesFile = "Tibia.spr";
    unchanged.definitionMode = ItemDefinitionMode::DatOtb;
    unchanged.extended = true;

    REQUIRE_FALSE(DidLoadedAssetsChange(baseline, unchanged));
    REQUIRE_FALSE(DidLoadedAssetsChange(std::nullopt, unchanged));

    // Apply #1 changes path -> reload required; Apply #2 / Save before reload still sees divergence.
    ClientConfigDraft modified = unchanged;
    modified.clientPath = "C:\\Clients\\Tibia1098_Alt";
    REQUIRE(DidLoadedAssetsChange(baseline, modified));
    REQUIRE(DidLoadedAssetsChange(baseline, modified));

    // Reverting to baseline clears the reload requirement.
    REQUIRE_FALSE(DidLoadedAssetsChange(baseline, unchanged));

    // DatOnly ignores hidden itemsDbPath changes.
    ClientConfigDraft datOnly = unchanged;
    datOnly.definitionMode = ItemDefinitionMode::DatOnly;
    datOnly.itemsDbPath = "ignored/items.otb";
    LoadedClientAssetSnapshot datBaseline = baseline;
    datBaseline.definitionMode = ItemDefinitionMode::DatOnly;
    REQUIRE_FALSE(DidLoadedAssetsChange(datBaseline, datOnly));

    // Version change crossing DatFormat boundary (860 -> 780) requires reload, whereas same DatFormat (860 -> 870) does not.
    REQUIRE(ResolveDatFormatForVersion(1098) == DAT_FORMAT_1057);
    REQUIRE(ResolveDatFormatForVersion(860) == DAT_FORMAT_86);
    REQUIRE(ResolveDatFormatForVersion(870) == DAT_FORMAT_86);
    REQUIRE(ResolveDatFormatForVersion(854) == DAT_FORMAT_78);
    REQUIRE(ResolveDatFormatForVersion(780) == DAT_FORMAT_78);

    LoadedClientAssetSnapshot dat860Baseline = baseline;
    dat860Baseline.datFormat = DAT_FORMAT_86;
    ClientConfigDraft dat870 = unchanged;
    dat870.version = 870;
    REQUIRE_FALSE(DidLoadedAssetsChange(dat860Baseline, dat870));

    ClientConfigDraft dat780 = unchanged;
    dat780.version = 780;
    REQUIRE(DidLoadedAssetsChange(dat860Baseline, dat780));

    // Protobuf profiles do not use legacy DAT parser format.
    LoadedClientAssetSnapshot protoBaseline = baseline;
    protoBaseline.definitionMode = ItemDefinitionMode::ProtobufOnly;
    protoBaseline.datFormat = DAT_FORMAT_UNKNOWN;
    ClientConfigDraft protoCandidate = unchanged;
    protoCandidate.definitionMode = ItemDefinitionMode::ProtobufOnly;
    protoCandidate.version = 1525;
    REQUIRE_FALSE(DidLoadedAssetsChange(protoBaseline, protoCandidate));
}

TEST_CASE("ResolveCommittedItemsDbPath and CanSwitchOrCommitClientDraft guard pending detection", "[client_config]")
{
    REQUIRE(CanSwitchOrCommitClientDraft(false));
    REQUIRE_FALSE(CanSwitchOrCommitClientDraft(true));

    // User-edited override is preserved verbatim even while detection runs.
    REQUIRE(ResolveCommittedItemsDbPath("C:\\Custom\\items.otb", true, false, false, "C:\\Clients\\ClientB") == "C:\\Custom\\items.otb");
    REQUIRE(ResolveCommittedItemsDbPath("C:\\Custom\\items.otb", true, false, true, "C:\\Clients\\ClientB") == "C:\\Custom\\items.otb");

    // Automatic path is rejected while detection is still pending or when it came from a different client folder.
    REQUIRE(ResolveCommittedItemsDbPath("C:\\Clients\\ClientA\\items.otb", false, true, true, "C:\\Clients\\ClientB").empty());
    REQUIRE(ResolveCommittedItemsDbPath("C:\\Clients\\ClientA\\items.otb", false, true, false, "C:\\Clients\\ClientB").empty());

    // Automatic path matching current clientRootDir / items.otb succeeds once detection is idle.
    ScopedTempDir temp;
    const auto clientDir = temp.root / "ClientB";
    const auto itemsOtb = clientDir / "items.otb";
    REQUIRE(ResolveCommittedItemsDbPath(itemsOtb.string(), false, true, false, clientDir.string()) == itemsOtb.string());

    // IsAutoItemsDbFromClientPath preserves provenance across draft reloads when matching client items.otb.
    ClientConfigDraft autoDraft;
    autoDraft.itemsDbPath = itemsOtb.string();
    autoDraft.itemsDbUserOverwritten = false;

    ClientAssetResolveResult autoRes;
    autoRes.resolvedItemsDb = (clientDir / "." / "items.otb").string();
    autoRes.itemsDbFromClientPath = true;
    REQUIRE(IsAutoItemsDbFromClientPath(autoDraft, autoRes));

    ClientConfigDraft userDraft = autoDraft;
    userDraft.itemsDbUserOverwritten = true;
    REQUIRE_FALSE(IsAutoItemsDbFromClientPath(userDraft, autoRes));

    ClientAssetResolveResult dataRes = autoRes;
    dataRes.itemsDbFromClientPath = false;
    REQUIRE_FALSE(IsAutoItemsDbFromClientPath(autoDraft, dataRes));

    ClientConfigDraft customPathDraft = autoDraft;
    customPathDraft.itemsDbPath = (temp.root / "OtherClient" / "items.otb").string();
    REQUIRE_FALSE(IsAutoItemsDbFromClientPath(customPathDraft, autoRes));
}

TEST_CASE("ResolveDataSourceSwitch preserves unmatched existing version and compatibility fields", "[client_config]")
{
    ClientConfigDraft tpl1098;
    tpl1098.name = "10.98";
    tpl1098.version = 1098;
    tpl1098.definitionMode = ItemDefinitionMode::DatOtb;

    ClientConfigDraft tpl1525;
    tpl1525.name = "15.25";
    tpl1525.version = 1525;
    tpl1525.definitionMode = ItemDefinitionMode::ProtobufOnly;

    std::vector<ClientConfigDraft> templates = {tpl1098, tpl1525};

    ClientConfigDraft draft;
    draft.name = "Custom 15.30";
    draft.baseTemplate = "15.25";
    draft.version = 1530;
    draft.otbId = 65;
    draft.otbMajor = 3;
    draft.otbmVersions = {4, 5};
    draft.definitionMode = ItemDefinitionMode::DatOtb;

    const auto res = ResolveDataSourceSwitch(templates, draft, DataSourceKind::Dat);
    REQUIRE(draft.definitionMode == ItemDefinitionMode::DatOnly);
    REQUIRE(draft.version == 1530u);
    REQUIRE(draft.otbId == 65u);
    REQUIRE(draft.otbMajor == 3u);
    REQUIRE(draft.otbmVersions == std::vector<int> {4, 5});
    REQUIRE(res.selectedIndex >= 0);
    REQUIRE(res.entries[static_cast<size_t>(res.selectedIndex)].version == 1530u);
    REQUIRE_FALSE(res.entries[static_cast<size_t>(res.selectedIndex)].isCustomAction);

    // FindVersionSelectionIndex still finds explicit baseTemplate vs fallback version.
    const auto protoEntries = BuildVersionComboEntries(templates, DataSourceKind::Proto, false);
    REQUIRE(FindVersionSelectionIndex(protoEntries, "15.25", 1530u, false) == 0);
    REQUIRE(FindVersionSelectionIndex(protoEntries, "", 1525u, false) == 0);
}
