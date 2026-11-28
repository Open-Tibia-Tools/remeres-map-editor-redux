#include "app/application.h"
#include "item_definitions/core/item_definition_fragments.h"
#include "item_definitions/formats/protobuf/protobuf_item_parser.h"

#include "appearances.pb.h"

#include <catch2/catch_test_macros.hpp>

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
	using namespace canary::protobuf::appearances;

	Appearance& addObject(Appearances& appearances, uint32_t id) {
		Appearance& object = *appearances.add_object();
		object.set_id(id);
		object.add_frame_group()->mutable_sprite_info()->add_sprite_id(id);
		return object;
	}

	// Writes the appearances to a scratch appearances.dat, parses it with the real
	// protobuf parser and returns the item fragments it produced.
	ItemDefinitionFragments parseAppearances(const Appearances& appearances) {
		static std::atomic<int> counter { 0 };
		const auto dir = std::filesystem::temp_directory_path()
			/ ("rme_test_protobuf_flags_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(counter++));
		std::filesystem::create_directories(dir);
		const auto file = dir / "appearances.dat";
		bool serialized = false;
		{
			std::ofstream out(file, std::ios::binary);
			serialized = appearances.SerializeToOstream(&out);
		}

		ItemDefinitionLoadInput input;
		input.dat_path = wxFileName(wxString(file.wstring()));
		DatCatalog catalog;
		wxString error;
		std::vector<std::string> warnings;
		const bool parsed = serialized && ProtobufItemParser().parseCatalog(input, catalog, error, warnings);

		std::error_code ec;
		std::filesystem::remove_all(dir, ec);
		REQUIRE(serialized);
		REQUIRE(parsed);

		ItemDefinitionFragments fragments;
		ProtobufItemParser::appendFragments(catalog, fragments);
		return fragments;
	}

	bool hasFlag(const DatItemFragment& fragment, ItemFlag flag) {
		return (fragment.flags & flagMask(flag)) != 0;
	}
}

TEST_CASE("bank.waypoints becomes the ground way speed", "[protobuf_appearance_flags]") {
	Appearances appearances;
	addObject(appearances, 100).mutable_flags()->mutable_bank()->set_waypoints(150);
	addObject(appearances, 101).mutable_flags()->mutable_bank()->set_waypoints(0);
	addObject(appearances, 102).mutable_flags()->mutable_bank();
	addObject(appearances, 103).mutable_flags()->mutable_bank()->set_waypoints(70000);
	addObject(appearances, 104);

	const auto fragments = parseAppearances(appearances);
	REQUIRE(fragments.dat.at(100).way_speed == 150);
	REQUIRE(fragments.dat.at(100).group == ITEM_GROUP_GROUND);
	REQUIRE(fragments.dat.at(101).way_speed == 0);
	REQUIRE(fragments.dat.at(102).way_speed == 100);
	REQUIRE(fragments.dat.at(103).way_speed == 65535);
	REQUIRE(fragments.dat.at(104).way_speed == 100);
}

TEST_CASE("fullbank and lenshelp become FullTile and LensHelp", "[protobuf_appearance_flags]") {
	Appearances appearances;
	addObject(appearances, 100).mutable_flags()->set_fullbank(true);
	addObject(appearances, 101).mutable_flags()->mutable_lenshelp()->set_id(1112);
	addObject(appearances, 102).mutable_flags()->set_fullbank(false);

	const auto fragments = parseAppearances(appearances);
	REQUIRE(hasFlag(fragments.dat.at(100), ItemFlag::FullTile));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(100), ItemFlag::LensHelp));
	REQUIRE(hasFlag(fragments.dat.at(101), ItemFlag::LensHelp));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(101), ItemFlag::FullTile));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(102), ItemFlag::FullTile));
}

TEST_CASE("hook_south/hook_east (fields 70/71) and hook (field 21) set the hook flags", "[protobuf_appearance_flags]") {
	Appearances appearances;
	addObject(appearances, 100).mutable_flags()->set_hook_south(true);
	addObject(appearances, 101).mutable_flags()->set_hook_east(true);
	addObject(appearances, 102).mutable_flags()->mutable_hook()->set_direction(HOOK_TYPE_SOUTH);
	addObject(appearances, 103).mutable_flags()->mutable_hook()->set_direction(HOOK_TYPE_EAST);
	addObject(appearances, 104);

	const auto fragments = parseAppearances(appearances);
	REQUIRE(hasFlag(fragments.dat.at(100), ItemFlag::HookSouth));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(100), ItemFlag::HookEast));
	REQUIRE(hasFlag(fragments.dat.at(101), ItemFlag::HookEast));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(101), ItemFlag::HookSouth));
	REQUIRE(hasFlag(fragments.dat.at(102), ItemFlag::HookSouth));
	REQUIRE(hasFlag(fragments.dat.at(103), ItemFlag::HookEast));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(104), ItemFlag::HookSouth));
	REQUIRE_FALSE(hasFlag(fragments.dat.at(104), ItemFlag::HookEast));
}
