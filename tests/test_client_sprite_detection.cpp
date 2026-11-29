#include "app/application.h"
#include "app/client_asset_detector.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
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
	void putU16(std::vector<uint8_t>& out, uint16_t value) {
		out.push_back(static_cast<uint8_t>(value & 0xFF));
		out.push_back(static_cast<uint8_t>(value >> 8));
	}

	void putU32(std::vector<uint8_t>& out, uint32_t value) {
		for (int shift = 0; shift < 32; shift += 8) {
			out.push_back(static_cast<uint8_t>(value >> shift));
		}
	}

	// A legacy sprite run list: 10 transparent pixels, then 5 colored pixels of bpp bytes.
	// RGB blobs are invalid as RGBA and vice versa (see test_client_asset_probe).
	std::vector<uint8_t> spriteBlob(uint8_t bpp) {
		std::vector<uint8_t> blob;
		putU16(blob, 10);
		putU16(blob, 5);
		blob.insert(blob.end(), static_cast<size_t>(5) * bpp, 0xFF);
		return blob;
	}

	// Builds a .spr: signature, sprite count (u16 or u32), offset table, then each sprite as
	// 3 color-key bytes, a u16 size and the run list. Every third sprite is empty (offset 0).
	std::vector<uint8_t> buildSpr(bool extended, uint8_t bpp, uint32_t sprite_count) {
		const size_t header = 4 + (extended ? 4 : 2) + static_cast<size_t>(sprite_count) * 4;
		const auto blob = spriteBlob(bpp);
		std::vector<uint8_t> out;
		putU32(out, 0x12345678);
		extended ? putU32(out, sprite_count) : putU16(out, static_cast<uint16_t>(sprite_count));

		std::vector<uint8_t> body;
		std::vector<uint32_t> offsets;
		for (uint32_t id = 1; id <= sprite_count; ++id) {
			if (id % 3 == 0) {
				offsets.push_back(0);
				continue;
			}
			offsets.push_back(static_cast<uint32_t>(header + body.size()));
			body.insert(body.end(), { 0xFF, 0x00, 0xFF });
			putU16(body, static_cast<uint16_t>(blob.size()));
			body.insert(body.end(), blob.begin(), blob.end());
		}
		for (const uint32_t offset : offsets) {
			putU32(out, offset);
		}
		out.insert(out.end(), body.begin(), body.end());
		return out;
	}

	class ScratchSpr {
	public:
		explicit ScratchSpr(const std::vector<uint8_t>& bytes) {
			static std::atomic<int> counter { 0 };
			dir_ = std::filesystem::temp_directory_path()
				/ ("rme_test_spr_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++));
			std::filesystem::create_directories(dir_);
			std::ofstream(dir_ / "Tibia.spr", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		}
		~ScratchSpr() {
			std::error_code ec;
			std::filesystem::remove_all(dir_, ec);
		}
		ScratchSpr(const ScratchSpr&) = delete;
		ScratchSpr& operator=(const ScratchSpr&) = delete;

		[[nodiscard]] wxFileName path() const {
			return wxFileName(wxString((dir_ / "Tibia.spr").wstring()));
		}

	private:
		std::filesystem::path dir_;
	};
}

TEST_CASE("detectSpriteFlags reads an RGB file with a 16-bit sprite count", "[client_sprite_detection]") {
	const ScratchSpr spr(buildSpr(false, 3, 300));
	const auto flags = ClientAssetDetector::detectSpriteFlags(spr.path());
	REQUIRE(flags.extended == false);
	REQUIRE(flags.transparency == false);
}

TEST_CASE("detectSpriteFlags reads an RGBA file with a 32-bit sprite count", "[client_sprite_detection]") {
	const ScratchSpr spr(buildSpr(true, 4, 300));
	const auto flags = ClientAssetDetector::detectSpriteFlags(spr.path());
	REQUIRE(flags.extended == true);
	REQUIRE(flags.transparency == true);
}

TEST_CASE("detectSpriteFlags reads RGB with a 32-bit count and RGBA with a 16-bit count", "[client_sprite_detection]") {
	const ScratchSpr rgb_extended(buildSpr(true, 3, 120));
	const auto a = ClientAssetDetector::detectSpriteFlags(rgb_extended.path());
	REQUIRE(a.extended == true);
	REQUIRE(a.transparency == false);

	const ScratchSpr rgba_compact(buildSpr(false, 4, 120));
	const auto b = ClientAssetDetector::detectSpriteFlags(rgba_compact.path());
	REQUIRE(b.extended == false);
	REQUIRE(b.transparency == true);
}

TEST_CASE("detectSpriteFlags accepts duplicate sprites that point back at an earlier offset", "[client_sprite_detection]") {
	auto bytes = buildSpr(true, 3, 60);
	// Sprite 60 reuses sprite 1's data (Object Builder deduplication), so offsets are not ascending.
	const size_t first_offset_pos = 8;
	const size_t last_offset_pos = 8 + 59 * 4;
	std::copy_n(bytes.begin() + first_offset_pos, 4, bytes.begin() + last_offset_pos);
	const ScratchSpr spr(bytes);
	const auto flags = ClientAssetDetector::detectSpriteFlags(spr.path());
	REQUIRE(flags.extended == true);
	REQUIRE(flags.transparency == false);
}

TEST_CASE("detectSpriteFlags leaves both flags undecided for a broken index or a missing file", "[client_sprite_detection]") {
	auto bytes = buildSpr(true, 3, 50);
	// Point the first sprite past the end of the file.
	bytes[8] = 0xFF;
	bytes[9] = 0xFF;
	bytes[10] = 0xFF;
	bytes[11] = 0x7F;
	const ScratchSpr broken(bytes);
	const auto flags = ClientAssetDetector::detectSpriteFlags(broken.path());
	REQUIRE_FALSE(flags.extended.has_value());
	REQUIRE_FALSE(flags.transparency.has_value());

	const auto missing = ClientAssetDetector::detectSpriteFlags(wxFileName(wxString((std::filesystem::temp_directory_path() / "rme_missing_dir" / "Tibia.spr").wstring())));
	REQUIRE_FALSE(missing.extended.has_value());
	REQUIRE_FALSE(missing.transparency.has_value());
}
