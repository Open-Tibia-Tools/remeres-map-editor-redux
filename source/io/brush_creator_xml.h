//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_IO_BRUSH_CREATOR_XML_H_
#define RME_IO_BRUSH_CREATOR_XML_H_

#include "brushes/creator/brush_creator_model.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace pugi {
	class xml_node;
	class xml_document;
}

// Brush Creator export (issue #1150): the XML the editor's own data uses, built on pugixml nodes so it
// is tested without files. Writing the files is BrushCreatorService's job.
namespace BrushCreatorXml {

	// File the creator writes its entries to, next to the client's own data files.
	inline constexpr std::string_view kCreatorFileName = "brush_creator.xml";

	// <border id="..."> with one <borderitem edge item> per assigned edge, in edge order. `label`
	// (e.g. the ground's name) goes into a comment before it; empty for none.
	pugi::xml_node AppendBorder(pugi::xml_node materials, uint32_t id, const BrushCreator::BorderDraft& border, std::string_view label);

	// `text` made safe for an XML comment: a space breaks up every "--" and follows a closing '-'.
	[[nodiscard]] std::string CommentText(std::string_view text);

	// Item id -> brush name for every <item id> of the <brush> entries (walls: of their <wall> blocks)
	// in a creator file: what an earlier export assigned, also before the data files are reloaded.
	[[nodiscard]] std::map<uint16_t, std::string> ExportedBrushItems(pugi::xml_node materials);

	// <brush name type="ground" server_lookid z-order> with its <item id chance> entries and, when
	// `border_id` is set, <border align="outer" id>. The look id is the first item's. Expects a draft
	// that passed BrushCreator::Validate (every chance set).
	pugi::xml_node AppendGroundBrush(pugi::xml_node materials, const BrushCreator::GroundDraft& ground, std::optional<uint32_t> border_id);

	// <brush name type="wall" server_lookid> with one <wall type> per alignment that has items, in
	// alignment order, each with its <item id chance> entries. Expects a validated draft.
	pugi::xml_node AppendWallBrush(pugi::xml_node materials, const BrushCreator::WallDraft& wall);

	// <brush name type="doodad" server_lookid draggable on_blocking one_size redo_borders thickness="a/b">
	// with one <item id chance> per item. Expects a validated draft.
	pugi::xml_node AppendDoodadBrush(pugi::xml_node materials, const BrushCreator::DoodadDraft& doodad);

	// A new tileset file: the XML declaration and an empty <tileset name>, which it returns.
	pugi::xml_node InitTilesetDocument(pugi::xml_document& doc, std::string_view name);

	// Where a materials.xml section (<borders>, <brushes>) loads files from.
	struct SectionTarget {
		enum class Kind {
			None, // the section is missing or has no include
			Folder, // <include folder>: every XML file in it is loaded, so a new file needs no include
			File, // only <include file>: a new file needs its own include
		};
		Kind kind = Kind::None;
		std::string relative_dir; // relative to materials.xml, '/' separators, with a trailing '/', or empty
	};

	[[nodiscard]] SectionTarget ResolveSectionTarget(pugi::xml_node materials, std::string_view section_name);

	// Adds <include file="<relative_dir>brush_creator.xml"/> to the section unless it is already there.
	// Returns true when the document changed.
	bool EnsureCreatorInclude(pugi::xml_node materials, std::string_view section_name, std::string_view relative_dir);

} // namespace BrushCreatorXml

#endif
