#include <wx/toplevel.h>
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

#include <format>
#include <sstream>
#include <time.h>
#include <thread>
#include <chrono>
#include <wx/wfstream.h>
#include <spdlog/spdlog.h>
#include <wx/timer.h>

#include "ui/gui.h"
#include "editor/editor.h"
#include "editor/action_queue.h"
#include "brushes/brush.h"
#include "game/sprites.h"
#include "map/map.h"
#include "map/tile.h"
#include "game/item.h"
#include "palette/palette_window.h"
#include "rendering/ui/screenshot_controller.h"
#include "rendering/utilities/tile_describer.h"
#include "rendering/core/coordinate_mapper.h"
#include "rendering/drawers/overlays/lasso_tile_outline_drawer.h"
#include "rendering/ui/map_display.h"
#include "util/image_manager.h"
#include <wx/textctrl.h>
#include "rendering/ui/map_status_updater.h"
#include "rendering/map_drawer.h"
#include "rendering/core/text_renderer.h"
#include <glad/glad.h>
#include <nanovg.h>
#include <nanovg_gl.h>
#include "app/application.h"
#include "live/live_server.h"
#include "live/live_client.h"
#include "ui/browse_tile_window.h"
#include "ui/dialog_helper.h"
#include "ui/map_tab.h"
#include "rendering/core/sprite_preloader.h"
#include "util/phase_profiler.h"
#include <chrono>
#include <thread>

#include "ui/map_popup_menu.h"
#include "brushes/brush_utility.h"
#include "rendering/ui/clipboard_handler.h"
#include "rendering/ui/keyboard_handler.h"
#include "rendering/ui/brush_selector.h"
#include "rendering/ui/popup_action_handler.h"
#include "rendering/ui/zoom_controller.h"
#include "rendering/ui/navigation_controller.h"
#include "rendering/ui/selection_controller.h"
#include "rendering/ui/drawing_controller.h"
#include "editor/operations/selection_operations.h"
#include "rendering/ui/map_menu_handler.h"
#include "ui/managers/gl_context_manager.h"

#include "brushes/doodad/doodad_brush.h"
#include "brushes/house/house_exit_brush.h"
#include "brushes/house/house_brush.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/spawn/spawn_brush.h"
#include "brushes/creature/creature_brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/waypoint/waypoint_brush.h"
#include "brushes/raw/raw_brush.h"
#include "brushes/carpet/carpet_brush.h"
#include "brushes/table/table_brush.h"
#include "map/tile_distance.h"
#include "rendering/drawers/overlays/ruler_overlay_drawer.h"

#include <array>

MapCanvas::MapCanvas(wxWindow* parent, Editor& editor, int* attriblist) :
	wxGLCanvas(parent, GLContextManager::CanvasAttributes(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxWANTS_CHARS),
	editor(editor),
	floor(GROUND_LAYER),
	zoom(1.0),
	renderer_initialized(false),
	cursor_x(-1),
	cursor_y(-1),
	dragging(false),
	boundbox_selection(false),
	screendragging(false),

	last_cursor_map_x(-1),
	last_cursor_map_y(-1),
	last_cursor_map_z(-1),

	last_click_map_x(-1),
	last_click_map_y(-1),
	last_click_map_z(-1),
	last_click_abs_x(-1),
	last_click_abs_y(-1),
	last_click_x(-1),
	last_click_y(-1),
	last_mmb_click_x(-1),
	last_mmb_click_y(-1) {
	SetExtraStyle(wxWS_EX_PROCESS_IDLE);

	// Enable the phase profiler when RME_PROFILE is set (see util/phase_profiler.h).
	rme::prof::configureFromEnv();

	// Context creation must happen on the main/UI thread
	m_glContext = std::make_unique<wxGLContext>(this, g_gui.GetGLContext(this));
	if (!m_glContext->IsOK()) {
		spdlog::error("MapCanvas: Failed to create wxGLContext");
		m_glContext.reset();
	}

	popup_menu = std::make_unique<MapPopupMenu>(editor);
	drawer = std::make_unique<MapDrawer>(editor);
	selection_controller = std::make_unique<SelectionController>(this, editor);
	drawing_controller = std::make_unique<DrawingController>(this, editor);
	screenshot_controller = std::make_unique<ScreenshotController>(this);
	menu_handler = std::make_unique<MapMenuHandler>(this, editor);
	menu_handler->BindEvents();
	keyCode = WXK_NONE;

	Bind(wxEVT_KEY_DOWN, &MapCanvas::OnKeyDown, this);
	Bind(wxEVT_KEY_UP, &MapCanvas::OnKeyUp, this);

	Bind(wxEVT_MOTION, &MapCanvas::OnMouseMove, this);
	Bind(wxEVT_LEFT_UP, &MapCanvas::OnMouseLeftRelease, this);
	Bind(wxEVT_LEFT_DOWN, &MapCanvas::OnMouseLeftClick, this);
	Bind(wxEVT_LEFT_DCLICK, &MapCanvas::OnMouseLeftDoubleClick, this);
	Bind(wxEVT_MIDDLE_DOWN, &MapCanvas::OnMouseCenterClick, this);
	Bind(wxEVT_MIDDLE_UP, &MapCanvas::OnMouseCenterRelease, this);
	Bind(wxEVT_RIGHT_DOWN, &MapCanvas::OnMouseRightClick, this);
	Bind(wxEVT_RIGHT_UP, &MapCanvas::OnMouseRightRelease, this);
	Bind(wxEVT_MOUSEWHEEL, &MapCanvas::OnWheel, this);
	Bind(wxEVT_ENTER_WINDOW, &MapCanvas::OnGainMouse, this);
	Bind(wxEVT_LEAVE_WINDOW, &MapCanvas::OnLoseMouse, this);
	Bind(wxEVT_KILL_FOCUS, &MapCanvas::OnKillFocus, this);
	Bind(wxEVT_MOUSE_CAPTURE_LOST, &MapCanvas::OnMouseCaptureLost, this);
	Bind(wxEVT_SIZE, &MapCanvas::OnSize, this);

	Bind(wxEVT_PAINT, &MapCanvas::OnPaint, this);
	Bind(wxEVT_ERASE_BACKGROUND, &MapCanvas::OnEraseBackground, this);
	Bind(wxEVT_IDLE, &MapCanvas::OnIdle, this);
	Bind(wxEVT_DPI_CHANGED, [this](wxDPIChangedEvent& event) {
		// Screen-space lasso points and the cached tile preview become stale on a DPI change.
		CancelLasso();
		Refresh(false);
		event.Skip();
	});
}

MapCanvas::~MapCanvas() {
	bool context_ok = false;
	if (m_glContext) {
		context_ok = g_gl_context.EnsureContextCurrent(*m_glContext, this);
	} else if (auto context = g_gui.GetGLContext(this)) {
		context_ok = g_gl_context.EnsureContextCurrent(*context, this);
	}

	if (!context_ok) {
		spdlog::warn("MapCanvas: Destroying canvas without a current OpenGL context. Cleanup might fail or assert.");
	}

	drawer.reset();
	m_nvg.reset();

	g_gl_context.UnregisterCanvas(this);
}

bool MapCanvas::IsAnimationEnabled() const {
	return g_settings.getBoolean(Config::SHOW_PREVIEW);
}

void MapCanvas::QueueNativeRefresh(bool immediate) {
	wxGLCanvas::Refresh();
	if (immediate) {
		wxGLCanvas::Update();
	} else {
		wxWakeUpIdle();
	}
}

void MapCanvas::RequestLocalRefresh(bool immediate) {
	QueueNativeRefresh(immediate);
}

void MapCanvas::RequestSharedMapRefresh(bool immediate) {
	g_gui.RefreshView(immediate);
}

void MapCanvas::SetHoverPreviewActive(bool active) {
	if (hover_preview_active_ == active) {
		return;
	}

	hover_preview_active_ = active;
	RequestLocalRefresh();
}

void MapCanvas::SetZoom(double value) {
	ZoomController::SetZoom(this, value);
}

void MapCanvas::GetViewBox(int* view_scroll_x, int* view_scroll_y, int* screensize_x, int* screensize_y) const {
	if (auto mw = GetMapWindow()) {
		mw->GetViewSize(screensize_x, screensize_y);
		mw->GetViewStart(view_scroll_x, view_scroll_y);
	} else {
		if (screensize_x) *screensize_x = GetSize().x;
		if (screensize_y) *screensize_y = GetSize().y;
		if (view_scroll_x) *view_scroll_x = 0;
		if (view_scroll_y) *view_scroll_y = 0;
	}
}

MapWindow* MapCanvas::GetMapWindow() const {
	return wxDynamicCast(GetParent(), MapWindow);
}

BaseMap* MapCanvas::GetSecondaryMap() const {
	if (auto* map_tab = dynamic_cast<MapTab*>(GetMapWindow())) {
		if (auto* session = map_tab->GetSession()) {
			return session->secondary_map;
		}
	}
	return nullptr;
}

void MapCanvas::EnsureNanoVG() {
	if (!m_nvg) {
		if (!gladLoadGL()) {
			spdlog::error("MapCanvas: Failed to initialize GLAD");
		}
		m_nvg.reset(nvgCreateGL3(NVG_ANTIALIAS));
		if (m_nvg) {
			TextRenderer::LoadFont(m_nvg.get());
		} else {
			spdlog::error("MapCanvas: Failed to initialize NanoVG");
		}
	}
}

void MapCanvas::DrawOverlays(NVGcontext* vg, const DrawingOptions& options) {
	const LassoGesture* lasso = selection_controller && selection_controller->GetLasso().IsActive() ? &selection_controller->GetLasso() : nullptr;
	const std::optional<RulerGesture::Measurement> ruler_measurement = options.ingame ? std::nullopt : ruler.Current();
	if (!vg || (drawer && !drawer->hasOverlays() && !lasso && !ruler_measurement)) {
		return;
	}

	// Sanitize state before handover to NanoVG
	glUseProgram(0);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	TextRenderer::BeginFrame(vg, GetSize().x, GetSize().y, GetContentScaleFactor());

	if (options.show_creatures) {
		drawer->DrawCreatureNames(vg);
	}
	if (options.show_tooltips || options.show_houses || options.show_waypoints || options.show_towns || options.show_zones) {
		drawer->DrawTooltips(vg);
	}
	if (options.show_hooks) {
		drawer->DrawHookIndicators(vg);
	}
	if (options.highlight_locked_doors) {
		drawer->DrawDoorIndicators(vg);
	}
	drawer->DrawUIOverlays(vg);
	// When the tile outline is visible it IS the preview (same visual as box selection):
	// dashed white lines + white shade. The freehand path overlay is suppressed.
	const bool lasso_outline_visible = selection_controller && selection_controller->HasLassoOutline() && !options.ingame;
	if (lasso_outline_visible) {
		MainMapViewport vp;
		GetViewBox(&vp.view_scroll_x, &vp.view_scroll_y, &vp.pixel_width, &vp.pixel_height);
		vp.zoom = GetZoom();
		vp.floor = GetFloor();
		vp.scale_factor = GetContentScaleFactor();
		const LassoTileOutlineDrawer tile_outline_drawer;
		tile_outline_drawer.draw(vg, selection_controller->GetLassoOutlineSegments(), vp.floor, vp);
	} else if (lasso) {
		// Click-vertex handles and rubber band before the polygon closes (no outline yet).
		const LassoOverlayStyle style {
			.line_width = static_cast<float>(FromDIP(2)),
			.handle_radius = static_cast<float>(FromDIP(3)),
		};
		drawer->DrawLassoOverlay(vg, lasso->Points(), lasso->HandleVertices(), lasso->Cursor(), style);
	}

	if (ruler_measurement) {
		MainMapViewport vp;
		GetViewBox(&vp.view_scroll_x, &vp.view_scroll_y, &vp.pixel_width, &vp.pixel_height);
		vp.zoom = GetZoom();
		vp.floor = GetFloor();
		vp.scale_factor = GetContentScaleFactor();
		const double scale = vp.zoom * vp.scale_factor;
		const float tile_size = static_cast<float>(TILE_SIZE / scale);
		// Each end is drawn where the renderer shows its floor: above ground the fixed offset
		// toward floor 7, underground relative to the viewed floor (see ChunkCacheManager).
		const auto to_screen = [&vp, scale, tile_size](const Position& position) {
			const int floor_offset =
				position.z <= GROUND_LAYER ? (GROUND_LAYER - position.z) * TILE_SIZE : TILE_SIZE * (vp.floor - position.z);
			const double raw_x = static_cast<double>(position.x) * TILE_SIZE - floor_offset - vp.view_scroll_x;
			const double raw_y = static_cast<double>(position.y) * TILE_SIZE - floor_offset - vp.view_scroll_y;
			return RulerScreenTile { static_cast<float>(raw_x / scale), static_cast<float>(raw_y / scale), tile_size };
		};
		std::array<char, 96> label {};
		const RulerOverlayDrawer ruler_drawer;
		ruler_drawer.draw(
			vg,
			to_screen(ruler_measurement->from),
			to_screen(ruler_measurement->to),
			FormatRulerLabel(MeasureTiles(ruler_measurement->from, ruler_measurement->to), label),
			static_cast<float>(GetSize().x),
			static_cast<float>(GetSize().y),
			RulerOverlayStyle {
				.line_width = static_cast<float>(FromDIP(2)),
				.font_size = static_cast<float>(FromDIP(13)),
				.padding = static_cast<float>(FromDIP(4)),
				.corner_radius = static_cast<float>(FromDIP(3)),
				.label_gap = static_cast<float>(FromDIP(6)),
			}
		);
	}

	TextRenderer::EndFrame(vg);

	// Sanitize state after NanoVG to avoid polluting the next frame or other tabs
	glUseProgram(0);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	glBindBuffer(GL_UNIFORM_BUFFER, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBlendEquation(GL_FUNC_ADD);
	glEnable(GL_MULTISAMPLE);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}


void MapCanvas::OnPaint(wxPaintEvent& event) {
	rme::prof::Scope frame_scope(rme::prof::Phase::Frame);
	wxPaintDC dc(this); // validates the paint event
	if (m_glContext) {
		g_gl_context.EnsureContextCurrent(*m_glContext, this);
		g_gl_context.SetFallbackCanvas(this);
		g_gl_context.ApplyVSyncIfNeeded(*this);
	}

	EnsureNanoVG();

	if (g_gui.IsRenderingEnabled()) {
		// Advance graphics clock and drain the preloader queue before rendering
		g_gui.gfx.updateTime();

		DrawingOptions& options = drawer->getOptions();
		if (screenshot_controller->IsCapturing()) {
			options.SetIngame();
		} else {
			options.UpdateIfNeeded();
		}

		options.dragging = selection_controller->IsDragging();
		options.boundbox_selection = selection_controller->IsBoundboxSelection();
		options.is_drawing_mode = g_gui.IsDrawingMode();
		options.is_drawing = drawing_controller->IsDrawing();

		ViewportParameters vp;
		MouseToMap(&vp.mouse_map_x, &vp.mouse_map_y);
		GetViewBox(&vp.view_scroll_x, &vp.view_scroll_y, &vp.screensize_x, &vp.screensize_y);
		vp.zoom = static_cast<float>(GetZoom());
		vp.floor = GetFloor();
		GetScreenCenter(&vp.camera_pos.x, &vp.camera_pos.y);
		vp.camera_pos.z = vp.floor;
		vp.light_origin = GetLightVisibilityOrigin();
		vp.content_scale_factor = static_cast<float>(GetContentScaleFactor());

		InteractionRenderState interaction;
		if (options.boundbox_selection) {
			interaction.selection_bounds = MapBounds {
				.x1 = std::min(last_click_map_x, last_cursor_map_x),
				.y1 = std::min(last_click_map_y, last_cursor_map_y),
				.x2 = std::max(last_click_map_x, last_cursor_map_x),
				.y2 = std::max(last_click_map_y, last_cursor_map_y)
			};
		}
		if (selection_controller) {
			selection_controller->ValidateLassoPreviewView();
			interaction.drag_start_position = selection_controller->GetDragStartPosition();
		}
		if (drawing_controller) {
			interaction.brush_drag_state.is_dragging_draw = drawing_controller->IsDraggingDraw();
		}
		interaction.brush_drag_state.last_click_map_x = last_click_map_x;
		interaction.brush_drag_state.last_click_map_y = last_click_map_y;
		interaction.secondary_map = GetSecondaryMap();
		interaction.is_pasting = isPasting();
		interaction.current_brush = g_brush_manager.GetCurrentBrush();

		drawer->SetupVars(vp);
		drawer->SetupGL();
		drawer->Draw(interaction);

		if (screenshot_controller->IsCapturing()) {
			drawer->TakeScreenshot(screenshot_controller->GetBuffer());
			options.MarkDirty();
		}

		drawer->Release();

		// Draw UI (Tooltips, Overlays & HUD) using NanoVG
		{
			rme::prof::Scope nvg_scope(rme::prof::Phase::NanoVg);
			DrawOverlays(m_nvg.get(), options);
		}

		drawer->ClearFrameOverlays();
	}

	{
		rme::prof::Scope present_scope(rme::prof::Phase::Present);
		SwapBuffers();
	}

	// Frame rate safety clamp when VSync is disabled in driver settings
	fps_counter.LimitFPS(240);

	// Close the frame scope explicitly so its sample is folded into the profiler window
	// that this frame belongs to; endFrame() runs before the scope's destructor.
	frame_scope.end();
	rme::prof::endFrame();
	fps_counter.Update();
}

void MapCanvas::OnIdle(wxIdleEvent& event) {

	if (IsShownOnScreen() && g_gui.IsRenderingEnabled()) {
		auto* top = wxDynamicCast(wxGetTopLevelParent(this), wxTopLevelWindow);
		const bool is_iconized = top && top->IsIconized();
		if (!is_iconized && IsAnimationEnabled()) {
			if (drawer && (drawer->HasVisibleAnimation() || drawer->HasIncompleteChunks())) {
				QueueNativeRefresh(true);
				event.RequestMore(true);
			}
		}
	}

	if (g_settings.getBoolean(Config::SHOW_FPS_COUNTER) && fps_counter.ConsumeChanged()) {
		MapStatusUpdater::UpdateFPS(fps_counter.GetStatusString());
	}

	event.Skip();
}

void MapCanvas::TakeScreenshot(wxFileName path, wxString format) {
	screenshot_controller->TakeScreenshot(path, format);
}

void MapCanvas::ScreenToMap(int screen_x, int screen_y, int* map_x, int* map_y) {
	ScreenToMap(screen_x, screen_y, floor, map_x, map_y);
}

void MapCanvas::ScreenToMap(int screen_x, int screen_y, int custom_floor, int* map_x, int* map_y) {
	int start_x = 0, start_y = 0;
	if (auto mw = GetMapWindow()) {
		mw->GetViewStart(&start_x, &start_y);
	}

	CoordinateMapper::ScreenToMap(screen_x, screen_y, start_x, start_y, zoom, custom_floor, GetContentScaleFactor(), map_x, map_y);
}

MainMapPixelPosition MapCanvas::ScreenToMapPixel(int screen_x, int screen_y) const {
	int start_x = 0, start_y = 0;
	if (auto mw = GetMapWindow()) {
		mw->GetViewStart(&start_x, &start_y);
	}

	return CoordinateMapper::ScreenToMapPixel(screen_x, screen_y, start_x, start_y, zoom, floor, GetContentScaleFactor());
}
#if 0

*map_y = int(start_y + (screen_y * zoom)) / TILE_SIZE;
}

if (floor <= GROUND_LAYER) {
	*map_x += GROUND_LAYER - floor;
	*map_y += GROUND_LAYER - floor;
} /* else {
	 *map_x += MAP_MAX_LAYER - floor;
	 *map_y += MAP_MAX_LAYER - floor;
 }*/
}

#endif
void MapCanvas::GetScreenCenter(int* map_x, int* map_y) {
	const wxSize logical_size = GetSize();
	ScreenToMap(logical_size.x / 2, logical_size.y / 2, map_x, map_y);
}

Position MapCanvas::GetCursorPosition() const {
	return Position(last_cursor_map_x, last_cursor_map_y, floor);
}

void MapCanvas::SetLightVisibilityOrigin(const Position& pos) {
	light_visibility_origin_override_ = pos;
}

void MapCanvas::ClearLightVisibilityOrigin() {
	light_visibility_origin_override_.reset();
}

std::optional<Position> MapCanvas::GetLightVisibilityOrigin() const {
	return light_visibility_origin_override_;
}

void MapCanvas::UpdatePositionStatus(int x, int y) {
	if (x == -1) {
		x = cursor_x;
	}
	if (y == -1) {
		y = cursor_y;
	}

	int map_x, map_y;
	ScreenToMap(x, y, &map_x, &map_y);

	MapStatusUpdater::Update(editor, map_x, map_y, floor);
}

void MapCanvas::UpdateZoomStatus() {
	ZoomController::UpdateStatus(this);
}

namespace {

wxCursor LoadEditorCursor(std::string_view assetPath, int hotspotX, int hotspotY) {
	wxBitmap bmp = IMAGE_MANAGER.GetBitmap(assetPath);
	if (bmp.IsOk()) {
		wxImage img = bmp.ConvertToImage();
		if (img.IsOk()) {
			img.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, hotspotX);
			img.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, hotspotY);
			return wxCursor(img);
		}
	}
	return wxNullCursor;
}

} // namespace

void MapCanvas::UpdateCursor() {
	if (!g_gui.IsDrawingMode()) {
		SetCursor(wxNullCursor);
		return;
	}

	Brush* brush = g_gui.GetCurrentBrush();
	if (!brush) {
		SetCursor(wxNullCursor);
		return;
	}

	if (brush->getCursor() == BrushCursor::Crosshair) {
		SetCursor(wxCursor(wxCURSOR_CROSS));
		return;
	}

	if (brush->is<EraserBrush>()) {
		static const wxCursor eraserCursor = LoadEditorCursor("cursor/eraser.png", 9, 22);
		SetCursor(eraserCursor.IsOk() ? eraserCursor : wxNullCursor);
		return;
	}

	static const wxCursor penCursor = LoadEditorCursor("cursor/pencil.png", 6, 26);
	SetCursor(penCursor.IsOk() ? penCursor : wxNullCursor);
}

void MapCanvas::SyncCursorHoverState() {
	int mouse_map_x, mouse_map_y;
	MouseToMap(&mouse_map_x, &mouse_map_y);

	const bool map_update = last_cursor_map_x != mouse_map_x || last_cursor_map_y != mouse_map_y || last_cursor_map_z != floor;
	last_cursor_map_x = mouse_map_x;
	last_cursor_map_y = mouse_map_y;
	last_cursor_map_z = floor;

	UpdateCursor();
	g_gui.UpdateAutoborderPreview(Position(mouse_map_x, mouse_map_y, floor));
	UpdatePositionStatus(cursor_x, cursor_y);
	UpdateZoomStatus();

	if (map_update) {
		RequestLocalRefresh();
	}
}

LassoScreenPoint MapCanvas::ToLassoPoint(const wxMouseEvent& event) const {
	const wxSize client = GetClientSize();
	return LassoScreenPoint {
		.x = std::clamp(event.GetX(), 0, std::max(client.x - 1, 0)),
		.y = std::clamp(event.GetY(), 0, std::max(client.y - 1, 0)),
	};
}

void MapCanvas::CancelLasso() {
	if (selection_controller) {
		selection_controller->CancelLasso();
	}
}

void MapCanvas::OnKillFocus(wxFocusEvent& event) {
	// Without focus the Alt key-up never reaches the canvas, so the lasso can only be discarded.
	// Same for the Tab key-up that disarms the magic wand.
	CancelLasso();
	SetWandHeld(false);
	// The release of a ruler drag never arrives without focus; keep what was measured so far.
	EndRulerDrag();
	// Nor does the release that would clear the swallow flag.
	swallow_action_release = false;
	event.Skip();
}

void MapCanvas::ToggleRuler() {
	if (ruler.IsEnabled()) {
		TurnRulerOff();
		return;
	}
	// The ruler takes over the action button: drop any half-done lasso, selection or brush drag
	// first, or its release would never arrive and the next plain mouse move would continue it.
	CancelLasso();
	if (selection_controller) {
		selection_controller->Reset();
	}
	if (drawing_controller) {
		drawing_controller->Reset();
	}
	// The ruler takes the stroke's release, which would have cleared the Alt replacement brush.
	editor.replace_brush = nullptr;
	if (HasCapture()) {
		ReleaseMouse();
	}
	ruler.SetEnabled(true);
	g_gui.SetStatusText("Ruler on: drag on the map to measure. Esc or Ctrl+R turns it off.");
	g_gui.UpdateMenubar();
	RequestLocalRefresh();
}

bool MapCanvas::CancelRuler() {
	if (!ruler.IsEnabled()) {
		return false;
	}
	TurnRulerOff();
	return true;
}

void MapCanvas::TurnRulerOff() {
	swallow_action_release = ruler.IsMeasuring();
	ruler.SetEnabled(false);
	if (HasCapture()) {
		ReleaseMouse();
	}
	g_gui.SetStatusText("Ruler off.");
	g_gui.UpdateMenubar();
	RequestLocalRefresh();
}

void MapCanvas::EndRulerDrag() {
	ruler.OnFocusLost();
	if (HasCapture()) {
		ReleaseMouse();
	}
}

void MapCanvas::ReportRulerMeasurement() {
	if (const auto measurement = ruler.Current()) {
		std::array<char, 96> label {};
		g_gui.SetStatusText(wxstr(FormatRulerLabel(MeasureTiles(measurement->from, measurement->to), label)));
	}
}

void MapCanvas::OnMouseCaptureLost(wxMouseCaptureLostEvent& event) {
	CancelLasso();
	ruler.OnFocusLost();
	swallow_action_release = false;
}

void MapCanvas::OnSize(wxSizeEvent& event) {
	// The lasso is stored in screen space; a resize would map it to other tiles.
	CancelLasso();
	event.Skip();
}

void MapCanvas::OnMouseMove(wxMouseEvent& event) {
	// The swallowed release happened outside the canvas: the next press is a new one.
	if (swallow_action_release && !event.LeftIsDown()) {
		swallow_action_release = false;
	}
	if (selection_controller && selection_controller->HandleLassoMotion(ToLassoPoint(event), ToLassoModifiers(event), event.LeftIsDown())) {
		// Navigation is frozen while the lasso is active.
		cursor_x = event.GetX();
		cursor_y = event.GetY();
		return;
	}

	NavigationController::HandleMouseDrag(this, event);

	cursor_x = event.GetX();
	cursor_y = event.GetY();

	int mouse_map_x, mouse_map_y;
	MouseToMap(&mouse_map_x, &mouse_map_y);

	bool map_update = false;
	if (last_cursor_map_x != mouse_map_x || last_cursor_map_y != mouse_map_y || last_cursor_map_z != floor) {
		map_update = true;
	}
	last_cursor_map_x = mouse_map_x;
	last_cursor_map_y = mouse_map_y;
	last_cursor_map_z = floor;

	if (screendragging) {
		return;
	}

	if (map_update) {
		g_gui.UpdateAutoborderPreview(Position(mouse_map_x, mouse_map_y, floor));
		UpdatePositionStatus(cursor_x, cursor_y);
		UpdateZoomStatus();
		RequestLocalRefresh();
	}

	if (ruler.IsEnabled()) {
		// The ruler owns the action button: no selection or brush drag may run. A drag whose
		// release was swallowed elsewhere (a popup menu, another window) ends at the next move.
		if (ruler.IsMeasuring() && !event.LeftIsDown()) {
			EndRulerDrag();
		} else if (ruler.OnMotion(Position(mouse_map_x, mouse_map_y, floor))) {
			ReportRulerMeasurement();
			RequestLocalRefresh();
		}
		return;
	}

	if (IsWandHeld()) {
		// The left button is owned by the wand press, so no selection or brush drag may run.
		return;
	}

	if (g_gui.IsSelectionMode()) {
		selection_controller->HandleDrag(Position(mouse_map_x, mouse_map_y, floor), event.ShiftDown(), event.ControlDown(), event.AltDown());
	} else { // Drawing mode
		drawing_controller->HandleDrag(Position(mouse_map_x, mouse_map_y, floor), event.ShiftDown(), event.ControlDown(), event.AltDown());
	}
}

void MapCanvas::OnMouseLeftRelease(wxMouseEvent& event) {
	OnMouseActionRelease(event);
}

void MapCanvas::OnMouseLeftClick(wxMouseEvent& event) {
	OnMouseActionClick(event);
}

void MapCanvas::OnMouseLeftDoubleClick(wxMouseEvent& event) {
	// A quick second click arrives as a double click; for the lasso it is just another vertex.
	// Focus the canvas like a single click does, so the Alt key-up reaches it.
	SetFocus();
	if (ruler.IsEnabled()) {
		// A quick second press starts a new measurement instead of opening properties.
		const MainMapPixelPosition click = ScreenToMapPixel(event.GetX(), event.GetY());
		ruler.OnButtonDown(Position(click.map_x, click.map_y, floor));
		if (!HasCapture()) {
			CaptureMouse();
		}
		ReportRulerMeasurement();
		RequestLocalRefresh();
		return;
	}
	if (selection_controller && selection_controller->HandleLassoButtonDown(LassoButton::Left, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}
	const bool wand_double_click = IsWandHeld() && (!g_gui.IsSelectionMode() || (!event.ShiftDown() && !event.AltDown()));
	if (!g_gui.IsSelectionMode() && !wand_double_click) {
		return;
	}
	const MainMapPixelPosition click = ScreenToMapPixel(event.GetX(), event.GetY());
	if (selection_controller) {
		selection_controller->HandleDoubleClick(
			Position(click.map_x, click.map_y, floor),
			event.ShiftDown(),
			event.AltDown()
		);
	}
}

void MapCanvas::OnMouseCenterClick(wxMouseEvent& event) {
	if (selection_controller && selection_controller->HandleLassoButtonDown(LassoButton::Middle, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}
	if (g_settings.getInteger(Config::SWITCH_MOUSEBUTTONS)) {
		OnMousePropertiesClick(event);
	} else {
		OnMouseCameraClick(event);
	}
}

void MapCanvas::OnMouseCenterRelease(wxMouseEvent& event) {
	if (selection_controller && selection_controller->HandleLassoButtonUp(LassoButton::Middle, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}
	if (g_settings.getInteger(Config::SWITCH_MOUSEBUTTONS)) {
		OnMousePropertiesRelease(event);
	} else {
		OnMouseCameraRelease(event);
	}
}

void MapCanvas::OnMouseRightClick(wxMouseEvent& event) {
	// Right click cancels an active lasso; its release is swallowed so no popup menu opens.
	if (selection_controller && selection_controller->HandleLassoButtonDown(LassoButton::Right, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}
	if (g_settings.getInteger(Config::SWITCH_MOUSEBUTTONS)) {
		OnMouseCameraClick(event);
	} else {
		OnMousePropertiesClick(event);
	}
}

void MapCanvas::OnMouseRightRelease(wxMouseEvent& event) {
	if (selection_controller && selection_controller->HandleLassoButtonUp(LassoButton::Right, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}
	if (g_settings.getInteger(Config::SWITCH_MOUSEBUTTONS)) {
		OnMouseCameraRelease(event);
	} else {
		OnMousePropertiesRelease(event);
	}
}

void MapCanvas::OnMouseActionClick(wxMouseEvent& event) {
	// A new press means the cancelled one was already released somewhere else.
	swallow_action_release = false;
	SetFocus();
	if (auto* map_window = GetMapWindow()) {
		map_window->ResumeMinimapTrackingToCurrentView();
	}

	if (ruler.IsEnabled()) {
		// The ruler owns the action button in every mode: it measures, never selects or draws.
		const MainMapPixelPosition press = ScreenToMapPixel(event.GetX(), event.GetY());
		ruler.OnButtonDown(Position(press.map_x, press.map_y, floor));
		// Keep receiving the drag and its release even when the cursor passes over a tooltip,
		// a panel or another window.
		if (!HasCapture()) {
			CaptureMouse();
		}
		ReportRulerMeasurement();
		RequestLocalRefresh();
		return;
	}

	// Alt+Left (without Ctrl) starts the lasso; Ctrl+Alt+Left below stays smart pick.
	if (selection_controller && selection_controller->HandleLassoButtonDown(LassoButton::Left, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}

	const MainMapPixelPosition click = ScreenToMapPixel(event.GetX(), event.GetY());
	const int mouse_map_x = click.map_x;
	const int mouse_map_y = click.map_y;

	if (event.ControlDown() && event.AltDown()) {
		Tile* tile = editor.map.getTile(mouse_map_x, mouse_map_y, floor);
		BrushSelector::SelectSmartBrush(editor, tile);
	} else if (IsWandHeld() && (!g_gui.IsSelectionMode() || (!event.ShiftDown() && !event.AltDown()))) {
		// Held Tab owns the click in every mode: in selection mode Shift keeps the rectangle and
		// Alt keeps the lasso, in drawing mode the wand never lets a brush paint.
		if (selection_controller) {
			selection_controller->HandleWandClick(
				Position(mouse_map_x, mouse_map_y, floor),
				SelectionPixelOffset { .x = click.pixel_x, .y = click.pixel_y },
				event.ControlDown()
			);
		}
	} else if (g_gui.IsSelectionMode()) {
		if (selection_controller) {
			selection_controller->HandleClick(Position(mouse_map_x, mouse_map_y, floor), SelectionPixelOffset { .x = click.pixel_x, .y = click.pixel_y }, event.ShiftDown(), event.ControlDown(), event.AltDown());
		}
	} else if (g_gui.GetCurrentBrush()) { // Drawing mode
		if (drawing_controller) {
			drawing_controller->HandleClick(Position(mouse_map_x, mouse_map_y, floor), event.ShiftDown(), event.ControlDown(), event.AltDown());
		}
	}
	last_click_x = int(event.GetX() * zoom);
	last_click_y = int(event.GetY() * zoom);

	int start_x, start_y;
	if (auto mw = GetMapWindow()) {
		mw->GetViewStart(&start_x, &start_y);
	} else {
		start_x = 0; start_y = 0;
	}
	last_click_abs_x = last_click_x + start_x;
	last_click_abs_y = last_click_y + start_y;

	last_click_map_x = mouse_map_x;
	last_click_map_y = mouse_map_y;
	last_click_map_z = floor;
	SetLightVisibilityOrigin(Position(mouse_map_x, mouse_map_y, floor));
	RequestSharedMapRefresh();
	g_gui.UpdateMinimap();
}

void MapCanvas::OnMouseActionRelease(wxMouseEvent& event) {
	if (swallow_action_release) {
		swallow_action_release = false;
		return;
	}
	if (ruler.IsEnabled()) {
		const MainMapPixelPosition release = ScreenToMapPixel(event.GetX(), event.GetY());
		if (HasCapture()) {
			ReleaseMouse();
		}
		if (ruler.OnButtonUp(Position(release.map_x, release.map_y, floor))) {
			ReportRulerMeasurement();
			RequestLocalRefresh();
			return;
		}
	}
	if (selection_controller && selection_controller->HandleLassoButtonUp(LassoButton::Left, ToLassoPoint(event), ToLassoModifiers(event))) {
		return;
	}
	if (selection_controller && selection_controller->ConsumeWandRelease()) {
		RequestSharedMapRefresh();
		g_gui.UpdateMinimap();
		return;
	}

	int mouse_map_x, mouse_map_y;
	ScreenToMap(event.GetX(), event.GetY(), &mouse_map_x, &mouse_map_y);

	int move_x = last_click_map_x - mouse_map_x;
	int move_y = last_click_map_y - mouse_map_y;
	int move_z = last_click_map_z - floor;

	if (g_gui.IsSelectionMode()) {
		if (selection_controller) {
			selection_controller->HandleRelease(Position(mouse_map_x, mouse_map_y, floor), event.ShiftDown(), event.ControlDown(), event.AltDown());
		}
	} else if (g_gui.GetCurrentBrush()) { // Drawing mode
		if (drawing_controller) {
			drawing_controller->HandleRelease(Position(mouse_map_x, mouse_map_y, floor), event.ShiftDown(), event.ControlDown(), event.AltDown());
		}
	}
	RequestSharedMapRefresh();
	g_gui.UpdateMinimap();
}

void MapCanvas::OnMouseCameraClick(wxMouseEvent& event) {
	SetFocus();
	if (auto* map_window = GetMapWindow()) {
		map_window->ResumeMinimapTrackingToCurrentView();
	}

	last_mmb_click_x = event.GetX();
	last_mmb_click_y = event.GetY();
	if (event.ControlDown()) {
		ZoomController::ApplyRelativeZoom(this, 1.0 - zoom);
	} else {
		NavigationController::HandleCameraClick(this, event);
	}
}

void MapCanvas::OnMouseCameraRelease(wxMouseEvent& event) {
	NavigationController::HandleCameraRelease(this, event);
}

void MapCanvas::OnMousePropertiesClick(wxMouseEvent& event) {
	SetFocus();
	if (auto* map_window = GetMapWindow()) {
		map_window->ResumeMinimapTrackingToCurrentView();
	}

	const MainMapPixelPosition click = ScreenToMapPixel(event.GetX(), event.GetY());
	const int mouse_map_x = click.map_x;
	const int mouse_map_y = click.map_y;

	if (g_gui.IsDrawingMode()) {
		g_gui.SetSelectionMode();
	}

	last_click_x = int(event.GetX() * zoom);
	last_click_y = int(event.GetY() * zoom);

	int start_x = 0, start_y = 0;
	if (auto mw = GetMapWindow()) {
		mw->GetViewStart(&start_x, &start_y);
	}
	last_click_abs_x = last_click_x + start_x;
	last_click_abs_y = last_click_y + start_y;

	last_click_map_x = mouse_map_x;
	last_click_map_y = mouse_map_y;
	last_click_map_z = floor;

	selection_controller->HandlePropertiesClick(Position(mouse_map_x, mouse_map_y, floor), SelectionPixelOffset { .x = click.pixel_x, .y = click.pixel_y }, event.ShiftDown(), event.ControlDown(), event.AltDown());
	RequestLocalRefresh();
}

void MapCanvas::OnMousePropertiesRelease(wxMouseEvent& event) {
	int mouse_map_x, mouse_map_y;
	ScreenToMap(event.GetX(), event.GetY(), &mouse_map_x, &mouse_map_y);

	if (g_gui.IsDrawingMode()) {
		g_gui.SetSelectionMode();
	}

	selection_controller->HandlePropertiesRelease(Position(mouse_map_x, mouse_map_y, floor), event.ShiftDown(), event.ControlDown(), event.AltDown());

	popup_menu->Update();

	// Modal popup menus enter a nested Win32 message loop (TrackPopupMenuEx) where wxWidgets
	// suppresses wxEVT_IDLE. A scoped timer pumps frame refreshes while the menu is open.
	wxTimer menu_timer;
	if (IsAnimationEnabled() && drawer && (drawer->HasVisibleAnimation() || drawer->HasIncompleteChunks())) {
		menu_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
			if (IsShownOnScreen() && g_gui.IsRenderingEnabled()) {
				QueueNativeRefresh(true);
			}
		});
		menu_timer.Start(16);
	}

	PopupMenu(popup_menu.get());
	menu_timer.Stop();

	editor.actionQueue->resetTimer();
	dragging = false;
	boundbox_selection = false;

	last_cursor_map_x = mouse_map_x;
	last_cursor_map_y = mouse_map_y;
	last_cursor_map_z = floor;

	RequestLocalRefresh();
}

void MapCanvas::OnWheel(wxMouseEvent& event) {
	if (selection_controller && selection_controller->GetLasso().IsActive()) {
		// Navigation is frozen while the lasso is active: its points are in screen space.
		return;
	}
	if (event.ControlDown()) {
		NavigationController::HandleWheel(this, event);
	} else if (event.AltDown()) {
		drawing_controller->HandleWheel(event.GetWheelRotation(), event.AltDown(), event.ControlDown());
	} else {
		ZoomController::OnWheel(this, event);
	}

	RequestLocalRefresh();
}

void MapCanvas::OnLoseMouse(wxMouseEvent& event) {
	RequestLocalRefresh();
}

void MapCanvas::OnGainMouse(wxMouseEvent& event) {
	if (!event.LeftIsDown()) {
		dragging = false;
		boundbox_selection = false;
		drawing_controller->Reset();
	}
	if (!event.MiddleIsDown()) {
		screendragging = false;
	}

	RequestLocalRefresh();
}

void MapCanvas::OnKeyDown(wxKeyEvent& event) {
	KeyboardHandler::OnKeyDown(this, event);
}

void MapCanvas::OnKeyUp(wxKeyEvent& event) {
	KeyboardHandler::OnKeyUp(this, event);
}

void MapCanvas::ChangeFloor(int new_floor) {
	NavigationController::ChangeFloor(this, new_floor);
}

void MapCanvas::EnterDrawingMode() {
	CancelLasso();
	dragging = false;
	boundbox_selection = false;
	EndPasting();
	RequestLocalRefresh();
}

void MapCanvas::EnterSelectionMode() {
	drawing_controller->Reset();
	editor.replace_brush = nullptr;
	RequestLocalRefresh();
}

bool MapCanvas::isPasting() const {
	return g_gui.IsPasting();
}

void MapCanvas::StartPasting() {
	g_gui.StartPasting();
}

void MapCanvas::EndPasting() {
	g_gui.EndPasting();
}

void MapCanvas::Reset() {
	CancelLasso();
	cursor_x = 0;
	cursor_y = 0;

	zoom = 1.0;
	floor = GROUND_LAYER;

	dragging = false;
	boundbox_selection = false;
	screendragging = false;
	drawing_controller->Reset();

	editor.replace_brush = nullptr;

	last_click_map_x = -1;
	last_click_map_y = -1;
	last_click_map_z = -1;

	last_mmb_click_x = -1;
	last_mmb_click_y = -1;
	ClearLightVisibilityOrigin();

	editor.selection.clear();
	editor.actionQueue->clear();
}
