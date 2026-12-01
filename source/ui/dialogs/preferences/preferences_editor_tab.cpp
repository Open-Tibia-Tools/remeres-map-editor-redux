// SPDX-License-Identifier: MIT
#include "ui/dialogs/preferences/preferences_editor_tab.h"

#include <wx/checkbox.h>
#include <wx/scrolwin.h>
#include <wx/spinctrl.h>

#include "app/preferences/preferences_model.h"
#include "ui/controls/section_box.h"

namespace rme::ui::dialogs {

    using rme::app::preferences::PreferenceDraft;

    EditorPreferencesTab::EditorPreferencesTab(wxWindow* parent) :
        m_page(parent)
    {
        auto* brushSec = m_page.AddSection("Brush Placement & Behavior");
        m_autoAssignDoorIdChk = AddCheckBoxRow(
            brushSec, "Auto-assign unique IDs to house doors",
            "Automatically assigns the next unused Door ID when placing a door inside a house."
        );
        m_eraserLeaveUniqueChk = AddCheckBoxRow(
            brushSec, "Eraser preserves containers and unique items",
            "Protects non-empty containers and items with an Action ID or Unique ID from the Eraser brush."
        );
        m_doodadEraseLikeChk = AddCheckBoxRow(
            brushSec, "Doodad brush only erases matching doodads",
            "Limits erasing with a Doodad brush (Ctrl+Click) to items defined by that specific doodad brush."
        );
        m_houseRemoveItemsChk = AddCheckBoxRow(
            brushSec, "House brush clears respawnable items",
            "Removes loose non-structural items from tiles when marking them as part of a house."
        );
        m_autoCreateSpawnChk = AddCheckBoxRow(
            brushSec, "Auto-create spawn zone when placing creatures",
            "Automatically places a default spawn area beneath monsters/NPCs dropped outside any existing spawn zone."
        );
        m_page.Place(brushSec);

        auto* safetySec = m_page.AddSection("Placement Safety");
        m_warnDuplicateIdChk = AddCheckBoxRow(
            safetySec, "Warn when assigning duplicate IDs",
            "Alerts you in item properties if the Action ID or Unique ID is already used elsewhere."
        );
        m_rawLikeSimoneChk = AddCheckBoxRow(
            safetySec, "Prevent toporder conflicts during RAW item placement",
            "Replaces conflicting items sharing the same ground/toporder slot during RAW placement (Simone MapEditor behavior)."
        );
        m_page.Place(safetySec);

        auto* histSec = m_page.AddSection("Selection, Borderize & History Operations");
        m_groupActionsChk = AddCheckBoxRow(
            histSec, "Group consecutive brush strokes into single undo step",
            "Combines continuous strokes from one drag operation into a single Undo/Redo entry."
        );
        m_mergeMoveChk = AddCheckBoxRow(
            histSec, "Use merge move (preserve destination ground and items)",
            "Moves selected tiles onto existing terrain without wiping underlying grounds or unrelated items."
        );
        m_mergePasteChk = AddCheckBoxRow(
            histSec, "Use merge paste (preserve destination ground and items)",
            "Pastes copied tiles onto existing terrain without replacing the destination grounds or non-conflicting items."
        );
        m_borderizeDragChk = AddCheckBoxRow(
            histSec, "Borderize tiles automatically when dragging selections (with Automagic)",
            "Automatically updates ground/wall borders around dragged selections while Automagic is enabled."
        );
        m_borderizePasteChk = AddCheckBoxRow(
            histSec, "Borderize tiles automatically when pasting selections (with Automagic)",
            "Automatically updates ground/wall borders around pasted selections while Automagic is enabled."
        );
        m_borderizeDragThreshSpin = MakeSpin(histSec->Host(), 0, 1000000);
        histSec->AddFormRow(
            "Drag Borderize Limit:", m_borderizeDragThreshSpin, false,
            "Maximum selection size (in tiles) for automatic border recalculation during drag-move operations."
        );
        m_page.Place(histSec);

        m_page.Finish();
    }

    wxWindow* EditorPreferencesTab::Page() const noexcept
    {
        return m_page.Window();
    }

    void EditorPreferencesTab::Populate(const PreferenceDraft& draft)
    {
        m_autoAssignDoorIdChk->SetValue(draft.autoAssignDoorId);
        m_eraserLeaveUniqueChk->SetValue(draft.eraserLeaveUnique);
        m_doodadEraseLikeChk->SetValue(draft.doodadBrushEraseLike);
        m_houseRemoveItemsChk->SetValue(draft.houseBrushRemoveItems);
        m_autoCreateSpawnChk->SetValue(draft.autoCreateSpawn);
        m_warnDuplicateIdChk->SetValue(draft.warnDuplicateId);
        m_rawLikeSimoneChk->SetValue(draft.rawLikeSimone);
        m_groupActionsChk->SetValue(draft.groupActions);
        m_mergeMoveChk->SetValue(draft.mergeMove);
        m_mergePasteChk->SetValue(draft.mergePaste);
        m_borderizeDragChk->SetValue(draft.borderizeDrag);
        m_borderizePasteChk->SetValue(draft.borderizePaste);
        m_borderizeDragThreshSpin->SetValue(draft.borderizeDragThreshold);
    }

    void EditorPreferencesTab::ReadInto(PreferenceDraft& draft) const
    {
        draft.autoAssignDoorId = m_autoAssignDoorIdChk->GetValue();
        draft.eraserLeaveUnique = m_eraserLeaveUniqueChk->GetValue();
        draft.doodadBrushEraseLike = m_doodadEraseLikeChk->GetValue();
        draft.houseBrushRemoveItems = m_houseRemoveItemsChk->GetValue();
        draft.autoCreateSpawn = m_autoCreateSpawnChk->GetValue();
        draft.warnDuplicateId = m_warnDuplicateIdChk->GetValue();
        draft.rawLikeSimone = m_rawLikeSimoneChk->GetValue();
        draft.groupActions = m_groupActionsChk->GetValue();
        draft.mergeMove = m_mergeMoveChk->GetValue();
        draft.mergePaste = m_mergePasteChk->GetValue();
        draft.borderizeDrag = m_borderizeDragChk->GetValue();
        draft.borderizePaste = m_borderizePasteChk->GetValue();
        draft.borderizeDragThreshold = m_borderizeDragThreshSpin->GetValue();
    }

    void EditorPreferencesTab::RefreshTheme()
    {
        m_page.RefreshTheme();
    }

} // namespace rme::ui::dialogs
