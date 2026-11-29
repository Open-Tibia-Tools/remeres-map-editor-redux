// SPDX-License-Identifier: MIT
#pragma once

#include <wx/event.h>
#include <wx/scrolwin.h>
#include <wx/weakref.h>
#include <wx/window.h>

namespace rme::ui::controls {

    /**
     * @brief Disables changing selection via mouse wheel on a dropdown control (`wxChoice` / `wxComboBox`)
     *        and forwards wheel events to the nearest enclosing scrollable `wxScrolledWindow`.
     */
    inline void DisableMouseWheelOnDropdown(wxWindow* dropdown)
    {
        if (!dropdown) {
            return;
        }
        wxWeakRef<wxWindow> safeDropdown(dropdown);
        dropdown->Bind(wxEVT_MOUSEWHEEL, [safeDropdown](wxMouseEvent& event) {
            event.Skip(false);
            wxWindow* ctrl = safeDropdown.get();
            if (!ctrl) {
                return;
            }

            const int axis = (event.GetWheelAxis() == wxMOUSE_WHEEL_HORIZONTAL) ? wxHORIZONTAL : wxVERTICAL;
            wxWindow* cursor = ctrl->GetParent();
            while (cursor && !cursor->IsTopLevel()) {
                if (auto* scrolled = dynamic_cast<wxScrolledWindow*>(cursor)) {
                    int stepX = 0;
                    int stepY = 0;
                    scrolled->GetScrollPixelsPerUnit(&stepX, &stepY);
                    const int step = (axis == wxVERTICAL) ? stepY : stepX;
                    if (step > 0 || scrolled->HasScrollbar(axis)) {
                        wxMouseEvent forwarded(event);
                        forwarded.SetEventObject(scrolled);
                        forwarded.SetId(scrolled->GetId());
                        forwarded.SetPosition(scrolled->ScreenToClient(ctrl->ClientToScreen(event.GetPosition())));
                        forwarded.StopPropagation();
                        scrolled->GetEventHandler()->ProcessEvent(forwarded);
                        return;
                    }
                }
                cursor = cursor->GetParent();
            }
        });
    }

} // namespace rme::ui::controls
