// SPDX-License-Identifier: MIT
#pragma once

#include <span>

namespace rme::ui::welcome {

    enum class StartupValueFitMode {
        Wrap,
        EllipsizeMiddle,
    };

    /// Decides whether a value should wrap at spaces or be middle-ellipsized given measured token widths.
    [[nodiscard]] constexpr StartupValueFitMode DecideStartupValueFit(std::span<const int> tokenWidths, int availableWidth) noexcept
    {
        if (availableWidth <= 0) {
            return tokenWidths.empty() ? StartupValueFitMode::Wrap : StartupValueFitMode::EllipsizeMiddle;
        }
        for (const int width : tokenWidths) {
            if (width > availableWidth) {
                return StartupValueFitMode::EllipsizeMiddle;
            }
        }
        return StartupValueFitMode::Wrap;
    }

} // namespace rme::ui::welcome
