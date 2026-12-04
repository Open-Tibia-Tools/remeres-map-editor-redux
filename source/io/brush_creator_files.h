//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_IO_BRUSH_CREATOR_FILES_H_
#define RME_IO_BRUSH_CREATOR_FILES_H_

#include <filesystem>
#include <optional>
#include <string_view>

namespace pugi {
	class xml_document;
}

// Brush Creator export (issue #1150): the file work that needs no editor state, so it is tested on
// temporary folders. BrushCreatorService decides what to write.
namespace BrushCreatorFiles {

	// Writes `bytes` over `path`. True only when the write and the close both succeeded, so a failure
	// that shows up only when the buffered bytes reach the disk is reported too.
	[[nodiscard]] bool WriteBytes(const std::filesystem::path& path, std::string_view bytes);

	// Saves `doc` as the editor writes its data files (four-space indent, UTF-8) through WriteBytes.
	[[nodiscard]] bool SaveDocument(const pugi::xml_document& doc, const std::filesystem::path& path);

	// The file that declares <tileset name="tileset_name"> for the palette `palette_name` of `palettes_xml`
	// (names compared case-insensitively). Follows the palette's <include file> and <include folder>
	// entries (with subfolders="true", nested folders too), so a tileset whose file is named differently
	// from the tileset is found. nullopt when no included file declares it.
	[[nodiscard]] std::optional<std::filesystem::path> FindTilesetFile(const std::filesystem::path& palettes_xml, std::string_view palette_name, std::string_view tileset_name);

} // namespace BrushCreatorFiles

#endif
