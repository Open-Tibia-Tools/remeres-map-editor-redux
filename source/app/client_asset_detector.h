#ifndef RME_CLIENT_ASSET_DETECTOR_H_
#define RME_CLIENT_ASSET_DETECTOR_H_

#include <optional>
#include <string>
#include <vector>

#include <wx/filename.h>

#include "app/client_asset_probe.h"
#include "app/client_version.h"

struct ClientAssetDetectionResult {
	std::optional<std::string> metadata_file_name;
	std::optional<std::string> sprites_file_name;
	std::optional<uint32_t> dat_signature;
	std::optional<uint32_t> spr_signature;
	std::optional<DatFormat> dat_format;
	std::optional<bool> transparency;
	std::optional<bool> extended;
	std::optional<bool> frame_durations;
	std::optional<bool> frame_groups;
	std::vector<std::string> warnings;
};

class ClientAssetDetector {
public:
	[[nodiscard]] static ClientAssetDetectionResult detect(const ClientVersion& client);
	// Reads transparency (RGB vs RGBA sprites) and extended (u16 vs u32 sprite count)
	// from a .spr file by sampling sprites spread over its index. Undecided flags are nullopt.
	[[nodiscard]] static client_asset_probe::SpriteFileFlags detectSpriteFlags(const wxFileName& spr_path);

private:
    static void internalDetectSprDat(const ClientVersion& client, ClientAssetDetectionResult& result);
    static void internalDetectProtobuf(const ClientVersion& client, ClientAssetDetectionResult& result);
};

#endif
