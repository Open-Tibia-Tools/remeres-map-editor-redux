// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

#include <wx/string.h>

#include "app/preferences/overlay_defaults.h"

class wxChoice;
class wxSpinCtrl;
class wxStaticText;

namespace rme::ui::controls {
    class ColorSwatchButton;
    class SectionBox;
} // namespace rme::ui::controls

namespace rme::ui::dialogs {

    /// One "color swatch + opacity % + blend mode" form row editing an RgbaBlendDefault overlay value.
    class OverlayColorRow {
    public:
        OverlayColorRow(rme::ui::controls::SectionBox& section, const wxString& label, const wxString& tooltip);

        void Set(const rme::app::preferences::RgbaBlendDefault& value);
        [[nodiscard]] rme::app::preferences::RgbaBlendDefault Read() const;
        /// Rebases the exact alpha that an untouched opacity percentage maps back to.
        void MarkSaved(uint8_t alpha) noexcept;
        void RefreshTheme();

    private:
        rme::ui::controls::ColorSwatchButton* m_swatch = nullptr;
        wxSpinCtrl* m_opacitySpin = nullptr;
        wxChoice* m_blendChoice = nullptr;
        wxStaticText* m_opacityLabel = nullptr;
        wxStaticText* m_pctLabel = nullptr;
        wxStaticText* m_modeLabel = nullptr;
        uint8_t m_loadedAlpha = 255;
    };

} // namespace rme::ui::dialogs
