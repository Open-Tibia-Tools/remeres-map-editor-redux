#ifndef RME_RENDERING_CORE_PERFORMANCE_MODE_H_
#define RME_RENDERING_CORE_PERFORMANCE_MODE_H_

namespace rme::rendering {

	// Preferences > Performance: one choice that sets several render trade-offs at once.
	enum class PerformanceMode : int {
		Standard = 0, // repaint continuously while anything animates (the classic behaviour)
		Balanced = 1, // repaint only when a visible sprite changes frame
		PowerSaver = 2, // Balanced, and animations stop when zoomed out below 25%
	};

	inline constexpr PerformanceMode kDefaultPerformanceMode = PerformanceMode::Balanced;

	// Editor-wide animation LOD: sprite frames are not advanced at this zoom (10%) and beyond.
	inline constexpr double kAnimationLodZoom = 10.0;
	// Power saver stops animations past 25% (zoom 4.0 = one tile per 8 px).
	inline constexpr double kPowerSaverMaxAnimatedZoom = 4.0;

	struct PerformanceProfile {
		bool pace_animation_repaints = true;
		double max_animated_zoom = kAnimationLodZoom; // animations run while zoom <= this (and below the LOD)
	};

	// Settings store the mode as an int; unknown values fall back to the default mode.
	[[nodiscard]] constexpr PerformanceMode PerformanceModeFromSetting(int value) noexcept {
		switch (value) {
			case static_cast<int>(PerformanceMode::Standard):
				return PerformanceMode::Standard;
			case static_cast<int>(PerformanceMode::Balanced):
				return PerformanceMode::Balanced;
			case static_cast<int>(PerformanceMode::PowerSaver):
				return PerformanceMode::PowerSaver;
			default:
				return kDefaultPerformanceMode;
		}
	}

	[[nodiscard]] constexpr PerformanceProfile ProfileFor(PerformanceMode mode) noexcept {
		switch (mode) {
			case PerformanceMode::Standard:
				return { .pace_animation_repaints = false, .max_animated_zoom = kAnimationLodZoom };
			case PerformanceMode::PowerSaver:
				return { .pace_animation_repaints = true, .max_animated_zoom = kPowerSaverMaxAnimatedZoom };
			case PerformanceMode::Balanced:
				break;
		}
		return { .pace_animation_repaints = true, .max_animated_zoom = kAnimationLodZoom };
	}

	// Whether sprite frames advance at this zoom: always below the editor LOD, and in power saver
	// only up to 25%.
	[[nodiscard]] constexpr bool AnimatesAtZoom(const PerformanceProfile& profile, double zoom) noexcept {
		return zoom < kAnimationLodZoom && zoom <= profile.max_animated_zoom;
	}

} // namespace rme::rendering

#endif
