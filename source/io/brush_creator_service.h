//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_IO_BRUSH_CREATOR_SERVICE_H_
#define RME_IO_BRUSH_CREATOR_SERVICE_H_

#include "brushes/creator/brush_creator_model.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Writes a Brush Creator export into the loaded client's data folder (issue #1150).
//
// New borders and brushes go to brush_creator.xml next to the client's own border and brush files. A
// materials.xml section that loads a folder picks the new file up by itself; a section with only file
// includes gets an include for it (materials.xml is rewritten). The ground brush can be added to an
// existing Terrain tileset chosen by the author (that file is rewritten). The writes are all-or-nothing:
// a failed write restores the files already written. The data is used after File > Reload Data Files.
namespace BrushCreatorService {

	struct ExportRequest {
		BrushCreator::ExportInput input;
		std::string terrain_tileset; // existing Terrain tileset for the ground brush; empty for none
	};

	struct ExportResult {
		bool ok = false;
		std::string error;
		std::optional<uint32_t> border_id;
		std::vector<std::string> written_files; // when ok
		std::vector<std::string> not_restored; // when a failed export could not put these files back
	};

	[[nodiscard]] ExportResult Export(const ExportRequest& request);

	// Names of the Terrain palette's tilesets, for the tileset choice.
	[[nodiscard]] std::vector<std::string> TerrainTilesets();

} // namespace BrushCreatorService

#endif
