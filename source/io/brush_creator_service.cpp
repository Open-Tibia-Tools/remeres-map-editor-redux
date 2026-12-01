//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "io/brush_creator_service.h"

#include "app/managers/version_manager.h"
#include "ext/pugixml.hpp"
#include "io/brush_creator_files.h"
#include "io/brush_creator_xml.h"
#include "io/collection_tileset_xml.h"
#include "io/collection_xml_service.h"
#include "util/common.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>

namespace BrushCreatorService {

	namespace {

		namespace fs = std::filesystem;

		// Comments and the XML declaration survive a rewrite of a file the author or the client data owns.
		constexpr unsigned int kKeepAllNodes = pugi::parse_default | pugi::parse_comments | pugi::parse_declaration;

		// One file the export writes, kept in memory until every document is built.
		struct PendingFile {
			fs::path path;
			pugi::xml_document doc;
		};

		bool LoadOrCreateMaterials(const fs::path& path, pugi::xml_document& doc, std::string& error) {
			std::error_code ec;
			if (fs::exists(path, ec)) {
				if (!doc.load_file(path.wstring().c_str(), kKeepAllNodes)) {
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
			return BrushCreatorFiles::WriteBytes(snapshot.path, *snapshot.original);
		}

		// Builds every document of one export in memory; nothing is written until Write.
		class ExportBuilder {
		public:
			ExportBuilder(fs::path data_dir, ExportResult& out) :
				base(std::move(data_dir)), result(out) { }

			bool LoadMaterials() {
				materials.path = base / "materials.xml";
				if (!materials.doc.load_file(materials.path.wstring().c_str(), kKeepAllNodes) || !materials.doc.child("materials")) {
					result.error = std::format("Could not read {}.", materials.path.string());
					return false;
				}
				return true;
			}

			// The creator file of a materials.xml section (<borders>, <brushes>).
			PendingFile* Open(std::string_view section) {
				fs::path path;
				if (!CreatorFileFor(base, materials.doc.child("materials"), section, materials_changed, path, result.error)) {
					return nullptr;
				}
				path = Normalized(path);
				// Both sections may resolve to the same folder: one document then takes both entries.
				if (PendingFile* existing = Find(path)) {
					return existing;
				}
				PendingFile* file = Add(path);
				return LoadOrCreateMaterials(path, file->doc, result.error) ? file : nullptr;
			}

			// Adds a brush to the creator brush file, unless an earlier export that was not reloaded yet
			// already added one with that name.
			bool AppendBrush(const std::string& name, const std::function<void(pugi::xml_node)>& append) {
				PendingFile* brushes = Open("brushes");
				if (!brushes) {
					return false;
				}
				pugi::xml_node root = brushes->doc.child("materials");
				for (pugi::xml_node node = root.child("brush"); node; node = node.next_sibling("brush")) {
					if (as_lower_str(node.attribute("name").as_string()) == as_lower_str(name)) {
						result.error = std::format("A brush named \"{}\" was already exported and is not loaded yet: reload the data files first.", name);
						return false;
					}
				}
				append(root);
				return true;
			}

			// Items an earlier export already gave a brush in the creator brush file: the loaders reject
			// an item that has a brush, also when that export was not reloaded yet.
			bool CheckItemsNotExported(std::span<const uint16_t> ids) {
				PendingFile* brushes = Open("brushes");
				if (!brushes) {
					return false;
				}
				const std::map<uint16_t, std::string> owners = BrushCreatorXml::ExportedBrushItems(brushes->doc.child("materials"));
				for (const uint16_t id : ids) {
					if (const auto owner = owners.find(id); owner != owners.end()) {
						result.error = std::format("Item {} was already exported in the brush \"{}\": reload the data files and pick other items.", id, owner->second);
						return false;
					}
				}
				return true;
			}

			// Lists `brush_name` in the tileset the author chose: an existing one is extended, a new one is
			// created and palettes.xml gets an include for it. Brushes choosing the same tileset share it.
			bool ListInTileset(BrushCreator::TilesetPalette palette, const BrushCreator::TilesetTarget& target, const std::string& brush_name) {
				using Mode = BrushCreator::TilesetTarget::Mode;
				if (target.mode == Mode::None) {
					return true;
				}
				const std::string palette_name(BrushCreator::PaletteName(palette));
				const std::string name = Trimmed(target.name);

				PendingFile* file = nullptr;
				if (target.mode == Mode::Existing) {
					// The file that declares the tileset: in a folder include its name need not match.
					const std::optional<fs::path> declared = BrushCreatorFiles::FindTilesetFile(rme::collection::CollectionXmlService::GetPalettesXmlPath(), palette_name, name);
					const fs::path path = Normalized(declared ? *declared : rme::collection::CollectionXmlService::GetTilesetFilePath(palette_name, name));
					file = Find(path);
					if (!file) {
						std::error_code ec;
						file = Add(path);
						if (!fs::exists(path, ec) || !file->doc.load_file(path.wstring().c_str(), kKeepAllNodes) || !file->doc.child("tileset")) {
							result.error = std::format("Could not read the tileset file {}.", path.string());
							return false;
						}
					}
				} else {
					file = NewTileset(palette, name, Normalized(rme::collection::CollectionXmlService::GetTilesetFilePath(palette_name, name)));
					if (!file) {
						return false;
					}
				}
				rme::collection::AppendMissingTilesetEntries(file->doc.child("tileset"), std::span<const std::string>(&brush_name, 1), {});
				return true;
			}

			// Write order, so that no file points at a file that is not written yet: the creator files and
			// tilesets first (tilesets name brushes of the creator file), then palettes.xml (includes new
			// tilesets), then materials.xml (includes creator files).
			[[nodiscard]] std::vector<const PendingFile*> Order() const {
				std::vector<const PendingFile*> order;
				for (const auto& file : pending) {
					order.push_back(file.get());
				}
				if (palettes_changed) {
					order.push_back(&palettes);
				}
				if (materials_changed) {
					order.push_back(&materials);
				}
				return order;
			}

		private:
			struct NewTilesetFile {
				BrushCreator::TilesetPalette palette;
				std::string name;
				PendingFile* file = nullptr;
			};

			PendingFile* Find(const fs::path& path) {
				for (const auto& file : pending) {
					if (file->path == path) {
						return file.get();
					}
				}
				return nullptr;
			}

			PendingFile* Add(const fs::path& path) {
				auto file = std::make_unique<PendingFile>();
				file->path = path;
				pending.push_back(std::move(file));
				return pending.back().get();
			}

			PendingFile* NewTileset(BrushCreator::TilesetPalette palette, const std::string& name, const fs::path& path) {
				for (const NewTilesetFile& created : new_tilesets) {
					if (created.palette == palette && as_lower_str(created.name) == as_lower_str(name)) {
						return created.file;
					}
				}
				std::error_code ec;
				if (Find(path) || fs::exists(path, ec)) {
					result.error = std::format("The new tileset \"{}\" would be written to {}, which is already in use: choose another name.", name, path.string());
					return nullptr;
				}
				if (!IncludeNewTileset(palette, path)) {
					return nullptr;
				}
				PendingFile* file = Add(path);
				BrushCreatorXml::InitTilesetDocument(file->doc, name);
				new_tilesets.push_back({ palette, name, file });
				return file;
			}

			// A new tileset file is loaded only when materials.xml <tilesets> declares it and palettes.xml
			// lists it under its palette: both get a file include unless an include already covers it.
			bool IncludeNewTileset(BrushCreator::TilesetPalette palette, const fs::path& tileset_path) {
				const std::optional<std::string> from_materials = RelativeBelow(tileset_path, Normalized(base));
				if (!from_materials) {
					result.error = std::format("{} is not below the data folder {}.", tileset_path.string(), base.string());
					return false;
				}
				pugi::xml_node materials_root = materials.doc.child("materials");
				pugi::xml_node tilesets = materials_root.child("tilesets");
				if (!tilesets) {
					tilesets = materials_root.append_child("tilesets");
				}
				materials_changed = rme::collection::EnsureSectionFileInclude(tilesets, *from_materials) || materials_changed;

				if (palettes.path.empty()) {
					palettes.path = Normalized(rme::collection::CollectionXmlService::GetPalettesXmlPath());
					if (!palettes.doc.load_file(palettes.path.wstring().c_str(), kKeepAllNodes)) {
						result.error = std::format("Could not read {}.", palettes.path.string());
						return false;
					}
				}
				const pugi::xml_node root = rme::collection::PalettesRoot(palettes.doc);
				if (!root || root.type() != pugi::node_element) {
					result.error = std::format("{} has no root element.", palettes.path.string());
					return false;
				}
				const std::optional<std::string> from_palettes = RelativeBelow(tileset_path, palettes.path.parent_path());
				if (!from_palettes) {
					result.error = std::format("{} is not below the folder of {}.", tileset_path.string(), palettes.path.string());
					return false;
				}
				palettes_changed = rme::collection::EnsurePaletteTilesetInclude(root, BrushCreator::PaletteName(palette), *from_palettes) || palettes_changed;
				return true;
			}

			// `path` relative to `dir` with forward slashes, as UTF-8 for the XML; nullopt when it is not below `dir`.
			static std::optional<std::string> RelativeBelow(const fs::path& path, const fs::path& dir) {
				std::error_code ec;
				const fs::path relative = fs::relative(path, dir, ec);
				if (ec || relative.empty() || *relative.begin() == "..") {
					return std::nullopt;
				}
				const std::u8string text = relative.generic_u8string();
				return std::string(text.begin(), text.end());
			}

			static std::string Trimmed(const std::string& text) {
				const size_t first = text.find_first_not_of(" \t");
				if (first == std::string::npos) {
					return {};
				}
				return text.substr(first, text.find_last_not_of(" \t") - first + 1);
			}

			fs::path base;
			ExportResult& result;
			PendingFile materials;
			bool materials_changed = false;
			PendingFile palettes;
			bool palettes_changed = false;
			std::vector<std::unique_ptr<PendingFile>> pending;
			std::vector<NewTilesetFile> new_tilesets;
		};

		// Creates the missing folders of `dir`; returns the ones it created, outermost first.
		std::vector<fs::path> CreateMissingDirectories(const fs::path& dir) {
			std::error_code ec;
			std::vector<fs::path> missing;
			for (fs::path current = dir; !current.empty() && !fs::exists(current, ec); current = current.parent_path()) {
				missing.push_back(current);
				if (current == current.parent_path()) {
					break;
				}
			}
			fs::create_directories(dir, ec);
			std::ranges::reverse(missing);
			return missing;
		}

		// Each file's previous bytes are kept, and a failed write puts back the files already written (a new
		// file is removed, and so are the folders made for it), so a retry starts from the same state. A file
		// that cannot be put back goes to `not_restored` and may stay partly written.
		bool WriteAll(std::span<const PendingFile* const> order, ExportResult& result) {
			std::error_code ec;
			std::vector<Snapshot> written;
			std::vector<fs::path> created_dirs; // in creation order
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
					for (fs::path& dir : CreateMissingDirectories(file->path.parent_path())) {
						created_dirs.push_back(std::move(dir));
					}
					if (BrushCreatorFiles::SaveDocument(file->doc, file->path)) {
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
				for (auto it = created_dirs.rbegin(); it != created_dirs.rend(); ++it) {
					fs::remove(*it, ec); // only empty folders: a file that could not be removed keeps its folder
				}
				return false;
			}
			for (const Snapshot& snapshot : written) {
				result.written_files.push_back(snapshot.path.string());
			}
			return true;
		}

	} // namespace

	ExportResult Export(const BrushCreator::ExportInput& input) {
		ExportResult result;
		if (const std::vector<std::string> problems = BrushCreator::Validate(input); !problems.empty()) {
			result.error = problems.front();
			return result;
		}

		const fs::path base = DataDirectory();
		std::error_code ec;
		if (base.empty() || !fs::exists(base / "materials.xml", ec)) {
			result.error = "The loaded client has no modular data folder (materials.xml), so the Brush Creator cannot export to it.";
			return result;
		}

		ExportBuilder builder(base, result);
		if (!builder.LoadMaterials()) {
			return result;
		}

		if (input.export_border) {
			PendingFile* borders = builder.Open("borders");
			if (!borders) {
				return result;
			}
			// Entries of an earlier export that was not reloaded yet count too.
			std::vector<uint32_t> border_ids(input.existing_border_ids.begin(), input.existing_border_ids.end());
			for (pugi::xml_node node = borders->doc.child("materials").child("border"); node; node = node.next_sibling("border")) {
				border_ids.push_back(node.attribute("id").as_uint());
			}
			result.border_id = BrushCreator::NextBorderId(border_ids);
			if (!result.border_id) {
				result.error = "Every border id is taken: the highest loaded border id is the largest one there is.";
				return result;
			}
			const std::string label = input.export_ground ? input.ground.name : std::string("Brush Creator border");
			BrushCreatorXml::AppendBorder(borders->doc.child("materials"), *result.border_id, input.border, label);
		}

		std::vector<uint16_t> brush_items;
		if (input.export_ground) {
			for (const BrushCreator::GroundVariant& variant : input.ground.variants) {
				brush_items.push_back(variant.id);
			}
		}
		if (input.export_wall) {
			for (const BrushCreator::WallAlignment alignment : BrushCreator::AllWallAlignments()) {
				for (const BrushCreator::WallItem& item : input.wall.at(alignment)) {
					brush_items.push_back(item.id);
				}
			}
		}
		if (input.export_doodad) {
			for (const BrushCreator::DoodadItem& item : input.doodad.items) {
				brush_items.push_back(item.id);
			}
		}
		if (!brush_items.empty() && !builder.CheckItemsNotExported(brush_items)) {
			return result;
		}

		if (input.export_ground) {
			const std::optional<uint32_t> border_id = input.ground.use_border ? result.border_id : std::nullopt;
			if (!builder.AppendBrush(input.ground.name, [&](pugi::xml_node root) { BrushCreatorXml::AppendGroundBrush(root, input.ground, border_id); })) {
				return result;
			}
		}
		if (input.export_wall) {
			if (!builder.AppendBrush(input.wall.name, [&](pugi::xml_node root) { BrushCreatorXml::AppendWallBrush(root, input.wall); })) {
				return result;
			}
		}
		if (input.export_doodad) {
			if (!builder.AppendBrush(input.doodad.name, [&](pugi::xml_node root) { BrushCreatorXml::AppendDoodadBrush(root, input.doodad); })) {
				return result;
			}
		}

		using BrushCreator::TilesetPalette;
		if ((input.export_ground && !builder.ListInTileset(TilesetPalette::Terrain, input.ground_tileset, input.ground.name))
			|| (input.export_wall && !builder.ListInTileset(TilesetPalette::Terrain, input.wall_tileset, input.wall.name))
			|| (input.export_doodad && !builder.ListInTileset(TilesetPalette::Doodad, input.doodad_tileset, input.doodad.name))) {
			return result;
		}

		// Every document is built before the first write, so a rejected export changes nothing.
		result.ok = WriteAll(builder.Order(), result);
		return result;
	}

	std::vector<std::string> PaletteTilesets(BrushCreator::TilesetPalette palette) {
		return rme::collection::CollectionXmlService::GetExistingTilesetNamesForPalette(BrushCreator::PaletteName(palette));
	}

} // namespace BrushCreatorService
