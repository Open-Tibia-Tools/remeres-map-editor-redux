#ifndef RME_RENDERING_INDICATORS_ZONE_FLAGS_H_
#define RME_RENDERING_INDICATORS_ZONE_FLAGS_H_

#include <cstdint>

namespace rme::rendering {

// Bitmask constants packed into uint32_t zone_flags (Location 7)
inline constexpr uint32_t ZONE_FLAG_BLOCKING       = 1u << 0;  // Bit 0: Pathing blocking (Red wash)
inline constexpr uint32_t ZONE_FLAG_SPAWN          = 1u << 1;  // Bit 1: Spawn radius (Magenta wash)
inline constexpr uint32_t ZONE_FLAG_PZ             = 1u << 2;  // Bit 2: Protection Zone (Yellow wash)
inline constexpr uint32_t ZONE_FLAG_NOPVP          = 1u << 3;  // Bit 3: No-PvP Zone (Green wash)
inline constexpr uint32_t ZONE_FLAG_NOLOGOUT       = 1u << 4;  // Bit 4: No-Logout Zone (Orange wash)
inline constexpr uint32_t ZONE_FLAG_PVPZONE        = 1u << 5;  // Bit 5: PvP Zone (Crimson wash)

// Outer connected borders for blocking (Bits 6-9)
inline constexpr uint32_t ZONE_FLAG_BLOCK_BORDER_N = 1u << 6;  // Bit 6: North blocking border
inline constexpr uint32_t ZONE_FLAG_BLOCK_BORDER_S = 1u << 7;  // Bit 7: South blocking border
inline constexpr uint32_t ZONE_FLAG_BLOCK_BORDER_W = 1u << 8;  // Bit 8: West blocking border
inline constexpr uint32_t ZONE_FLAG_BLOCK_BORDER_E = 1u << 9;  // Bit 9: East blocking border

// Outer connected borders for special zones (Bits 10-13)
inline constexpr uint32_t ZONE_FLAG_ZONE_BORDER_N  = 1u << 10; // Bit 10: North zone border
inline constexpr uint32_t ZONE_FLAG_ZONE_BORDER_S  = 1u << 11; // Bit 11: South zone border
inline constexpr uint32_t ZONE_FLAG_ZONE_BORDER_W  = 1u << 12; // Bit 12: West zone border
inline constexpr uint32_t ZONE_FLAG_ZONE_BORDER_E  = 1u << 13; // Bit 13: East zone border

// Outer borders for spawn rectangles (Bits 14-17)
inline constexpr uint32_t ZONE_FLAG_SPAWN_BORDER_N = 1u << 14; // Bit 14: North spawn border
inline constexpr uint32_t ZONE_FLAG_SPAWN_BORDER_S = 1u << 15; // Bit 15: South spawn border
inline constexpr uint32_t ZONE_FLAG_SPAWN_BORDER_W = 1u << 16; // Bit 16: West spawn border
inline constexpr uint32_t ZONE_FLAG_SPAWN_BORDER_E = 1u << 17; // Bit 17: East spawn border

// Dedicated cluster badge indicator quad (Bit 18)
inline constexpr uint32_t ZONE_FLAG_CLUSTER_BADGE  = 1u << 18; // Bit 18: Fixed World Center cluster badge quad

// Multiplicative blend mode flag for overlay quads (Bit 19)
inline constexpr uint32_t ZONE_FLAG_MULTIPLICATIVE = 1u << 19; // Bit 19: Multiplicative blending quad

// Highlight items overlay (Bit 20)
inline constexpr uint32_t ZONE_FLAG_HIGHLIGHT_ITEMS = 1u << 20; // Bit 20: Tile has highlighted items

// Dedicated border pass for crisp alpha-blended kitchen tile borders (Bit 21)
inline constexpr uint32_t ZONE_FLAG_BORDER_PASS     = 1u << 21; // Bit 21: Dedicated alpha border pass

// House overlay / perimeter border (Bit 22)
inline constexpr uint32_t ZONE_FLAG_HOUSE           = 1u << 22; // Bit 22: House overlay / border

// Extended pathing shader: item blocking tint (Bit 23)
inline constexpr uint32_t ZONE_FLAG_ITEM_BLOCKING   = 1u << 23; // Bit 23: Extended pathing shader item blocking tint
inline constexpr uint32_t ZONE_FLAG_HOUSE_GROUND    = 1u << 24; // Bit 24: House ground tile (vs item/wall)
inline constexpr uint32_t ZONE_FLAG_INDICATOR_SHIFT = 25u;
inline constexpr uint32_t ZONE_FLAG_INDICATOR_MASK = 0x1Fu << ZONE_FLAG_INDICATOR_SHIFT;

struct ZoneFlagsHalves {
    float lo = 0.0f;
    float hi = 0.0f;
};

/// Splits 32-bit zone_flags into two exact 16-bit integer floats (0..65535) to avoid
/// GPU driver bugs with integer vertex attributes (glVertexArrayAttribIFormat).
[[nodiscard]] constexpr ZoneFlagsHalves PackZoneFlagsHalves(uint32_t zone_flags) noexcept
{
    return {
        static_cast<float>(zone_flags & 0xFFFFu),
        static_cast<float>((zone_flags >> 16u) & 0xFFFFu),
    };
}

/// Reconstructs 32-bit zone_flags from two 16-bit float halves using nearest-integer rounding.
[[nodiscard]] constexpr uint32_t UnpackZoneFlagsHalves(float lo, float hi) noexcept
{
    const uint32_t lo_bits = static_cast<uint32_t>(lo + 0.5f) & 0xFFFFu;
    const uint32_t hi_bits = static_cast<uint32_t>(hi + 0.5f) & 0xFFFFu;
    return lo_bits | (hi_bits << 16u);
}

[[nodiscard]] constexpr uint32_t MakeIndicatorZoneFlag(uint8_t indicator_type) noexcept {
    return (static_cast<uint32_t>(indicator_type) & 0x1Fu) << ZONE_FLAG_INDICATOR_SHIFT;
}
[[nodiscard]] constexpr uint8_t GetIndicatorTypeFromZoneFlags(uint32_t flags) noexcept {
    return static_cast<uint8_t>((flags >> ZONE_FLAG_INDICATOR_SHIFT) & 0x1Fu);
}

[[nodiscard]] constexpr uint32_t MakeHighlightItemsFlags() noexcept {
	return ZONE_FLAG_HIGHLIGHT_ITEMS | ZONE_FLAG_MULTIPLICATIVE;
}

/// Builds flags for a dedicated `ZONE_FLAG_BORDER_PASS` quad, enabling multiplicative blend when requested.
[[nodiscard]] constexpr uint32_t MakeZoneBorderPassFlags(uint32_t base_flags, int border_blend_mode = 0) noexcept
{
    uint32_t flags = (base_flags & ~ZONE_FLAG_MULTIPLICATIVE) | ZONE_FLAG_BORDER_PASS;
    if (border_blend_mode == 1) {
        flags |= ZONE_FLAG_MULTIPLICATIVE;
    }
    return flags;
}

} // namespace rme::rendering

class Tile;

namespace rme::rendering {
[[nodiscard]] bool IsTilePathBlocking(const Tile* t) noexcept;
} // namespace rme::rendering

#endif // RME_RENDERING_INDICATORS_ZONE_FLAGS_H_
