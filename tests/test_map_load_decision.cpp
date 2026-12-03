#include "editor/persistence/map_load_decision.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("IsClientCompatibleWithMap checks protocol and non-zero items_major", "[map_load_decision]") {
	REQUIRE(IsClientCompatibleWithMap(63, 3, 63, 3));
	REQUIRE_FALSE(IsClientCompatibleWithMap(63, 3, 62, 3));
	REQUIRE_FALSE(IsClientCompatibleWithMap(62, 3, 62, 4));
	REQUIRE(IsClientCompatibleWithMap(62, 3, 62, 0));
	REQUIRE(IsClientCompatibleWithMap(62, 0, 62, 3));
}

TEST_CASE("DecideMapLoadAction handles unsupported and unloaded editor states", "[map_load_decision]") {
	const auto unsupported = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "13.10",
		.resolved_target_id = "",
	});
	REQUIRE(unsupported.resolution == MapLoadResolution::UnsupportedVersion);
	REQUIRE_FALSE(unsupported.requires_switch);

	const auto unloaded = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "",
		.resolved_target_id = "12.86",
		.map_protocol = 62,
		.map_items_major = 3,
	});
	REQUIRE(unloaded.resolution == MapLoadResolution::ProceedDirectly);
	REQUIRE(unloaded.requires_switch);
}

TEST_CASE("DecideMapLoadAction honors explicit client selection and force_client_mismatch", "[map_load_decision]") {
	const auto explicit_same = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "13.10",
		.resolved_target_id = "12.86",
		.loaded_protocol = 63,
		.loaded_items_major = 3,
		.map_protocol = 62,
		.map_items_major = 3,
		.options = MapLoadOptions { .selected_client_id = "13.10", .force_client_mismatch = false },
	});
	REQUIRE(explicit_same.resolution == MapLoadResolution::ProceedDirectly);
	REQUIRE_FALSE(explicit_same.requires_switch);

	const auto explicit_different = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "13.10",
		.resolved_target_id = "12.86",
		.loaded_protocol = 63,
		.loaded_items_major = 3,
		.map_protocol = 62,
		.map_items_major = 3,
		.options = MapLoadOptions { .selected_client_id = "12.86", .force_client_mismatch = false },
	});
	REQUIRE(explicit_different.resolution == MapLoadResolution::ProceedDirectly);
	REQUIRE(explicit_different.requires_switch);

	const auto forced = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "13.10",
		.resolved_target_id = "12.86",
		.loaded_protocol = 63,
		.loaded_items_major = 3,
		.map_protocol = 62,
		.map_items_major = 3,
		.options = MapLoadOptions { .selected_client_id = "", .force_client_mismatch = true },
	});
	REQUIRE(forced.resolution == MapLoadResolution::ProceedDirectly);
	REQUIRE_FALSE(forced.requires_switch);
}

TEST_CASE("DecideMapLoadAction checks OTB compatibility rather than client ID alone", "[map_load_decision]") {
	const auto compatible_variant = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "10.98-custom",
		.resolved_target_id = "10.98",
		.loaded_protocol = 57,
		.loaded_items_major = 3,
		.map_protocol = 57,
		.map_items_major = 3,
	});
	REQUIRE(compatible_variant.resolution == MapLoadResolution::ProceedDirectly);
	REQUIRE_FALSE(compatible_variant.requires_switch);

	const auto fallback_incompatible_major = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "12.86",
		.resolved_target_id = "12.86",
		.loaded_protocol = 62,
		.loaded_items_major = 4,
		.map_protocol = 62,
		.map_items_major = 3,
	});
	REQUIRE(fallback_incompatible_major.resolution == MapLoadResolution::PromptMismatch);
	REQUIRE(fallback_incompatible_major.requires_switch);

	const auto mismatch = DecideMapLoadAction(MapLoadDecisionInput {
		.loaded_client_id = "13.10",
		.resolved_target_id = "12.86",
		.loaded_protocol = 63,
		.loaded_items_major = 3,
		.map_protocol = 62,
		.map_items_major = 3,
	});
	REQUIRE(mismatch.resolution == MapLoadResolution::PromptMismatch);
	REQUIRE(mismatch.requires_switch);
}

TEST_CASE("ResolveForcedLoadVersion converts the OTBM format to the reference map", "[map_load_decision]") {
    const auto upgrade = ResolveForcedLoadVersion(MAP_OTBM_3, MAP_OTBM_5, 70, 3);
    REQUIRE(upgrade.otbm == MAP_OTBM_5);
    REQUIRE(upgrade.protocol == 70);
    REQUIRE(upgrade.items_major == 3);

    const auto downgrade = ResolveForcedLoadVersion(MAP_OTBM_5, MAP_OTBM_3, 62, 3);
    REQUIRE(downgrade.otbm == MAP_OTBM_3);
    REQUIRE(downgrade.protocol == 62);
    REQUIRE(downgrade.items_major == 3);
}

TEST_CASE("ResolveForcedLoadVersion keeps the file OTBM format without a reference map", "[map_load_decision]") {
    const auto aligned = ResolveForcedLoadVersion(MAP_OTBM_3, std::nullopt, 70, 3);
    REQUIRE(aligned.otbm == MAP_OTBM_3);
    REQUIRE(aligned.protocol == 70);
    REQUIRE(aligned.items_major == 3);
}

TEST_CASE("SelectForceLoadReferenceOtbm prefers the current real map", "[map_load_decision]") {
    const OpenMapCandidate maps[] = {
        { .is_current = false, .is_real = true, .otbm = MAP_OTBM_3 },
        { .is_current = true, .is_real = true, .otbm = MAP_OTBM_5 },
    };
    REQUIRE(SelectForceLoadReferenceOtbm(maps) == MAP_OTBM_5);
}

TEST_CASE("SelectForceLoadReferenceOtbm falls back to the first real map when the current one is a placeholder", "[map_load_decision]") {
    const OpenMapCandidate maps[] = {
        { .is_current = true, .is_real = false, .otbm = MAP_OTBM_4 },
        { .is_current = false, .is_real = true, .otbm = MAP_OTBM_5 },
        { .is_current = false, .is_real = true, .otbm = MAP_OTBM_3 },
    };
    REQUIRE(SelectForceLoadReferenceOtbm(maps) == MAP_OTBM_5);
}

TEST_CASE("SelectForceLoadReferenceOtbm returns nothing without a real map", "[map_load_decision]") {
    const OpenMapCandidate placeholders[] = {
        { .is_current = true, .is_real = false, .otbm = MAP_OTBM_5 },
    };
    REQUIRE_FALSE(SelectForceLoadReferenceOtbm(placeholders).has_value());
    REQUIRE_FALSE(SelectForceLoadReferenceOtbm({}).has_value());
}

TEST_CASE("OtbmConversionDropsZones flags only leaving OTBM 5 with zones", "[map_load_decision]") {
    REQUIRE(OtbmConversionDropsZones(MAP_OTBM_5, MAP_OTBM_3, true));
    REQUIRE(OtbmConversionDropsZones(MAP_OTBM_5, MAP_OTBM_4, true));
    REQUIRE_FALSE(OtbmConversionDropsZones(MAP_OTBM_5, MAP_OTBM_3, false));
    REQUIRE_FALSE(OtbmConversionDropsZones(MAP_OTBM_5, MAP_OTBM_5, true));
    REQUIRE_FALSE(OtbmConversionDropsZones(MAP_OTBM_3, MAP_OTBM_5, true));
}

TEST_CASE("SelectForceLoadReferenceOtbm skips maps without a known OTBM format", "[map_load_decision]") {
    const OpenMapCandidate current_unknown[] = {
        { .is_current = true, .is_real = true, .otbm = MAP_OTBM_UNKNOWN },
        { .is_current = false, .is_real = true, .otbm = MAP_OTBM_5 },
    };
    REQUIRE(SelectForceLoadReferenceOtbm(current_unknown) == MAP_OTBM_5);

    const OpenMapCandidate only_unknown[] = {
        { .is_current = true, .is_real = true, .otbm = MAP_OTBM_UNKNOWN },
    };
    REQUIRE_FALSE(SelectForceLoadReferenceOtbm(only_unknown).has_value());
}
