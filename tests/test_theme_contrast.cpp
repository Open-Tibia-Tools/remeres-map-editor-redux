#include "ui/theme_contrast.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>

namespace {
    constexpr ThemeRgb kDarkText {230, 230, 230};
    constexpr ThemeRgb kDarkBg {30, 30, 30};
    constexpr ThemeRgb kLightText {0, 0, 0};
    constexpr ThemeRgb kLightBg {255, 255, 255};
    constexpr ThemeRgb kTextOnAccent {255, 255, 255};
} // namespace

TEST_CASE("PickBestContrastCandidate selects dark foreground on Warning in both Dark and Light themes", "[theme_contrast]")
{
    // Dark theme Warning: (240, 185, 64)
    const std::array<ThemeRgb, 3> dark_candidates {kDarkText, kDarkBg, kTextOnAccent};
    const ThemeRgb dark_fg = PickBestContrastCandidate(ThemeRgb {240, 185, 64}, dark_candidates);
    REQUIRE(dark_fg.r == kDarkBg.r);
    REQUIRE(dark_fg.g == kDarkBg.g);
    REQUIRE(dark_fg.b == kDarkBg.b);
    REQUIRE(ComputeWcagContrastRatio(ThemeRgb {240, 185, 64}, dark_fg) > 7.0);

    // Light theme Warning: (180, 120, 0) where Theme::Role::Background is white and Theme::Role::Text is black
    const std::array<ThemeRgb, 3> light_candidates {kLightText, kLightBg, kTextOnAccent};
    const ThemeRgb light_fg = PickBestContrastCandidate(ThemeRgb {180, 120, 0}, light_candidates);
    REQUIRE(light_fg.r == kLightText.r);
    REQUIRE(light_fg.g == kLightText.g);
    REQUIRE(light_fg.b == kLightText.b);
    REQUIRE(ComputeWcagContrastRatio(ThemeRgb {180, 120, 0}, light_fg) > 5.0);
}

TEST_CASE("PickBestContrastCandidate selects white text on PrimaryButton and dark text on Light SecondaryButton", "[theme_contrast]")
{
    const std::array<ThemeRgb, 3> dark_candidates {kDarkText, kDarkBg, kTextOnAccent};
    const ThemeRgb primary_fg = PickBestContrastCandidate(ThemeRgb {53, 108, 178}, dark_candidates);
    REQUIRE(primary_fg.r == kTextOnAccent.r);
    REQUIRE(primary_fg.g == kTextOnAccent.g);
    REQUIRE(primary_fg.b == kTextOnAccent.b);

    const std::array<ThemeRgb, 3> light_candidates {kLightText, kLightBg, kTextOnAccent};
    const ThemeRgb secondary_light_fg = PickBestContrastCandidate(ThemeRgb {224, 228, 236}, light_candidates);
    REQUIRE(secondary_light_fg.r == kLightText.r);
    REQUIRE(secondary_light_fg.g == kLightText.g);
    REQUIRE(secondary_light_fg.b == kLightText.b);
}

TEST_CASE("PickAccessibleForeground keeps high-contrast Warning on Dark and falls back on Light", "[theme_contrast]")
{
    // Dark theme Surface (45, 45, 48) + Warning (240, 185, 64) passes >= 4.5
    const ThemeRgb dark_warn = PickAccessibleForeground(ThemeRgb {45, 45, 48}, ThemeRgb {240, 185, 64}, ThemeRgb {200, 50, 50});
    REQUIRE(dark_warn.r == 240);
    REQUIRE(dark_warn.g == 185);
    REQUIRE(dark_warn.b == 64);

    // Light theme Surface (240, 240, 240) + Warning (180, 120, 0) < 4.5 -> falls back to Error (200, 0, 0)
    const ThemeRgb light_warn = PickAccessibleForeground(ThemeRgb {240, 240, 240}, ThemeRgb {180, 120, 0}, ThemeRgb {200, 0, 0});
    REQUIRE(light_warn.r == 200);
    REQUIRE(light_warn.g == 0);
    REQUIRE(light_warn.b == 0);
    REQUIRE(ComputeWcagContrastRatio(ThemeRgb {240, 240, 240}, light_warn) >= 4.5);
}

TEST_CASE("BlendThemeRgb and pulse ratio helpers stay bounded and vivid", "[theme_contrast]")
{
    constexpr ThemeRgb primary {53, 108, 178};
    constexpr ThemeRgb bright_accent {0, 150, 255};

    const ThemeRgb at_zero = BlendThemeRgb(primary, bright_accent, -0.5);
    REQUIRE(at_zero.r == primary.r);
    REQUIRE(at_zero.g == primary.g);
    REQUIRE(at_zero.b == primary.b);

    const ThemeRgb at_one = BlendThemeRgb(primary, bright_accent, 1.5);
    REQUIRE(at_one.r == bright_accent.r);
    REQUIRE(at_one.g == bright_accent.g);
    REQUIRE(at_one.b == bright_accent.b);

    const ThemeRgb midpoint = BlendThemeRgb(ThemeRgb {0, 100, 200}, ThemeRgb {100, 200, 250}, 0.5);
    REQUIRE(midpoint.r == 50);
    REQUIRE(midpoint.g == 150);
    REQUIRE(midpoint.b == 225);

    for (int step = -16; step < 64; ++step) {
        const double wave = ComputeNormalizedPulseWave(step);
        REQUIRE(wave >= 0.0);
        REQUIRE(wave <= 1.0);

        const double field_ratio = ComputeFieldPulseRatio(wave);
        REQUIRE(field_ratio >= 0.16);
        REQUIRE(field_ratio <= 0.34);

        const double btn_ratio = ComputeAccentButtonPulseRatio(wave);
        REQUIRE(btn_ratio >= 0.0);
        REQUIRE(btn_ratio <= 1.0);
    }

    // Wrapping at kPulseWavePeriodSteps preserves sine-wave continuity across period boundaries.
    REQUIRE(std::abs(ComputeNormalizedPulseWave(kPulseWavePeriodSteps) - ComputeNormalizedPulseWave(0)) < 1e-12);
    REQUIRE(std::abs(ComputeNormalizedPulseWave(359 + 1) - ComputeNormalizedPulseWave((359 + 1) % kPulseWavePeriodSteps)) < 1e-12);
}
