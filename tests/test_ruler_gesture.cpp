#include "rendering/ui/ruler_gesture.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("an off ruler consumes nothing", "[ruler]") {
	RulerGesture ruler;
	CHECK_FALSE(ruler.IsEnabled());
	CHECK_FALSE(ruler.OnButtonDown(Position(1, 1, 7)));
	CHECK_FALSE(ruler.OnMotion(Position(2, 2, 7)));
	CHECK_FALSE(ruler.OnButtonUp(Position(2, 2, 7)));
	CHECK_FALSE(ruler.OnEscape());
	CHECK_FALSE(ruler.Current());
}

TEST_CASE("press, drag and release measure from A to B and keep the result", "[ruler]") {
	RulerGesture ruler;
	ruler.Toggle();
	REQUIRE(ruler.IsEnabled());
	CHECK_FALSE(ruler.Current());

	CHECK(ruler.OnButtonDown(Position(10, 10, 7)));
	CHECK(ruler.IsMeasuring());
	REQUIRE(ruler.Current());
	CHECK(ruler.Current()->to == Position(10, 10, 7));

	CHECK(ruler.OnMotion(Position(12, 13, 7)));
	CHECK_FALSE(ruler.OnMotion(Position(12, 13, 7))); // same tile: no redraw needed
	REQUIRE(ruler.Current());
	CHECK(ruler.Current()->to == Position(12, 13, 7));

	CHECK(ruler.OnButtonUp(Position(14, 13, 7)));
	CHECK_FALSE(ruler.IsMeasuring());
	REQUIRE(ruler.Current());
	CHECK(ruler.Current()->from == Position(10, 10, 7));
	CHECK(ruler.Current()->to == Position(14, 13, 7));

	// Moving after the release does not change the shown result.
	CHECK_FALSE(ruler.OnMotion(Position(20, 20, 7)));
	REQUIRE(ruler.Current());
	CHECK(ruler.Current()->to == Position(14, 13, 7));
}

TEST_CASE("the next press starts a new measurement", "[ruler]") {
	RulerGesture ruler;
	ruler.SetEnabled(true);
	ruler.OnButtonDown(Position(1, 1, 7));
	ruler.OnButtonUp(Position(5, 5, 7));
	ruler.OnButtonDown(Position(30, 30, 6));
	REQUIRE(ruler.Current());
	CHECK(ruler.Current()->from == Position(30, 30, 6));
	CHECK(ruler.Current()->to == Position(30, 30, 6));
}

TEST_CASE("Esc and toggling off forget the measurement", "[ruler]") {
	RulerGesture ruler;
	ruler.SetEnabled(true);
	ruler.OnButtonDown(Position(1, 1, 7));
	ruler.OnButtonUp(Position(5, 5, 7));
	CHECK(ruler.OnEscape());
	CHECK_FALSE(ruler.IsEnabled());
	CHECK_FALSE(ruler.Current());

	ruler.Toggle();
	CHECK(ruler.IsEnabled());
	CHECK_FALSE(ruler.Current()); // a fresh ruler shows nothing until the first press
	ruler.OnButtonDown(Position(2, 2, 7));
	ruler.Toggle();
	CHECK_FALSE(ruler.IsMeasuring());
	CHECK_FALSE(ruler.Current());
}

TEST_CASE("focus loss ends the drag but keeps what was measured", "[ruler]") {
	RulerGesture ruler;
	ruler.SetEnabled(true);
	ruler.OnButtonDown(Position(1, 1, 7));
	ruler.OnMotion(Position(4, 1, 7));
	ruler.OnFocusLost();
	CHECK_FALSE(ruler.IsMeasuring());
	REQUIRE(ruler.Current());
	CHECK(ruler.Current()->to == Position(4, 1, 7));
	CHECK(ruler.IsEnabled());
}

TEST_CASE("a release without a press is still consumed while the ruler is on", "[ruler]") {
	RulerGesture ruler;
	ruler.SetEnabled(true);
	CHECK(ruler.OnButtonUp(Position(3, 3, 7)));
	CHECK_FALSE(ruler.Current());
}
