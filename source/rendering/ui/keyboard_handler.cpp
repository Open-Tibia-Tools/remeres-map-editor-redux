//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////
// Remere's Map Editor is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Remere's Map Editor is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "rendering/ui/keyboard_handler.h"
#include "rendering/ui/zoom_controller.h"
#include "rendering/ui/navigation_controller.h"
#include "rendering/ui/selection_controller.h"
#include "rendering/ui/map_display.h"
#include "ui/map_window.h"
#include "ui/gui.h"
#include "editor/hotkey_manager.h"
#include "editor/editor.h"
#include "editor/operations/selection_operations.h"
#include "brushes/brush.h"
#include "brushes/town/town_temple_brush.h"
#include "rendering/ui/popup_action_handler.h"

void KeyboardHandler::OnKeyDown(MapCanvas* canvas, wxKeyEvent& event) {
	// An active lasso consumes every key (Escape cancels, Shift/Ctrl pick the mode).
	if (canvas->selection_controller && canvas->selection_controller->HandleLassoKeyDown(event.GetKeyCode(), ToLassoModifiers(event))) {
		return;
	}

	switch (event.GetKeyCode()) {
		case WXK_NUMPAD_ADD:
		case WXK_PAGEUP:
		case WXK_NUMPAD_SUBTRACT:
		case WXK_PAGEDOWN: {
			HandleFloorChange(canvas, event.GetKeyCode());
			break;
		}
		case WXK_NUMPAD_MULTIPLY:
		case WXK_NUMPAD_DIVIDE: {
			HandleZoomKeys(canvas, event.GetKeyCode());
			break;
		}
		case '[':
		case '+':
		case ']':
		case '-': {
			HandleBrushSizeChange(canvas, event.GetKeyCode());
			break;
		}
		case WXK_NUMPAD_UP:
		case WXK_UP:
		case WXK_NUMPAD_DOWN:
		case WXK_DOWN:
		case WXK_NUMPAD_LEFT:
		case WXK_LEFT:
		case WXK_NUMPAD_RIGHT:
		case WXK_RIGHT: {
			HandleArrowNavigation(canvas, event);
			break;
		}
		case WXK_SPACE: {
			if (event.ControlDown()) {
				g_gui.FillDoodadPreviewBuffer();
				canvas->RequestLocalRefresh();
			} else {
				g_gui.SwitchMode();
			}
			break;
		}
		case WXK_TAB: {
			if (event.GetModifiers() != wxMOD_NONE) {
				event.Skip();
				break;
			}
			// Held modifier: while down, a canvas click runs one magic wand selection.
			canvas->SetWandHeld(true);
			break;
		}
		case WXK_DELETE: {
			canvas->editor.destroySelection();
			canvas->RequestSharedMapRefresh();
			break;
		}
		case 'z':
		case 'Z':
		case 'x':
		case 'X': {
			if (event.ControlDown() || event.AltDown()) {
				event.Skip();
				break;
			}
			HandleRotationOrVariation(canvas, event.GetKeyCode());
			break;
		}
		case 'q':
		case 'Q': {
			g_gui.SelectPreviousBrush();
			break;
		}
		case '0':
		case '1':
		case '2':
		case '3':
		case '4':
		case '5':
		case '6':
		case '7':
		case '8':
		case '9': {
			HandleHotkeys(canvas, event);
			break;
		}
		case 'd':
		case 'D': {
			canvas->keyCode = WXK_CONTROL_D;
			break;
		}
		case WXK_ESCAPE: {
			// An active ruler takes Esc first: it turns off and nothing else is cleared.
			if (canvas->CancelRuler()) {
				break;
			}
			if (g_gui.GetCurrentBrush() && g_gui.GetCurrentBrush()->is<TownTempleBrush>()) {
				auto* temple_brush = g_gui.GetCurrentBrush()->as<TownTempleBrush>();
				if (temple_brush && temple_brush->hasPlacementCallback()) {
					temple_brush->invokeCancelCallback();
				}
				g_gui.SelectPreviousBrush();
				g_gui.SetStatusText("Temple placement cancelled.");
				break;
			}
			// ESC clears the whole selection on every floor: the keyboard twin of right-clicking
			// empty ground, but without needing a click position. An active lasso consumed ESC
			// earlier (it cancels the gesture), and open dialogs never reach the canvas.
			if (canvas->selection_controller) {
				canvas->selection_controller->ClearSelection();
				canvas->RequestSharedMapRefresh();
				break;
			}
			event.Skip();
			break;
		}
		default: {
			event.Skip();
			break;
		}
	}
}

void KeyboardHandler::OnKeyUp(MapCanvas* canvas, wxKeyEvent& event) {
	canvas->keyCode = WXK_NONE;
	if (event.GetKeyCode() == WXK_TAB) {
		canvas->SetWandHeld(false);
	}
	// The Alt key-up finalizes the lasso. Key-up events are never skipped here, so on MSW the
	// WM_SYSKEYUP does not reach DefWindowProc and Alt does not activate the menu bar.
	if (canvas->selection_controller) {
		canvas->selection_controller->HandleLassoKeyUp(event.GetKeyCode(), ToLassoModifiers(event));
	}
}

void KeyboardHandler::HandleFloorChange(MapCanvas* canvas, int keycode) {
	if (keycode == WXK_NUMPAD_ADD || keycode == WXK_PAGEUP) {
		g_gui.ChangeFloor(canvas->floor - 1);
	} else {
		g_gui.ChangeFloor(canvas->floor + 1);
	}
}

void KeyboardHandler::HandleZoomKeys(MapCanvas* canvas, int keycode) {
	double diff = (keycode == WXK_NUMPAD_MULTIPLY) ? -0.3 : 0.3;
	ZoomController::ApplyRelativeZoom(canvas, diff);
}

void KeyboardHandler::HandleArrowNavigation(MapCanvas* canvas, wxKeyEvent& event) {
	NavigationController::HandleArrowKeys(canvas, event);
}

void KeyboardHandler::HandleBrushSizeChange(MapCanvas* canvas, int keycode) {
	if (keycode == '[' || keycode == '+') {
		g_gui.IncreaseBrushSize();
	} else {
		g_gui.DecreaseBrushSize();
	}
	canvas->RequestLocalRefresh();
}

void KeyboardHandler::HandleBrushVariation(MapCanvas* canvas, int keycode) {
	Brush* brush = g_gui.GetCurrentBrush();
	if (!brush || brush->getMaxVariation() <= 0) {
		return;
	}

	int nv = g_gui.GetBrushVariation();
	if (keycode == 'z' || keycode == 'Z') {
		if (brush->is<DoodadBrush>()) {
			nv = std::max(0, nv - 1);
		} else {
			--nv;
		if (nv < 0) {
			nv = brush->getMaxVariation() - 1;
		}
		}
	} else {
		if (brush->is<DoodadBrush>()) {
			++nv;
		} else {
			++nv;
			if (nv >= brush->getMaxVariation()) {
				nv = 0;
			}
		}
	}
	g_gui.SetBrushVariation(nv);
	canvas->RequestLocalRefresh();
}

void KeyboardHandler::HandleRotationOrVariation(MapCanvas* canvas, int keycode) {
	const bool backwards = (keycode == 'z' || keycode == 'Z');
	const bool clockwise = !backwards;

	if (SelectionOperations::rotateSelection(canvas->editor, clockwise)) {
		canvas->RequestLocalRefresh();
		return;
	}

	if (!canvas->editor.selection.empty()) {
		canvas->RequestLocalRefresh();
		return;
	}

	if (g_gui.IsDrawingMode()) {
		Brush* brush = g_gui.GetCurrentBrush();
		if (brush && brush->getMaxVariation() > 0) {
			HandleBrushVariation(canvas, keycode);
			return;
		}
	}

	PopupActionHandler::RotateItemAt(canvas->editor, canvas->GetCursorPosition(), backwards);
	canvas->RequestLocalRefresh();
}

void KeyboardHandler::HandleHotkeys(MapCanvas* canvas, wxKeyEvent& event) {
	int index = event.GetKeyCode() - '0';
	if (event.ControlDown()) {
		Hotkey hk;
		if (g_gui.IsSelectionMode()) {
			int view_start_x, view_start_y;
			static_cast<MapWindow*>(canvas->GetParent())->GetViewStart(&view_start_x, &view_start_y);
			int view_start_map_x = view_start_x / TILE_SIZE, view_start_map_y = view_start_y / TILE_SIZE;

			int view_screensize_x, view_screensize_y;
			static_cast<MapWindow*>(canvas->GetParent())->GetViewSize(&view_screensize_x, &view_screensize_y);

			int map_x = int(view_start_map_x + (view_screensize_x * canvas->zoom) / TILE_SIZE / 2);
			int map_y = int(view_start_map_y + (view_screensize_y * canvas->zoom) / TILE_SIZE / 2);

			hk = Hotkey(Position(map_x, map_y, canvas->floor));
		} else if (g_gui.GetCurrentBrush()) {
			hk = Hotkey(g_gui.GetCurrentBrush());
		} else {
			return;
		}
		g_hotkeys.SetHotkey(index, hk);
	} else {
		Hotkey hk = g_hotkeys.GetHotkey(index);
		if (hk.IsPosition()) {
			g_gui.SetSelectionMode();
			static_cast<MapWindow*>(canvas->GetParent())->SetScreenCenterPosition(hk.GetPosition());

			g_gui.SetStatusText("Used hotkey " + std::to_string(index));
			canvas->RequestLocalRefresh();
		} else if (hk.IsBrush()) {
			g_gui.SetDrawingMode();

			std::string name = hk.GetBrushname();
			Brush* brush = g_brushes.getBrush(name);
			if (brush == nullptr) {
				g_gui.SetStatusText("Brush \"" + wxstr(name) + "\" not found");
				return;
			}

			if (!g_gui.SelectBrush(brush)) {
				g_gui.SetStatusText("Brush \"" + wxstr(name) + "\" is not in any palette");
				return;
			}

			g_gui.SetStatusText("Used hotkey " + std::to_string(index));
			canvas->RequestLocalRefresh();
		} else {
			g_gui.SetStatusText("Unassigned hotkey " + std::to_string(index));
		}
	}
}

