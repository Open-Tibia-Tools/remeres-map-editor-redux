// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

namespace rme::app::preferences {

    struct RgbaBlendDefault {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 255;
        int blendMode = 0; // 0 = Alpha Blend, 1 = Multiplicative
    };

    struct OverlayDefaultsTable {
        RgbaBlendDefault primaryCursor {0, 166, 0, 128, 0};
        RgbaBlendDefault altCursor {0, 166, 0, 128, 0};
        bool cursorShowOutline = true;

        bool zoneBordersEnabled = false;
        RgbaBlendDefault zoneBorder {13, 13, 18, 250, 0};
        RgbaBlendDefault zonePz {20, 117, 255, 122, 0};
        RgbaBlendDefault zoneNoPvp {0, 219, 92, 117, 0};
        RgbaBlendDefault zoneNoLogout {255, 122, 0, 122, 0};
        RgbaBlendDefault zonePvp {245, 26, 51, 122, 0};
        RgbaBlendDefault zoneBlocking {0, 0, 0, 89, 0};
        RgbaBlendDefault zoneSpawn {255, 0, 128, 89, 1};
        RgbaBlendDefault houseActive {89, 191, 13, 133, 1};
        RgbaBlendDefault houseInactive {92, 56, 166, 133, 1};
    };

    inline constexpr OverlayDefaultsTable kOverlayDefaults {};

} // namespace rme::app::preferences
