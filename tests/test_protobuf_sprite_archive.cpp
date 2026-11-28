#include "app/application.h"
#include "rendering/core/image.h"
#include "rendering/core/render_view.h"
#include "rendering/core/sprite_archive.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// These two symbols live in application.cpp, which is excluded from test links.
Application& wxGetApp() {
	static Application* application = nullptr;
	return *application;
}

void Application::Unload() { }

namespace {
	// A scratch folder holding only catalog-content.json; loadProtobuf never opens the
	// sheet files, so they do not need to exist.
	class CatalogFolder {
	public:
		explicit CatalogFolder(const std::string& catalog_json) {
			static std::atomic<int> counter { 0 };
			path_ = std::filesystem::temp_directory_path()
				/ ("rme_test_protobuf_catalog_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++));
			std::filesystem::create_directories(path_);
			std::ofstream(path_ / "catalog-content.json", std::ios::binary) << catalog_json;
		}
		~CatalogFolder() {
			std::error_code ec;
			std::filesystem::remove_all(path_, ec);
		}
		CatalogFolder(const CatalogFolder&) = delete;
		CatalogFolder& operator=(const CatalogFolder&) = delete;

		[[nodiscard]] std::filesystem::path catalog() const {
			return path_ / "catalog-content.json";
		}

	private:
		std::filesystem::path path_;
	};

	std::string sheetEntry(uint32_t first, uint32_t last, int sprite_type) {
		return "{\"type\":\"sprite\",\"file\":\"sheet-" + std::to_string(first) + ".bmp.lzma\",\"spritetype\":" + std::to_string(sprite_type)
			+ ",\"firstspriteid\":" + std::to_string(first) + ",\"lastspriteid\":" + std::to_string(last) + "}";
	}
}

TEST_CASE("loadProtobuf keeps the sprite size of every known sheet layout", "[protobuf_sprite_archive]") {
	const CatalogFolder folder("[" + sheetEntry(1, 144, 0) + "," + sheetEntry(145, 145, 35) + "," + sheetEntry(146, 149, 37) + "," + sheetEntry(150, 152, 8)
		+ ",{\"type\":\"appearances\",\"file\":\"appearances.dat\"}]");

	std::string error;
	std::vector<std::string> warnings;
	const auto archive = SpriteArchive::loadProtobuf(folder.catalog(), error, warnings);
	REQUIRE(archive);
	REQUIRE(error.empty());
	REQUIRE(warnings.empty());

	REQUIRE(archive->spriteDimensions(1).width == 32);
	REQUIRE(archive->spriteDimensions(1).height == 32);
	REQUIRE(archive->spriteDimensions(145).width == 384);
	REQUIRE(archive->spriteDimensions(145).height == 384);
	REQUIRE(archive->spriteDimensions(147).width == 160);
	REQUIRE(archive->spriteDimensions(147).height == 160);
	REQUIRE(archive->spriteDimensions(151).width == 64);
	REQUIRE(archive->spriteDimensions(151).height == 96);
	REQUIRE(archive->maxSpriteDimension() == 384);
}

TEST_CASE("loadProtobuf skips sheets with an unknown spritetype and warns once per type", "[protobuf_sprite_archive]") {
	const CatalogFolder folder("[" + sheetEntry(1, 36, 3) + "," + sheetEntry(37, 37, 99) + "," + sheetEntry(38, 38, 99) + "," + sheetEntry(39, 39, 39) + "]");

	std::string error;
	std::vector<std::string> warnings;
	const auto archive = SpriteArchive::loadProtobuf(folder.catalog(), error, warnings);
	REQUIRE(archive);
	REQUIRE(warnings.size() == 2);
	REQUIRE(std::ranges::any_of(warnings, [](const std::string& w) { return w.find("Skipped 2 protobuf sprite sheet(s) with unknown spritetype 99") != std::string::npos; }));
	REQUIRE(std::ranges::any_of(warnings, [](const std::string& w) { return w.find("Skipped 1 protobuf sprite sheet(s) with unknown spritetype 39") != std::string::npos; }));

	REQUIRE(archive->spriteDimensions(36).width == 64);
	REQUIRE(archive->maxSpriteDimension() == 64);

	// Sprites of a skipped sheet have no pixels to read, so they are not drawn.
	std::unique_ptr<uint8_t[]> pixels;
	ImageDimensions dimensions;
	REQUIRE_FALSE(archive->readRGBA(37, true, pixels, dimensions));
	REQUIRE_FALSE(archive->readRGBA(39, true, pixels, dimensions));
}

TEST_CASE("loadProtobuf fails when every sheet has an unknown spritetype", "[protobuf_sprite_archive]") {
	const CatalogFolder folder("[" + sheetEntry(1, 1, 50) + "]");

	std::string error;
	std::vector<std::string> warnings;
	REQUIRE_FALSE(SpriteArchive::loadProtobuf(folder.catalog(), error, warnings));
	REQUIRE_FALSE(error.empty());
	REQUIRE(warnings.size() == 1);
}

TEST_CASE("RenderView culls with its sprite margin", "[protobuf_sprite_archive]") {
	RenderView view {};
	view.logical_width = 640.0f;
	view.logical_height = 480.0f;

	view.sprite_margin_pixels = 192;
	REQUIRE(view.IsPixelVisible(640 + 192, 100));
	REQUIRE_FALSE(view.IsPixelVisible(640 + 300, 100));
	REQUIRE_FALSE(view.IsRectVisible(640 + 300, 100, 32, 32));

	// A 384 px sprite anchored 300 px right of the screen still reaches into it.
	view.sprite_margin_pixels = 384;
	REQUIRE(view.IsPixelVisible(640 + 300, 100));
	REQUIRE(view.IsRectVisible(640 + 300, 100, 32, 32));
	REQUIRE_FALSE(view.IsPixelVisible(640 + 400, 100));

	// An explicit margin still overrides the view margin.
	REQUIRE_FALSE(view.IsPixelVisible(640 + 300, 100, 192));
}
