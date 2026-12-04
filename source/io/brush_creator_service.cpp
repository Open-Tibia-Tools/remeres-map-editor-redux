//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "io/brush_creator_service.h"

#include "app/managers/version_manager.h"
#include "ext/pugixml.hpp"
#include "io/brush_creator_xml.h"
#include "io/collection_tileset_xml.h"
#include "io/collection_xml_service.h"
#include "util/common.h"

#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>

namespace BrushCreatorService {

	namespace {

		namespace fs = std::filesystem;

		// One file the export writes, kept in memory until every document is built.
		struct PendingFile {
			fs::path path;
			pugi::xml_document doc;
		};

		bool LoadOrCreateMaterials(const fs::path& path, pugi::xml_document& doc, std::string& error) {
			std::error_code ec;
			if (fs::exists(path, ec)) {
				if (!doc.load_file(path.wstring().c_str())) {
					error = std::format("Could not read {}.", path.string());
					return false;
				}
				if (!doc.child("materials")) {
					error = std::format("{} has no <materials> root.", path.string());
					return false;
				}
				return true;
			}
			pugi::xml_node declaration = doc.append_child(pugi::node_declaration);
			declaration.append_attribute("version").set_value("1.0");
			declaration.append_attribute("encoding").set_value("utf-8");
			doc.append_child("materials");
			return true;
		}

		// The creator file of a materials.xml section; adds its include to materials.xml when needed.
		bool CreatorFileFor(const fs::path& base, pugi::xml_node materials, std::string_view section, bool& materials_changed, fs::path& out, std::string& error) {
			const BrushCreatorXml::SectionTarget target = BrushCreatorXml::ResolveSectionTarget(materials, section);
			switch (target.kind) {
				case BrushCreatorXml::SectionTarget::Kind::None:
					error = std::format("materials.xml has no <{}> include, so there is nowhere to add the new entries.", section);
					return false;
				case BrushCreatorXml::SectionTarget::Kind::Folder:
					break;
				case BrushCreatorXml::SectionTarget::Kind::File:
					materials_changed = BrushCreatorXml::EnsureCreatorInclude(materials, section, target.relative_dir) || materials_changed;
					break;
			}
			out = base / fs::path(target.relative_dir) / std::string(BrushCreatorXml::kCreatorFileName);
			return true;
		}

		fs::path DataDirectory() {
			return fs::path(g_version.GetModularDataPath().ToStdWstring());
		}

		// One spelling per file ("borders/./x.xml" and "borders/x.xml" are the same document).
		fs::path Normalized(const fs::path& path) {
			std::error_code ec;
			const fs::path absolute = fs::absolute(path, ec);
			return (ec ? path : absolute).lexically_normal();
		}

		// A file's bytes before the export touched it; nullopt when it did not exist.
		struct Snapshot {
			fs::path path;
			std::optional<std::string> original;
		};

		bool ReadBytes(const fs::path& path, std::string& out) {
			std::ifstream in(path, std::ios::binary);
			if (!in) {
				return false;
			}
			out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
			return !in.bad();
		}

		bool Restore(const Snapshot& snapshot) {
			std::error_code ec;
			if (!snapshot.original) {
				return fs::remove(snapshot.path, ec) || !fs::exists(snapshot.path, ec);
			}
			std::ofstream out(snapshot.path, std::ios::binary | std::ios::trunc);
			out.write(snapshot.original->data(), static_cast<std::streamsize>(snapshot.original->size()));
			return static_cast<bool>(out);
		}

	} // namespace

	ExportResult Export(const ExportRequest& request) {
		ExportResult result;
		const BrushCreator::ExportInput& input = request.input;
		if (const std::vector<std::string> problems = BrushCreator::Validate(input); !problems.empty()) {
			result.error = problems.front();
			return result;
		}

		const fs::path base = DataDirectory();
		const fs::path materials_path = base / "materials.xml";
		std::error_code ec;
		if (base.empty() || !fs::exists(materials_path, ec)) {
			result.error = "The loaded client has no modular data folder (materials.xml), so the Brush Creator cannot export to it.";
			return result;
		}

		PendingFile materials;
		materials.path = materials_path;
		if (!materials.doc.load_file(materials_path.wstring().c_str()) || !materials.doc.child("materials")) {
			result.error = std::format("Could not read {}.", materials_path.string());
			return result;
		}
		pugi::xml_node materials_root = materials.doc.child("materials");
		bool materials_changed = false;

		std::vector<std::unique_ptr<PendingFile>> pending;
		const auto open = [&](std::string_view section) -> PendingFile* {
			fs::path path;
			if (!CreatorFileFor(base, materials_root, section, materials_changed, path, result.error)) {
				return nullptr;
			}
			path = Normalized(path);
			// Both sections may resolve to the same folder: one document then takes both entries.
			for (const auto& existing : pending) {
				if (existing->path == path) {
					return existing.get();
				}
			}
			auto file = std::make_unique<PendingFile>();
			file->path = path;
			if (!LoadOrCreateMaterials(path, file->doc, result.error)) {
				return nullptr;
			}
			pending.push_back(std::move(file));
			return pending.back().get();
		};

		const std::string label = input.export_ground ? input.ground.name : std::string("Brush Creator border");
		if (input.export_border) {
			PendingFile* borders = open("borders");
			if (!borders) {
				return result;
			}
			// Entries of an earlier export that was not reloaded yet count too.
			std::vector<uint32_t> border_ids(input.existing_border_ids.begin(), input.existing_border_ids.end());
			for (pugi::xml_node node = borders->doc.child("materials").child("border"); node; node = node.next_sibling("border")) {
				border_ids.push_back(node.attribute("id").as_uint());
			}
			result.border_id = BrushCreator::NextBorderId(border_ids);
			BrushCreatorXml::AppendBorder(borders->doc.child("materials"), *result.border_id, input.border, label);
		}

		if (input.export_ground) {
			PendingFile* brushes = open("brushes");
			if (!brushes) {
				return result;
			}
			for (pugi::xml_node node = brushes->doc.child("materials").child("brush"); node; node = node.next_sibling("brush")) {
				if (as_lower_str(node.attribute("name").as_string()) == as_lower_str(input.ground.name)) {
					result.error = std::format("A brush named \"{}\" was already exported and is not loaded yet: reload the data files first.", input.ground.name);
					return result;
				}
			}
			const std::optional<uint32_t> border_id = input.ground.use_border ? result.border_id : std::nullopt;
			BrushCreatorXml::AppendGroundBrush(brushes->doc.child("materials"), input.ground, border_id);

			if (!request.terrain_tileset.empty()) {
				const fs::path tileset_path = rme::collection::CollectionXmlService::GetTilesetFilePath("Terrain", request.terrain_tileset);
				auto file = std::make_unique<PendingFile>();
				file->path = Normalized(tileset_path);
				if (!fs::exists(tileset_path, ec) || !file->doc.load_file(tileset_path.wstring().c_str()) || !file->doc.child("tileset")) {
					result.error = std::format("Could not read the tileset file {}.", tileset_path.string());
					return result;
				}
				const std::string name = input.ground.name;
				rme::collection::AppendMissingTilesetEntries(file->doc.child("tileset"), std::span<const std::string>(&name, 1), {});
				pending.push_back(std::move(file));
			}
		}

		// Every document is built before the first write, so a rejected export changes nothing. The writes
		// are all-or-nothing: each file's previous bytes are kept, and a failed write puts back the files
		// already written (a new file is removed), so a retry starts from the same state.
		std::vector<const PendingFile*> order;
		for (const auto& file : pending) {
			order.push_back(file.get());
		}
		if (materials_changed) {
			order.push_back(&materials); // last: materials.xml never points at a file that was not written
		}

		std::vector<Snapshot> written;
		for (const PendingFile* file : order) {
			Snapshot snapshot { file->path, std::nullopt };
			if (fs::exists(file->path, ec)) {
				std::string bytes;
				if (!ReadBytes(file->path, bytes)) {
					result.error = std::format("Could not read {} before writing it.", file->path.string());
				} else {
					snapshot.original = std::move(bytes);
				}
			}
			if (result.error.empty()) {
				fs::create_directories(file->path.parent_path(), ec);
				if (file->doc.save_file(file->path.wstring().c_str(), "    ")) {
					written.push_back(std::move(snapshot));
					continue;
				}
				result.error = std::format("Could not write {}.", file->path.string());
				// A failed save may have truncated the file: it is restored with the others.
				written.push_back(std::move(snapshot));
			}
			for (auto it = written.rbegin(); it != written.rend(); ++it) {
				if (!Restore(*it)) {
					result.not_restored.push_back(it->path.string());
				}
			}
			return result;
		}

		for (const Snapshot& snapshot : written) {
			result.written_files.push_back(snapshot.path.string());
		}
		result.ok = true;
		return result;
	}

	std::vector<std::string> TerrainTilesets() {
		return rme::collection::CollectionXmlService::GetExistingTilesetNamesForPalette("Terrain");
	}

} // namespace BrushCreatorService
