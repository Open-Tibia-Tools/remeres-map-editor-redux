#include "ui/welcome/startup_formatters.h"
#include <filesystem>
#include <format>

#include "app/client_version.h"
#include "ui/theme.h"
#include "ui/theme_contrast.h"
#include "ui/welcome/startup_map_presentation.h"
#include "util/image_manager.h"

namespace {

    ThemeRgb ToRgb(const wxColour& colour) noexcept
    {
        return ThemeRgb {
            .r = colour.Red(),
            .g = colour.Green(),
            .b = colour.Blue(),
        };
    }

    wxColour HighlightToColour(rme::ui::welcome::FieldCompatHighlight highlight)
    {
        using rme::ui::welcome::FieldCompatHighlight;
        const ThemeRgb card_bg = ToRgb(Theme::Get(Theme::Role::RaisedSurface));
        if (highlight == FieldCompatHighlight::Match) {
            const ThemeRgb ok
                = PickAccessibleForeground(card_bg, ToRgb(Theme::Get(Theme::Role::Success)), ToRgb(Theme::Get(Theme::Role::Text)));
            return wxColour(ok.r, ok.g, ok.b);
        }
        if (highlight == FieldCompatHighlight::Mismatch) {
            const ThemeRgb warn
                = PickAccessibleForeground(card_bg, ToRgb(Theme::Get(Theme::Role::Warning)), ToRgb(Theme::Get(Theme::Role::Error)));
            return wxColour(warn.r, warn.g, warn.b);
        }
        return wxNullColour;
    }

    std::vector<uint32_t> CollectClientSupportedOtbm(const ClientVersion* client)
    {
        std::vector<uint32_t> versions;
        if (!client) {
            return versions;
        }
        for (const auto map_version : client->getMapVersionsSupported()) {
            versions.push_back(static_cast<uint32_t>(static_cast<int>(map_version) + 1));
        }
        return versions;
    }

wxString fallbackValue(const wxString& value) {
	return value.empty() ? wxString("-") : value;
}

wxString formatUnsigned(uint32_t value) {
	return value == 0 ? wxString("-") : wxstr(std::format("{}", value));
}

wxString formatMapDescription(const OTBMStartupPeekResult* info) {
	if (!info || info->description.empty()) {
		return "-";
	}
	return info->description;
}

wxString formatMapClientVersion(const OTBMStartupPeekResult* info) {
	if (!info || info->has_error) {
		return "-";
	}

    ClientVersion* matched_client = ClientVersion::getByItemsVersionOrCatalog(info->items_major_version, info->items_minor_version);
    if (!matched_client) {
        matched_client = ClientVersion::getBestMatchOrCatalog(info->items_minor_version);
    }
	if (!matched_client) {
		return "-";
	}

	const wxString client_name = wxstr(matched_client->getName());
	if (!client_name.empty()) {
		return client_name;
	}

	return matched_client->getVersion() > 0 ? wxstr(std::format("{}", matched_client->getVersion())) : wxString("-");
}

wxString formatMapDimensions(const OTBMStartupPeekResult* info) {
	if (!info || info->width == 0 || info->height == 0) {
		return "-";
	}

	return wxstr(std::format("{} x {} tiles", info->width, info->height));
}

wxString formatOtbmVersions(ClientVersion* client) {
	if (!client) {
		return "-";
	}

	wxString value;
	for (const auto map_version : client->getMapVersionsSupported()) {
		if (!value.empty()) {
			value += ", ";
		}
		value += wxstr(std::format("{}", static_cast<int>(map_version) + 1));
	}
	return value.empty() ? wxString("-") : value;
}

wxString formatClientDescription(ClientVersion* client) {
	if (!client) {
		return "-";
	}

	const wxString description = wxstr(client->getDescription());
	return description.empty() ? wxString("-") : description;
}

wxString formatClientConfigType(ClientVersion* client) {
	if (!client) {
		return "-";
	}

	const wxString config_type = wxstr(client->getConfigType());
	return config_type.empty() ? wxString("-") : config_type;
}
} // namespace

std::vector<StartupInfoField> BuildStartupMapFields(const OTBMStartupPeekResult* info, const ClientVersion* compared_client)
{
    const wxString error_description
        = (info != nullptr && info->has_error && !info->error_message.empty()) ? info->error_message : wxString("-");
    const wxColour error_colour
        = (info != nullptr && info->has_error) ? HighlightToColour(rme::ui::welcome::FieldCompatHighlight::Mismatch) : wxNullColour;

	if (!info || info->has_error) {
		return {
			{ "Map Name", "-", std::string(ICON_FILE), wxNullColour, false },
			{ "Client Version", "-", std::string(ICON_CIRCLE_INFO), wxNullColour, false },
			{ "Dimensions", "-", std::string(ICON_LIST), wxNullColour, true },
			{ "OTBM Version", "-", std::string(ICON_LIST), wxNullColour, false },
            {"Items Major", "-", std::string(ICON_LIST), wxNullColour, false},
            {"Items Minor", "-", std::string(ICON_LIST), wxNullColour, true},
			{ "House File", "-", std::string(ICON_FILE), wxNullColour, false },
			{ "Spawn File", "-", std::string(ICON_FILE), wxNullColour, false },
            {"Compression", "-", std::string(ICON_FILE_ZIPPER), wxNullColour, false},
			{ "Description", error_description, std::string(ICON_FILE_LINES), error_colour, false },
		};
	}

    const bool has_map = true;
    const bool has_client = compared_client != nullptr;
    const std::vector<uint32_t> client_otbms = CollectClientSupportedOtbm(compared_client);
    const wxColour otbm_colour
        = HighlightToColour(rme::ui::welcome::EvaluateOtbmSupportedCompat(info->otbm_version, client_otbms, has_map, has_client));
    const wxColour major_colour = HighlightToColour(rme::ui::welcome::EvaluateVersionFieldCompat(
        info->items_major_version, compared_client ? compared_client->getOtbMajor() : 0, has_map, has_client
    ));
    const wxColour minor_colour = HighlightToColour(rme::ui::welcome::EvaluateVersionFieldCompat(
        info->items_minor_version, compared_client ? compared_client->getOtbId() : 0, has_map, has_client
    ));

	std::vector<StartupInfoField> fields = {
		{ "Map Name", fallbackValue(info->map_name), std::string(ICON_FILE), wxNullColour, false },
		{ "Client Version", formatMapClientVersion(info), std::string(ICON_CIRCLE_INFO), wxNullColour, false },
		{ "Dimensions", formatMapDimensions(info), std::string(ICON_LIST), wxNullColour, true },
        {"OTBM Version", info->otbm_version > 0 ? wxstr(std::format("{}", info->otbm_version)) : wxString("-"), std::string(ICON_LIST),
         otbm_colour, false},
        {"Items Major", formatUnsigned(info->items_major_version), std::string(ICON_LIST), major_colour, false},
        {"Items Minor", formatUnsigned(info->items_minor_version), std::string(ICON_LIST), minor_colour, true},
		{ "House File", fallbackValue(info->house_xml_file), std::string(ICON_FILE), wxNullColour, false },
	};

	if (info->otbm_version == 5) {
		const wxString monster_file = !info->monster_xml_file.empty() ? info->monster_xml_file : info->spawn_xml_file;
        fields.push_back({"Monster Spawn", fallbackValue(monster_file), std::string(ICON_FILE), wxNullColour, false});
        fields.push_back({"NPC Spawn", fallbackValue(info->npc_xml_file), std::string(ICON_FILE), wxNullColour, false});
		fields.push_back({ "Zone File", fallbackValue(info->zone_xml_file), std::string(ICON_FILE), wxNullColour, false });
	} else {
		fields.push_back({ "Spawn File", fallbackValue(info->spawn_xml_file), std::string(ICON_FILE), wxNullColour, false });
	}

    fields.push_back({"Compression", info->is_compressed ? "GZIP" : "None", std::string(ICON_FILE_ZIPPER), wxNullColour, false});
	fields.push_back({ "Description", formatMapDescription(info), std::string(ICON_FILE_LINES), wxNullColour, false });

	return fields;
}

std::vector<StartupInfoField> BuildStartupClientFields(ClientVersion* client, const OTBMStartupPeekResult* compared_map)
{
	if (!client) {
		return {
			{ "Client Name", "-", std::string(ICON_HARD_DRIVE), wxNullColour, false },
			{ "Client Version", "-", std::string(ICON_CIRCLE_INFO), wxNullColour, false },
			{ "Data Directory", "-", std::string(ICON_FOLDER), wxNullColour, true },
			{ "OTBM Version", "-", std::string(ICON_LIST), wxNullColour, false },
            {"Items Major", "-", std::string(ICON_LIST), wxNullColour, false},
            {"Items Minor", "-", std::string(ICON_LIST), wxNullColour, true},
            {"Config Type", "-", std::string(ICON_GEAR), wxNullColour, false},
			{ "DAT Signature", "-", std::string(ICON_FILE), wxNullColour, false },
			{ "SPR Signature", "-", std::string(ICON_FILE), wxNullColour, false },
            {"Description", "-", std::string(ICON_FILE_LINES), wxNullColour, false},
		};
	}

    const bool has_map = compared_map != nullptr && !compared_map->has_error;
    const bool has_client = true;
    const std::vector<uint32_t> client_otbms = CollectClientSupportedOtbm(client);
    const wxColour otbm_colour = HighlightToColour(
        rme::ui::welcome::EvaluateOtbmSupportedCompat(compared_map ? compared_map->otbm_version : 0, client_otbms, has_map, has_client)
    );
    const wxColour major_colour = HighlightToColour(rme::ui::welcome::EvaluateVersionFieldCompat(
        compared_map ? compared_map->items_major_version : 0, client->getOtbMajor(), has_map, has_client
    ));
    const wxColour minor_colour = HighlightToColour(rme::ui::welcome::EvaluateVersionFieldCompat(
        compared_map ? compared_map->items_minor_version : 0, client->getOtbId(), has_map, has_client
    ));

	return {
		{ "Client Name", wxstr(client->getName()), std::string(ICON_HARD_DRIVE), wxNullColour, false },
		{ "Client Version", wxstr(std::format("{}", client->getVersion())), std::string(ICON_CIRCLE_INFO), wxNullColour, false },
		{ "Data Directory", wxstr(client->getDataDirectory()), std::string(ICON_FOLDER), wxNullColour, true },
        {"OTBM Version", formatOtbmVersions(client), std::string(ICON_LIST), otbm_colour, false},
        {"Items Major", wxstr(std::format("{}", client->getOtbMajor())), std::string(ICON_LIST), major_colour, false},
        {"Items Minor", wxstr(std::format("{}", client->getOtbId())), std::string(ICON_LIST), minor_colour, true},
        {"Config Type", formatClientConfigType(client), std::string(ICON_GEAR), wxNullColour, false},
		{ "DAT Signature", wxstr(std::format("{:X}", client->getDatSignature())), std::string(ICON_FILE), wxNullColour, false },
		{ "SPR Signature", wxstr(std::format("{:X}", client->getSprSignature())), std::string(ICON_FILE), wxNullColour, false },
        {"Description", formatClientDescription(client), std::string(ICON_FILE_LINES), wxNullColour, false},
	};
}

wxString FormatStartupClientPath(const wxString& full_path) {
	if (full_path.empty()) {
		return "-";
	}

	std::filesystem::path path(nstr(full_path));
	if (path.empty()) {
		return full_path;
	}
	if (path.filename().empty()) {
		path = path.parent_path();
	}

	const std::string leaf = path.filename().string();
	const std::string parent = path.parent_path().filename().string();
	if (!parent.empty() && !leaf.empty()) {
		return wxstr(parent + std::string(1, std::filesystem::path::preferred_separator) + leaf);
	}
	if (!leaf.empty()) {
		return wxstr(leaf);
	}
	return full_path;
}
