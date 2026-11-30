//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "io/brush_creator_xml.h"

#include <format>
#include <string>
#include <vector>

namespace BrushCreatorXml {

	namespace {

		std::string DirectoryOf(std::string_view path) {
			const size_t slash = path.find_last_of("/\\");
			return slash == std::string_view::npos ? std::string() : std::string(path.substr(0, slash + 1));
		}

		std::string WithTrailingSlash(std::string_view folder) {
			std::string out(folder);
			if (!out.empty() && out.back() != '/' && out.back() != '\\') {
				out.push_back('/');
			}
			return out;
		}

	} // namespace

	pugi::xml_node AppendBorder(pugi::xml_node materials, uint32_t id, const BrushCreator::BorderDraft& border, std::string_view label) {
		if (!label.empty()) {
			materials.append_child(pugi::node_comment).set_value((" " + std::string(label) + " ").c_str());
		}
		pugi::xml_node node = materials.append_child("border");
		node.append_attribute("id").set_value(id);
		for (const BrushCreator::Edge edge : BrushCreator::AllEdges()) {
			const std::optional<uint16_t> item = border.at(edge);
			if (!item) {
				continue;
			}
			pugi::xml_node entry = node.append_child("borderitem");
			entry.append_attribute("edge").set_value(std::string(BrushCreator::EdgeKey(edge)).c_str());
			entry.append_attribute("item").set_value(static_cast<unsigned int>(*item));
		}
		return node;
	}

	pugi::xml_node AppendGroundBrush(pugi::xml_node materials, const BrushCreator::GroundDraft& ground, std::optional<uint32_t> border_id) {
		pugi::xml_node node = materials.append_child("brush");
		node.append_attribute("name").set_value(ground.name.c_str());
		node.append_attribute("type").set_value("ground");
		if (!ground.variants.empty()) {
			node.append_attribute("server_lookid").set_value(static_cast<unsigned int>(ground.variants.front().id));
		}
		node.append_attribute("z-order").set_value(ground.z_order);
		for (const BrushCreator::GroundVariant& variant : ground.variants) {
			pugi::xml_node item = node.append_child("item");
			item.append_attribute("id").set_value(static_cast<unsigned int>(variant.id));
			item.append_attribute("chance").set_value(variant.chance.value_or(0)); // Validate rejects a missing chance
		}
		if (border_id) {
			pugi::xml_node border = node.append_child("border");
			border.append_attribute("align").set_value("outer");
			border.append_attribute("id").set_value(*border_id);
		}
		return node;
	}

	pugi::xml_node AppendWallBrush(pugi::xml_node materials, const BrushCreator::WallDraft& wall) {
		pugi::xml_node node = materials.append_child("brush");
		node.append_attribute("name").set_value(wall.name.c_str());
		node.append_attribute("type").set_value("wall");
		if (const std::optional<uint16_t> look = wall.LookId()) {
			node.append_attribute("server_lookid").set_value(static_cast<unsigned int>(*look));
		}
		for (const BrushCreator::WallAlignment alignment : BrushCreator::AllWallAlignments()) {
			const std::vector<BrushCreator::WallItem>& items = wall.at(alignment);
			if (items.empty()) {
				continue;
			}
			pugi::xml_node block = node.append_child("wall");
			block.append_attribute("type").set_value(std::string(BrushCreator::WallAlignmentKey(alignment)).c_str());
			for (const BrushCreator::WallItem& entry : items) {
				pugi::xml_node item = block.append_child("item");
				item.append_attribute("id").set_value(static_cast<unsigned int>(entry.id));
				item.append_attribute("chance").set_value(entry.chance.value_or(0)); // Validate rejects a missing chance
			}
		}
		return node;
	}

	pugi::xml_node AppendDoodadBrush(pugi::xml_node materials, const BrushCreator::DoodadDraft& doodad) {
		pugi::xml_node node = materials.append_child("brush");
		node.append_attribute("name").set_value(doodad.name.c_str());
		node.append_attribute("type").set_value("doodad");
		if (!doodad.items.empty()) {
			node.append_attribute("server_lookid").set_value(static_cast<unsigned int>(doodad.items.front().id));
		}
		node.append_attribute("draggable").set_value(doodad.draggable);
		node.append_attribute("on_blocking").set_value(doodad.on_blocking);
		node.append_attribute("one_size").set_value(doodad.one_size);
		node.append_attribute("redo_borders").set_value(doodad.redo_borders);
		node.append_attribute("thickness").set_value(std::format("{}/{}", doodad.thickness, doodad.thickness_ceiling).c_str());
		for (const BrushCreator::DoodadItem& entry : doodad.items) {
			pugi::xml_node item = node.append_child("item");
			item.append_attribute("id").set_value(static_cast<unsigned int>(entry.id));
			item.append_attribute("chance").set_value(entry.chance.value_or(0)); // Validate rejects a missing chance
		}
		return node;
	}

	pugi::xml_node InitTilesetDocument(pugi::xml_document& doc, std::string_view name) {
		pugi::xml_node declaration = doc.append_child(pugi::node_declaration);
		declaration.append_attribute("version").set_value("1.0");
		declaration.append_attribute("encoding").set_value("utf-8");
		pugi::xml_node tileset = doc.append_child("tileset");
		tileset.append_attribute("name").set_value(std::string(name).c_str());
		return tileset;
	}

	SectionTarget ResolveSectionTarget(pugi::xml_node materials, std::string_view section_name) {
		const pugi::xml_node section = materials.child(std::string(section_name).c_str());
		SectionTarget target;
		for (pugi::xml_node include = section.child("include"); include; include = include.next_sibling("include")) {
			if (const pugi::xml_attribute folder = include.attribute("folder")) {
				return { SectionTarget::Kind::Folder, WithTrailingSlash(folder.as_string()) };
			}
			if (target.kind == SectionTarget::Kind::None) {
				if (const pugi::xml_attribute file = include.attribute("file")) {
					target = { SectionTarget::Kind::File, DirectoryOf(file.as_string()) };
				}
			}
		}
		return target;
	}

	bool EnsureCreatorInclude(pugi::xml_node materials, std::string_view section_name, std::string_view relative_dir) {
		pugi::xml_node section = materials.child(std::string(section_name).c_str());
		if (!section) {
			section = materials.append_child(std::string(section_name).c_str());
		}
		const std::string file = std::string(relative_dir) + std::string(kCreatorFileName);
		for (pugi::xml_node include = section.child("include"); include; include = include.next_sibling("include")) {
			if (file == include.attribute("file").as_string()) {
				return false;
			}
		}
		section.append_child("include").append_attribute("file").set_value(file.c_str());
		return true;
	}

} // namespace BrushCreatorXml
