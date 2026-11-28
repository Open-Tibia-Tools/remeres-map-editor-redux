#ifndef RME_ITEM_DEFINITIONS_FORMATS_DAT_DRAW_OFFSET_H_
#define RME_ITEM_DEFINITIONS_FORMATS_DAT_DRAW_OFFSET_H_

#include <cstdint>
#include <limits>

// Signed sprite draw offset (DAT displacement / protobuf appearance shift).
// A value the renderer cannot hold is reported and replaced by 0 instead of
// wrapping or saturating into a far-off position.
struct DrawOffsetResult {
	int16_t value = 0;
	bool out_of_range = false;

	friend constexpr bool operator==(const DrawOffsetResult&, const DrawOffsetResult&) = default;
};

[[nodiscard]] constexpr DrawOffsetResult ResolveDrawOffset(int64_t value) noexcept {
	if (value < std::numeric_limits<int16_t>::min() || value > std::numeric_limits<int16_t>::max()) {
		return { 0, true };
	}
	return { static_cast<int16_t>(value), false };
}

// appearances.proto declares shift.x/y as uint32, but asset editors write negative
// shifts (e.g. -14), which arrive as their two's complement (4294967282).
[[nodiscard]] constexpr DrawOffsetResult ResolveProtobufShift(uint32_t raw) noexcept {
	return ResolveDrawOffset(static_cast<int32_t>(raw));
}

#endif
