#ifndef RME_MAP_MAP_VERSION_ID_H_
#define RME_MAP_MAP_VERSION_ID_H_

#include <cstdint>

// OTBM versions
enum MapVersionID {
    MAP_OTBM_UNKNOWN = -1,
    MAP_OTBM_1 = 0,
    MAP_OTBM_2 = 1,
    MAP_OTBM_3 = 2,
    MAP_OTBM_4 = 3,
    MAP_OTBM_5 = 4,
};

inline MapVersionID normalizeOtbmVersion(uint32_t raw_version) noexcept {
    if (raw_version == 4 || raw_version == 5) {
        return MAP_OTBM_5;
    }
    return static_cast<MapVersionID>(raw_version);
}

// Only OTBM 5 stores zones, so leaving it drops the map's zones on the next save.
[[nodiscard]] constexpr bool OtbmConversionDropsZones(MapVersionID from, MapVersionID to, bool has_zones) noexcept {
    return has_zones && from == MAP_OTBM_5 && to < MAP_OTBM_5;
}

#endif // RME_MAP_MAP_VERSION_ID_H_
