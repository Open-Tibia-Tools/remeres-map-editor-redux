#ifndef RME_RENDERING_DRAWERS_ENTITIES_CREATURE_LABEL_LAYOUT_H_
#define RME_RENDERING_DRAWERS_ENTITIES_CREATURE_LABEL_LAYOUT_H_

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <string_view>

namespace rme::rendering {

	struct LabelRect {
		float x = 0.0f;
		float y = 0.0f;
		float w = 0.0f;
		float h = 0.0f;
	};

	struct LabelColor {
		uint8_t r = 0;
		uint8_t g = 0;
		uint8_t b = 0;
		uint8_t a = 255;
	};

	struct CreatureNameBarLayout {
		float anchor_x = 0.0f;
		float name_bottom_y = 0.0f;
		LabelRect bar_background;
		LabelRect health_fill;
	};

	struct CreatureTimerLayout {
		float right_x = 0.0f;
		float bottom_y = 0.0f;
	};

	struct CreatureLabelPalette {
		// Matches OTClient Creature::setHealthPercent COLOR1(0x00, 0xBC, 0x00) and Color::black.
		static constexpr LabelColor kGreen {0x00, 0xBC, 0x00, 0xFF};
		static constexpr LabelColor kBlack {0x00, 0x00, 0x00, 0xFF};
	};

	namespace CreatureLabelConstants {
		inline constexpr float kTileSize = 32.0f;
		inline constexpr float kNameFontSize = 11.0f;
		inline constexpr float kBarWidth = 31.0f;
		inline constexpr float kBarHeight = 4.0f;
		inline constexpr float kHealthInset = 1.0f;
		inline constexpr float kHealthWidth = 29.0f;
		inline constexpr float kHealthHeight = 2.0f;
		inline constexpr float kDefaultTextHeight = 12.0f;
		inline constexpr float kMinNameBarSpacing = 2.0f;
		inline constexpr float kTimerPadding = 2.0f;

		inline constexpr std::array<std::array<float, 2>, 8> kOutlineOffsets {
			{{{-1.0f, -1.0f}},
			 {{0.0f, -1.0f}},
			 {{1.0f, -1.0f}},
			 {{-1.0f, 0.0f}},
			 {{1.0f, 0.0f}},
			 {{-1.0f, 1.0f}},
			 {{0.0f, 1.0f}},
			 {{1.0f, 1.0f}}}
		};
	} // namespace CreatureLabelConstants

	[[nodiscard]] inline CreatureNameBarLayout ComputeCreatureNameBarLayout(
		float tile_screen_x, float tile_screen_y, float inv_zoom, int displacement_x, int displacement_y, float text_height,
		float elevation_offset = 0.0f
	) noexcept
	{
		const float raw_anchor_x = tile_screen_x + (16.0f - static_cast<float>(displacement_x)) * inv_zoom;
		const float raw_anchor_y = tile_screen_y + (-static_cast<float>(displacement_y) - 2.0f - elevation_offset) * inv_zoom;

		const float anchor_x = std::round(raw_anchor_x);
		const float anchor_y = std::round(raw_anchor_y);

		const float bar_x = std::round(raw_anchor_x - CreatureLabelConstants::kBarWidth * 0.5f);
		float bar_y = anchor_y;

		const float text_top = anchor_y - CreatureLabelConstants::kDefaultTextHeight;
		const float text_bottom = text_top + std::max(0.0f, text_height);
		if (bar_y - text_bottom < CreatureLabelConstants::kMinNameBarSpacing) {
			bar_y = std::round(text_bottom + CreatureLabelConstants::kMinNameBarSpacing);
		}

		const float name_bottom_y = bar_y - CreatureLabelConstants::kMinNameBarSpacing;

		return CreatureNameBarLayout {
			.anchor_x = anchor_x,
			.name_bottom_y = name_bottom_y,
			.bar_background
			= LabelRect {.x = bar_x, .y = bar_y, .w = CreatureLabelConstants::kBarWidth, .h = CreatureLabelConstants::kBarHeight},
			.health_fill
			= LabelRect {.x = bar_x + CreatureLabelConstants::kHealthInset, .y = bar_y + CreatureLabelConstants::kHealthInset, .w = CreatureLabelConstants::kHealthWidth, .h = CreatureLabelConstants::kHealthHeight}
		};
	}

	[[nodiscard]] inline CreatureTimerLayout ComputeCreatureTimerLayout(float tile_screen_x, float tile_screen_y, float inv_zoom) noexcept
	{
		const float tile_size_screen = CreatureLabelConstants::kTileSize * inv_zoom;
		return CreatureTimerLayout {
			.right_x = std::round(tile_screen_x + tile_size_screen - CreatureLabelConstants::kTimerPadding),
			.bottom_y = std::round(tile_screen_y + tile_size_screen - CreatureLabelConstants::kTimerPadding)
		};
	}

	[[nodiscard]] inline bool ShouldDisplayCreatureTimer(bool is_npc, int spawntime) noexcept
	{
		return !is_npc && spawntime > 0;
	}

	[[nodiscard]] inline std::string_view FormatSpawnTimerInto(std::array<char, 16>& buffer, int spawntime) noexcept
	{
		if (spawntime <= 0) {
			return {};
		}
		const auto res = std::format_to_n(buffer.data(), buffer.size(), "{}s", spawntime);
		return std::string_view(buffer.data(), static_cast<size_t>(res.out - buffer.data()));
	}

} // namespace rme::rendering

#endif
