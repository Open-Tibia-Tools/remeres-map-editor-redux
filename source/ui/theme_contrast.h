#ifndef RME_THEME_CONTRAST_H_
#define RME_THEME_CONTRAST_H_

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>

struct ThemeRgb {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

namespace rme::ui::detail {

    [[nodiscard]] inline double LinearizeSrgbChannel(uint8_t channel) noexcept
    {
        const double srgb = static_cast<double>(channel) / 255.0;
        if (srgb <= 0.04045) {
            return srgb / 12.92;
        }
        return std::pow((srgb + 0.055) / 1.055, 2.4);
    }

} // namespace rme::ui::detail

[[nodiscard]] inline double ComputeRelativeLuminance(ThemeRgb color) noexcept
{
    const double r = rme::ui::detail::LinearizeSrgbChannel(color.r);
    const double g = rme::ui::detail::LinearizeSrgbChannel(color.g);
    const double b = rme::ui::detail::LinearizeSrgbChannel(color.b);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

[[nodiscard]] inline double ComputeWcagContrastRatio(ThemeRgb a, ThemeRgb b) noexcept
{
    const double lum_a = ComputeRelativeLuminance(a);
    const double lum_b = ComputeRelativeLuminance(b);
    const double lighter = (lum_a > lum_b) ? lum_a : lum_b;
    const double darker = (lum_a < lum_b) ? lum_a : lum_b;
    return (lighter + 0.05) / (darker + 0.05);
}

[[nodiscard]] inline ThemeRgb PickBestContrastCandidate(ThemeRgb background, std::span<const ThemeRgb> candidates) noexcept
{
    if (candidates.empty()) {
        return ThemeRgb {};
    }

    ThemeRgb best = candidates.front();
    double best_ratio = ComputeWcagContrastRatio(background, best);
    for (size_t i = 1; i < candidates.size(); ++i) {
        const double ratio = ComputeWcagContrastRatio(background, candidates[i]);
        if (ratio > best_ratio) {
            best_ratio = ratio;
            best = candidates[i];
        }
    }
    return best;
}

[[nodiscard]] inline ThemeRgb
PickAccessibleForeground(ThemeRgb background, ThemeRgb preferred, ThemeRgb fallback, double min_ratio = 4.5) noexcept
{
    if (ComputeWcagContrastRatio(background, preferred) >= min_ratio) {
        return preferred;
    }
    return fallback;
}

[[nodiscard]] inline ThemeRgb BlendThemeRgb(ThemeRgb base, ThemeRgb overlay, double ratio) noexcept
{
    const double r = std::clamp(ratio, 0.0, 1.0);
    const auto ch = [r](uint8_t a, uint8_t b) noexcept -> uint8_t {
        return static_cast<uint8_t>(std::lround(static_cast<double>(a) * (1.0 - r) + static_cast<double>(b) * r));
    };
    return ThemeRgb {
        .r = ch(base.r, overlay.r),
        .g = ch(base.g, overlay.g),
        .b = ch(base.b, overlay.b),
    };
}

inline constexpr int kPulseWavePeriodSteps = 32;

[[nodiscard]] inline double ComputeNormalizedPulseWave(int step) noexcept
{
    const int wrapped = ((step % kPulseWavePeriodSteps) + kPulseWavePeriodSteps) % kPulseWavePeriodSteps;
    return 0.5 + 0.5 * std::sin(static_cast<double>(wrapped) * 3.14159265358979323846 / 16.0);
}

[[nodiscard]] constexpr double ComputeFieldPulseRatio(double normalized_wave) noexcept
{
    return 0.16 + 0.18 * std::clamp(normalized_wave, 0.0, 1.0);
}

[[nodiscard]] constexpr double ComputeAccentButtonPulseRatio(double normalized_wave) noexcept
{
    return std::clamp(normalized_wave, 0.0, 1.0);
}

#endif
