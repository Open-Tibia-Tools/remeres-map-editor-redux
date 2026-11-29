// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>

#include <wx/event.h>
#include <wx/scrolwin.h>
#include <wx/weakref.h>
#include <wx/window.h>

namespace rme::ui::controls {

    /**
     * @brief Disables changing selection via mouse wheel on a dropdown control (`wxChoice` / `wxComboBox`)
     *        and scrolls the nearest enclosing `wxScrolledWindow` directly using portable scroll units
     *        (works on both wxMSW and wxGTK, unlike synthetic `ProcessEvent` forwarding).
     */
    inline void DisableMouseWheelOnDropdown(wxWindow* dropdown)
    {
        if (!dropdown) {
            return;
        }
        wxWeakRef<wxWindow> safeDropdown(dropdown);
        dropdown->Bind(wxEVT_MOUSEWHEEL, [safeDropdown, accumV = 0, accumH = 0](wxMouseEvent& event) mutable {
            event.Skip(false);
            wxWindow* ctrl = safeDropdown.get();
            if (!ctrl) {
                return;
            }

            const int wheelDelta = event.GetWheelDelta();
            if (wheelDelta <= 0) {
                return;
            }

            const bool isHorizontal = (event.GetWheelAxis() == wxMOUSE_WHEEL_HORIZONTAL);
            wxWindow* cursor = ctrl->GetParent();
            while (cursor && !cursor->IsTopLevel()) {
                if (auto* scrolled = dynamic_cast<wxScrolledWindow*>(cursor)) {
                    int stepX = 0;
                    int stepY = 0;
                    scrolled->GetScrollPixelsPerUnit(&stepX, &stepY);
                    const int axisStep = isHorizontal ? stepX : stepY;
                    const wxSize clientSize = scrolled->GetClientSize();
                    const wxSize virtualSize = scrolled->GetVirtualSize();
                    const int clientSpan = isHorizontal ? clientSize.GetWidth() : clientSize.GetHeight();
                    const int virtualSpan = isHorizontal ? virtualSize.GetWidth() : virtualSize.GetHeight();

                    if (axisStep > 0 && virtualSpan > clientSpan) {
                        int& accum = isHorizontal ? accumH : accumV;
                        accum += event.GetWheelRotation();
                        const int steps = accum / wheelDelta;
                        if (steps == 0) {
                            return;
                        }
                        accum -= steps * wheelDelta;

                        const int pageUnits = std::max(1, clientSpan / axisStep);
                        const int perStepUnits = event.IsPageScroll() ? pageUnits : std::max(1, event.GetLinesPerAction());
                        const int deltaUnits = steps * perStepUnits;
                        const int maxStart = std::max(0, (virtualSpan - clientSpan + axisStep - 1) / axisStep);

                        int vx = 0;
                        int vy = 0;
                        scrolled->GetViewStart(&vx, &vy);
                        if (isHorizontal) {
                            const int nextX = std::clamp(vx + deltaUnits, 0, maxStart);
                            scrolled->Scroll(nextX, vy);
                        } else {
                            const int nextY = std::clamp(vy - deltaUnits, 0, maxStart);
                            scrolled->Scroll(vx, nextY);
                        }
                        return;
                    }
                }
                cursor = cursor->GetParent();
            }
        });
    }

} // namespace rme::ui::controls
