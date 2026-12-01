// SPDX-License-Identifier: MIT
#include <catch2/catch_test_macros.hpp>

#include "ui/tile_properties/count_field_edit.h"

#include <optional>

// CodeRabbit on #1166: two stacks at 7, clear Count, Tab, return, Tab. The control
// normalised the cleared field to 0 and reported it as a spin change, which armed the
// edit, so the second Tab wrote 0 to both stacks.
TEST_CASE("clearing the count and leaving twice keeps every count", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(7);

	edit.Typed(); // the field is cleared
	CHECK(edit.Commit("", 0) == std::nullopt); // Tab
	CHECK_FALSE(edit.Spun(0)); // the control fills in its minimum
	CHECK(edit.Settle() == 7); // the field shows the kept count again

	// Return to the field and Tab again without typing.
	CHECK(edit.Commit("7", 7) == std::nullopt);
	CHECK_FALSE(edit.Pending());
}

TEST_CASE("a field of blanks counts as cleared", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(3);
	edit.Typed();
	CHECK(edit.Commit("  \t", 0) == std::nullopt);
	CHECK(edit.Settle() == 3);
}

TEST_CASE("typed values and arrow clicks are written", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(7);
	edit.Typed();
	CHECK(edit.Commit("12", 12) == 12);

	edit.Load(12);
	CHECK(edit.Spun(13)); // an arrow click
	CHECK(edit.Pending());
	CHECK(edit.Commit("13", 13) == 13);
}

TEST_CASE("leaving an untouched field writes nothing", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(5);
	CHECK(edit.Commit("5", 5) == std::nullopt);
	CHECK(edit.Settle() == std::nullopt);
}

TEST_CASE("an arrow click after a settled clear is an edit again", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(7);
	edit.Typed();
	CHECK(edit.Commit("", 0) == std::nullopt);
	// The control did not report anything (its value had not changed).
	CHECK(edit.Settle() == 7);
	CHECK(edit.Spun(8));
	CHECK(edit.Commit("8", 8) == 8);
}

TEST_CASE("loading a new item drops a pending clear", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(7);
	edit.Typed();
	CHECK(edit.Commit("", 0) == std::nullopt);
	edit.Load(2);
	CHECK(edit.Settle() == std::nullopt);
	CHECK(edit.Spun(3));
}

TEST_CASE("the control reporting the value just typed is not a new edit", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(7);
	edit.Typed();
	CHECK(edit.Commit("5", 5) == 5); // Tab writes 5
	edit.Load(5); // the panel reloads the places
	CHECK_FALSE(edit.Spun(5)); // the control then reports 5 itself
	CHECK(edit.Settle() == std::nullopt);
	// Leaving the field again without typing writes nothing.
	CHECK(edit.Commit("5", 5) == std::nullopt);
}

TEST_CASE("a value the control corrected on focus loss is an edit", "[count_field_edit]") {
	CountFieldEdit edit;
	edit.Load(7);
	edit.Typed();
	CHECK(edit.Commit("500", 500) == 500);
	// The control clamps the text to its maximum and reports that.
	CHECK(edit.Spun(100));
	CHECK(edit.Commit("100", 100) == 100);
}
