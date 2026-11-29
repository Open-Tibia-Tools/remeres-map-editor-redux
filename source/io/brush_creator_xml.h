//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_IO_BRUSH_CREATOR_XML_H_
#define RME_IO_BRUSH_CREATOR_XML_H_

#include "brushes/creator/brush_creator_model.h"
#include "ext/pugixml.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Brush Creator export (issue #1150): the XML the editor's own data uses, built on pugixml nodes so it
// is tested without files. Writing the files is BrushCreatorService's job.
namespace BrushCreatorXml {

	// File the creator writes its entries to, next to the client's own data files.
	inline constexpr std::string_view kCreatorFileName = "brush_creator.xml";

	// <border id="..."> with one <borderitem edge item> per assigned edge, in edge order. `label`
	// (e.g. the ground's name) goes into a comment before it; empty for none.
	pugi::xml_node AppendBorder(pugi::xml_node materials, uint32_t id, const BrushCreator::BorderDraft& border, std::string_view label);

	// <brush name type="ground" server_lookid z-order> with its <item id chance> entries and, when
	// `border_id` is set, <border align="outer" id>. The look id is the first item's. Expects a draft
	// that passed BrushCreator::Validate (every chance set).
	pugi::xml_node AppendGroundBrush(pugi::xml_node materials, const BrushCreator::GroundDraft& ground, std::optional<uint32_t> border_id);

	// Where a materials.xml section (<borders>, <brushes>) loads files from.
	struct SectionTarget {
		enum class Kind {
			None, // the section is missing or has no include
			Folder, // <include folder>: every XML file in it is loaded, so a new file needs no include
			File, // only <include file>: a new file needs its own include
		};
		Kind kind = Kind::None;
		std::string relative_dir; // relative to materials.xml, with a trailing '/', or empty
	};

	[[nodiscard]] SectionTarget ResolveSectionTarget(pugi::xml_node materials, std::string_view section_name);

	// Adds <include file="<relative_dir>brush_creator.xml"/> to the section unless it is already there.
	// Returns true when the document changed.
	bool EnsureCreatorInclude(pugi::xml_node materials, std::string_view section_name, std::string_view relative_dir);

} // namespace BrushCreatorXml

#endif
