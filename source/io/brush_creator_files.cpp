//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "io/brush_creator_files.h"

#include "ext/pugixml.hpp"
#include "io/collection_tileset_xml.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace BrushCreatorFiles {

	namespace {

		namespace fs = std::filesystem;

		// XML attributes are UTF-8; the loader also accepts '\' as a separator.
		fs::path PathFromXml(std::string_view text) {
			std::string forward(text);
			std::ranges::replace(forward, '\\', '/');
			return fs::path(std::u8string(forward.begin(), forward.end()));
		}

		bool DeclaresTileset(const fs::path& file, std::string_view tileset_name) {
			pugi::xml_document doc;
			if (!doc.load_file(file.wstring().c_str())) {
				return false;
			}
			const pugi::xml_node tileset = doc.child("tileset");
			return tileset && rme::collection::EqualsCollectionNameIgnoreCase(tileset.attribute("name").as_string(), tileset_name);
		}

		// The XML files of an include folder, in a fixed order.
		std::vector<fs::path> XmlFilesIn(const fs::path& folder, bool subfolders) {
			std::vector<fs::path> files;
			std::error_code ec;
			const auto add = [&files](const fs::directory_entry& entry) {
				std::error_code entry_ec;
				if (entry.is_regular_file(entry_ec) && entry.path().extension() == ".xml") {
					files.push_back(entry.path());
				}
			};
			if (subfolders) {
				for (const auto& entry : fs::recursive_directory_iterator(folder, ec)) {
					add(entry);
				}
			} else {
				for (const auto& entry : fs::directory_iterator(folder, ec)) {
					add(entry);
				}
			}
			std::ranges::sort(files);
			return files;
		}

	} // namespace

	bool WriteBytes(const fs::path& path, std::string_view bytes) {
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		if (!out) {
			return false;
		}
		out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
		out.close(); // flushes: a write error that only shows up now fails the stream too
		return !out.fail();
	}

	bool SaveDocument(const pugi::xml_document& doc, const fs::path& path) {
		std::ostringstream text;
		doc.save(text, "    ", pugi::format_default, pugi::encoding_utf8);
		return WriteBytes(path, text.str());
	}

	std::optional<fs::path> FindTilesetFile(const fs::path& palettes_xml, std::string_view palette_name, std::string_view tileset_name) {
		pugi::xml_document palettes;
		if (!palettes.load_file(palettes_xml.wstring().c_str())) {
			return std::nullopt;
		}
		const fs::path base = palettes_xml.parent_path();
		const pugi::xml_node root = rme::collection::PalettesRoot(palettes);
		for (pugi::xml_node palette = root.child("palette"); palette; palette = palette.next_sibling("palette")) {
			if (!rme::collection::EqualsCollectionNameIgnoreCase(palette.attribute("name").as_string(), palette_name)) {
				continue;
			}
			for (pugi::xml_node tileset = palette.child("tileset"); tileset; tileset = tileset.next_sibling("tileset")) {
				for (pugi::xml_node include = tileset.child("include"); include; include = include.next_sibling("include")) {
					std::vector<fs::path> candidates;
					if (const pugi::xml_attribute file = include.attribute("file")) {
						candidates.push_back(base / PathFromXml(file.as_string()));
					} else if (const pugi::xml_attribute folder = include.attribute("folder")) {
						candidates = XmlFilesIn(base / PathFromXml(folder.as_string()), include.attribute("subfolders").as_bool(false));
					}
					for (const fs::path& candidate : candidates) {
						if (DeclaresTileset(candidate, tileset_name)) {
							return candidate;
						}
					}
				}
			}
		}
		return std::nullopt;
	}

} // namespace BrushCreatorFiles
