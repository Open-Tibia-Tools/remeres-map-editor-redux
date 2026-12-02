//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ai/ai_ui_control.h"

#include "rendering/core/map_view_math.h"
#include "rendering/ui/map_display.h"
#include "ui/gui.h"
#include "ui/main_frame.h"
#include "ui/main_menubar.h"
#include "ui/map_window.h"

#include <wx/accel.h>
#include <wx/bookctrl.h>
#include <wx/combo.h>
#include <wx/dcmemory.h>
#include <wx/dcscreen.h>
#include <wx/listctrl.h>
#include <wx/modalhook.h>
#include <wx/radiobox.h>
#include <wx/spinbutt.h>
#include <wx/statbox.h>
#include <wx/tglbtn.h>
#include <wx/treectrl.h>
#include <wx/weakref.h>

#include <spdlog/spdlog.h>

#ifdef __WXMSW__
	#include <wx/msw/wrapwin.h>
	#ifndef PW_RENDERFULLCONTENT
		#define PW_RENDERFULLCONTENT 0x00000002
	#endif
#endif

#include <algorithm>
#include <cctype>
#include <climits>
#include <cwctype>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace AiControl {

	namespace {

		using Json = nlohmann::json;

		Response Ok(Json body = Json::object()) {
			body["ok"] = true;
			return { 200, std::move(body) };
		}

		Response Fail(int status, std::string code, std::string message, Json extra = Json::object()) {
			extra["ok"] = false;
			extra["error"] = std::move(code);
			extra["message"] = std::move(message);
			return { status, std::move(extra) };
		}

		std::string Utf8(const wxString& text) {
			return text.ToStdString(wxConvUTF8);
		}

		wxString FromUtf8(const Json& body, const char* key) {
			const auto found = body.find(key);
			return found != body.end() && found->is_string() ? wxString::FromUTF8(found->get<std::string>()) : wxString();
		}

		bool Contains(const wxString& haystack, const wxString& needle) {
			return haystack.Lower().Contains(needle.Lower());
		}

		// A failed wx check opens a blocking "Debug Alert" in builds with wxDEBUG_LEVEL > 0. While a /ui
		// request inspects widgets, failures are logged and returned instead, so one unusual widget can
		// never stall the editor behind a dialog. Queued actions run the editor's own handlers unguarded.
		class AssertCapture {
		public:
			AssertCapture() :
				previous_(wxSetAssertHandler(&AssertCapture::Record)) {
			}
			~AssertCapture() {
				wxSetAssertHandler(previous_);
			}
			AssertCapture(const AssertCapture&) = delete;
			AssertCapture& operator=(const AssertCapture&) = delete;

			static std::vector<std::string>& Failures() {
				static std::vector<std::string> failures;
				return failures;
			}

		private:
			static void Record(const wxString& file, int line, const wxString& func, const wxString& cond, const wxString& msg) {
				std::string text = std::format("{}({}): {} failed in {}(): {}", Utf8(file), line, Utf8(cond), Utf8(func), Utf8(msg));
				spdlog::warn("AI Control API /ui: wx assertion: {}", text);
				if (Failures().size() < 20) {
					Failures().push_back(std::move(text));
				}
			}

			wxAssertHandler_t previous_;
		};

		//=====================================================================
		// Refs: a number per widget, valid while the widget lives

		struct RefRegistry {
			std::unordered_map<int, wxWeakRef<wxWindow>> windows;
			std::unordered_map<const wxWindow*, int> ids;
			int next = 1;
		};

		RefRegistry& Refs() {
			static RefRegistry registry;
			return registry;
		}

		int RefOf(wxWindow* window) {
			RefRegistry& refs = Refs();
			if (const auto found = refs.ids.find(window); found != refs.ids.end()) {
				const auto entry = refs.windows.find(found->second);
				if (entry != refs.windows.end() && entry->second.get() == window) {
					return found->second;
				}
			}
			if (refs.windows.size() > 20000) {
				std::erase_if(refs.windows, [](const auto& entry) { return !entry.second; });
				std::erase_if(refs.ids, [&refs](const auto& entry) { return !refs.windows.contains(entry.second); });
			}
			const int id = refs.next++;
			refs.windows[id] = window;
			refs.ids[window] = id;
			return id;
		}

		wxWindow* ByRef(int id) {
			const auto found = Refs().windows.find(id);
			return found == Refs().windows.end() ? nullptr : found->second.get();
		}

		//=====================================================================
		// What a widget is

		wxAuiManager* Aui() {
			return g_gui.GetAuiManager();
		}

		// The AUI pane that shows this window, if it is a pane's root window.
		wxAuiPaneInfo* PaneOf(wxWindow* window) {
			if (wxAuiManager* aui = Aui()) {
				wxAuiPaneInfo& pane = aui->GetPane(window);
				if (pane.IsOk()) {
					return &pane;
				}
			}
			return nullptr;
		}

		std::string Kind(wxWindow* w) {
			if (dynamic_cast<MapCanvas*>(w)) {
				return "map";
			}
			if (PaneOf(w)) {
				return "panel";
			}
			if (w->IsTopLevel()) {
				return "window";
			}
			if (dynamic_cast<wxCheckBox*>(w)) {
				return "checkbox";
			}
			if (dynamic_cast<wxRadioButton*>(w) || dynamic_cast<wxRadioBox*>(w)) {
				return "radio";
			}
			if (dynamic_cast<wxAnyButton*>(w)) {
				return "button";
			}
			if (auto* text = dynamic_cast<wxTextCtrl*>(w)) {
				return text->IsMultiLine() ? "textarea" : "edit";
			}
			if (dynamic_cast<wxSpinCtrl*>(w) || dynamic_cast<wxSpinCtrlDouble*>(w) || dynamic_cast<wxSpinButton*>(w)) {
				return "spin";
			}
			if (dynamic_cast<wxChoice*>(w) || dynamic_cast<wxComboBox*>(w) || dynamic_cast<wxComboCtrl*>(w)) {
				return "combo";
			}
			if (dynamic_cast<wxBookCtrlBase*>(w)) {
				return "tabs";
			}
			if (auto* list = dynamic_cast<wxListCtrl*>(w)) {
				return list->InReportView() ? "table" : "list";
			}
			if (dynamic_cast<wxGrid*>(w)) {
				return "table";
			}
			if (dynamic_cast<wxListBox*>(w) || dynamic_cast<wxVListBox*>(w)) {
				return "list";
			}
			if (dynamic_cast<wxTreeCtrl*>(w)) {
				return "tree";
			}
			if (dynamic_cast<wxSlider*>(w)) {
				return "slider";
			}
			if (dynamic_cast<wxStaticText*>(w) || dynamic_cast<wxStaticBox*>(w)) {
				return "label";
			}
			return "widget";
		}

		bool Interactive(std::string_view kind) {
			return kind != "label" && kind != "widget" && kind != "panel" && kind != "window";
		}

		wxString TextOf(wxWindow* w) {
			if (wxAuiPaneInfo* pane = PaneOf(w)) {
				if (!pane->caption.empty()) {
					return pane->caption;
				}
				// Toolbars have no caption but a name; a pane added without a name gets 32 random hex digits.
				const bool generated = pane->name.length() == 32 && std::all_of(pane->name.begin(), pane->name.end(), [](wxUniChar c) {
					return c.IsAscii() && std::isxdigit(static_cast<unsigned char>(c.GetValue()));
				});
				return generated ? wxString() : pane->name;
			}
			if (auto* top = dynamic_cast<wxTopLevelWindow*>(w)) {
				return top->GetTitle();
			}
			if (auto* text = dynamic_cast<wxTextCtrl*>(w)) {
				return text->GetValue().Left(500);
			}
			if (auto* combo = dynamic_cast<wxComboBox*>(w)) {
				return combo->GetValue();
			}
			if (auto* choice = dynamic_cast<wxChoice*>(w)) {
				return choice->GetStringSelection();
			}
			if (auto* combo = dynamic_cast<wxComboCtrl*>(w)) {
				return combo->GetValue();
			}
			if (auto* spin = dynamic_cast<wxSpinCtrl*>(w)) {
				return wxString::Format("%d", spin->GetValue());
			}
			if (auto* spin = dynamic_cast<wxSpinCtrlDouble*>(w)) {
				return spin->GetTextValue();
			}
			if (auto* control = dynamic_cast<wxControl*>(w)) {
				return control->GetLabelText().Left(500);
			}
			return {};
		}

		// wx gives every control a default name ("button", "text", ...); only a chosen one helps.
		bool DefaultName(const wxString& name) {
			static const std::unordered_set<std::string> Defaults {
				"frame", "dialog", "panel", "button", "checkbox", "radioButton", "radioBox", "text", "comboBox", "choice",
				"listBox", "staticText", "staticBox", "staticBitmap", "staticLine", "slider", "spinCtrl", "wxSpinCtrl",
				"wxSpinCtrlDouble", "spinButton", "notebook", "listCtrl", "treeCtrl", "toolbar", "scrolledWindow", "GLCanvas",
				"grid", "toggle", "bitmapButton", "hyperlink", "searchCtrl", "wxSearchCtrl", "auinotebook", "AuiNotebook",
				"comboCtrl", "wxVListBox", "VListBox", "statusBar", "wxStatusBar",
			};
			return name.empty() || Defaults.contains(Utf8(name));
		}

		// Internal parts of compound widgets (the edit of a combo box, the canvas of a list) are not listed.
		bool Compound(wxWindow* w) {
			const std::string kind = Kind(w);
			return kind == "spin" || kind == "combo" || kind == "list" || kind == "table" || kind == "tree" || kind == "map" || kind == "edit" || kind == "textarea";
		}

		// Client-area rectangle of a widget relative to its top-level window's client area.
		wxRect RectInWindow(wxWindow* w) {
			wxWindow* top = wxGetTopLevelParent(w);
			const wxPoint origin = top && top != w ? top->ScreenToClient(w->GetScreenPosition()) : wxPoint(0, 0);
			return { origin, w->GetSize() };
		}

		Json RectJson(const wxRect& rect) {
			return Json::array({ rect.x, rect.y, rect.width, rect.height });
		}

		Json ItemList(wxItemContainerImmutable* items) {
			Json list = Json::array();
			for (unsigned int i = 0; i < items->GetCount() && i < static_cast<unsigned int>(UiItemListLimit); ++i) {
				list.push_back(Utf8(items->GetString(i)));
			}
			return list;
		}

		Json Describe(wxWindow* w, bool items) {
			const std::string kind = Kind(w);
			Json out { { "ref", RefOf(w) }, { "kind", kind }, { "class", Utf8(w->GetClassInfo()->GetClassName()) } };
			if (const wxString text = TextOf(w); !text.empty()) {
				out["text"] = Utf8(text);
			}
			if (!DefaultName(w->GetName())) {
				out["name"] = Utf8(w->GetName());
			}
			if (const wxString tip = w->GetToolTipText(); !tip.empty()) {
				out["tip"] = Utf8(tip.Left(300));
			}
			if (!w->IsEnabled()) {
				out["enabled"] = false;
			}
			if (auto* entry = dynamic_cast<wxTextEntry*>(w); entry && !entry->GetHint().empty()) {
				out["placeholder"] = Utf8(entry->GetHint());
			}
			if (auto* check = dynamic_cast<wxCheckBox*>(w)) {
				out["checked"] = check->GetValue();
			} else if (auto* radio = dynamic_cast<wxRadioButton*>(w)) {
				out["checked"] = radio->GetValue();
			} else if (auto* toggle = dynamic_cast<wxToggleButton*>(w)) {
				out["checked"] = toggle->GetValue();
			} else if (auto* bitmap_toggle = dynamic_cast<wxBitmapToggleButton*>(w)) {
				out["checked"] = bitmap_toggle->GetValue();
			}
			if (auto* spin = dynamic_cast<wxSpinCtrl*>(w)) {
				out["value"] = spin->GetValue();
				out["min"] = spin->GetMin();
				out["max"] = spin->GetMax();
			} else if (auto* spin_double = dynamic_cast<wxSpinCtrlDouble*>(w)) {
				out["value"] = spin_double->GetValue();
				out["min"] = spin_double->GetMin();
				out["max"] = spin_double->GetMax();
			} else if (auto* slider = dynamic_cast<wxSlider*>(w)) {
				out["value"] = slider->GetValue();
				out["min"] = slider->GetMin();
				out["max"] = slider->GetMax();
			}
			if (kind == "combo" || dynamic_cast<wxRadioBox*>(w) || dynamic_cast<wxListBox*>(w)) {
				if (auto* listbox = dynamic_cast<wxListBox*>(w); listbox && listbox->HasMultipleSelection()) {
					// GetSelection() asserts on a multiple-selection list box.
					wxArrayInt selections;
					listbox->GetSelections(selections);
					out["selected"] = Json(std::vector<int>(selections.begin(), selections.end()));
					out["count"] = listbox->GetCount();
					if (items) {
						out["items"] = ItemList(listbox);
					}
				} else if (auto* container = dynamic_cast<wxItemContainerImmutable*>(w)) {
					out["index"] = container->GetSelection();
					out["count"] = container->GetCount();
					if (items) {
						out["items"] = ItemList(container);
					}
				}
			}
			if (auto* book = dynamic_cast<wxBookCtrlBase*>(w)) {
				out["index"] = book->GetSelection();
				Json pages = Json::array();
				for (size_t i = 0; i < book->GetPageCount(); ++i) {
					pages.push_back(Utf8(book->GetPageText(i)));
				}
				out["items"] = std::move(pages);
			}
			if (auto* list = dynamic_cast<wxListCtrl*>(w)) {
				const int rows = list->GetItemCount();
				const int columns = list->InReportView() ? std::max(1, list->GetColumnCount()) : 1;
				out["rows"] = rows;
				out["columns"] = columns;
				if (const long selected = list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); selected >= 0) {
					out["row"] = selected;
				}
				if (items) {
					Json list_items = Json::array();
					for (int row = 0; row < rows && row < UiItemListLimit; ++row) {
						Json cells = Json::array();
						for (int column = 0; column < columns && column < 8; ++column) {
							cells.push_back(Utf8(list->GetItemText(row, column)));
						}
						list_items.push_back(columns == 1 ? cells[0] : cells);
					}
					out["items"] = std::move(list_items);
				}
			}
			if (auto* grid = dynamic_cast<wxGrid*>(w)) {
				out["rows"] = grid->GetNumberRows();
				out["columns"] = grid->GetNumberCols();
				out["row"] = grid->GetGridCursorRow();
				if (items) {
					Json grid_items = Json::array();
					for (int row = 0; row < grid->GetNumberRows() && row < UiItemListLimit; ++row) {
						Json cells = Json::array();
						for (int column = 0; column < grid->GetNumberCols() && column < 8; ++column) {
							cells.push_back(Utf8(grid->GetCellValue(row, column)));
						}
						grid_items.push_back(std::move(cells));
					}
					out["items"] = std::move(grid_items);
				}
			}
			if (auto* vlist = dynamic_cast<wxVListBox*>(w)) {
				out["rows"] = vlist->GetItemCount();
				if (vlist->HasMultipleSelection()) {
					out["selectedCount"] = vlist->GetSelectedCount(); // GetSelection() asserts here
				} else {
					out["row"] = vlist->GetSelection();
				}
			}
			if (auto* tree = dynamic_cast<wxTreeCtrl*>(w)) {
				out["count"] = tree->GetCount();
			}
			if (auto* canvas = dynamic_cast<MapCanvas*>(w)) {
				out["floor"] = canvas->GetFloor();
				out["zoom"] = canvas->GetZoom();
				// The tiles a `tile` point can reach: the view's corners on its current floor.
				const wxSize size = canvas->GetClientSize();
				int min_x = 0;
				int min_y = 0;
				int max_x = 0;
				int max_y = 0;
				canvas->ScreenToMap(0, 0, &min_x, &min_y);
				canvas->ScreenToMap(std::max(0, size.x - 1), std::max(0, size.y - 1), &max_x, &max_y);
				out["visibleTiles"] = { { "minX", min_x }, { "minY", min_y }, { "maxX", max_x }, { "maxY", max_y } };
			}
			out["rect"] = RectJson(RectInWindow(w));
			if (!w->IsTopLevel()) {
				if (wxWindow* top = wxGetTopLevelParent(w)) {
					out["window"] = RefOf(top);
				}
			}
			return out;
		}

		//=====================================================================
		// Windows, panels and the search scope

		std::vector<wxWindow*> Windows() {
			std::vector<wxWindow*> out;
			for (wxWindow* window : wxTopLevelWindows) {
				if (window && window->IsShown()) {
					out.push_back(window);
				}
			}
			return out;
		}

		std::vector<wxWindow*> Panels() {
			std::vector<wxWindow*> out;
			if (wxAuiManager* aui = Aui()) {
				wxAuiPaneInfoArray& panes = aui->GetAllPanes();
				for (size_t i = 0; i < panes.GetCount(); ++i) {
					if (panes[i].IsShown() && panes[i].window && panes[i].window->IsShownOnScreen()) {
						out.push_back(panes[i].window);
					}
				}
			}
			return out;
		}

		// The newest open modal dialog.
		wxWindow* ModalDialog() {
			if (wxModalDialogHook::GetOpenCount() <= 0) {
				return nullptr;
			}
			wxWindow* found = nullptr;
			for (wxWindow* window : wxTopLevelWindows) {
				if (auto* dialog = dynamic_cast<wxDialog*>(window); dialog && dialog->IsShown() && dialog->IsModal()) {
					found = dialog;
				}
			}
			return found;
		}

		// While a modal dialog is open only its widgets, and popups they opened, take input.
		bool InsideModal(wxWindow* w, wxWindow* modal) {
			for (wxWindow* at = w; at; at = at->GetParent()) {
				if (at == modal) {
					return true;
				}
			}
			return false;
		}

		bool ReachableNow(wxWindow* w) {
			if (wxModalDialogHook::GetOpenCount() <= 0) {
				return true;
			}
			wxWindow* modal = ModalDialog();
			return modal && w && InsideModal(w, modal) && w->IsEnabled();
		}

		wxWindow* DefaultWindow() {
			if (wxWindow* modal = ModalDialog()) {
				return modal;
			}
			if (wxWindow* active = wxGetActiveWindow()) {
				if (wxWindow* top = wxGetTopLevelParent(active)) {
					return top;
				}
			}
			return g_gui.root;
		}

		// Scope for a search: an explicit window (ref or title), else the open modal dialog, else
		// every visible window.
		std::vector<wxWindow*> Scope(const Json& body) {
			if (const auto window = body.find("window"); window != body.end()) {
				if (window->is_number_integer()) {
					if (wxWindow* found = ByRef(window->get<int>())) {
						return { found };
					}
					return {};
				}
				const wxString title = FromUtf8(body, "window");
				std::vector<wxWindow*> out;
				for (wxWindow* top : Windows()) {
					if (Contains(TextOf(top), title)) {
						out.push_back(top);
					}
				}
				for (wxWindow* panel : Panels()) {
					if (Contains(TextOf(panel), title)) {
						out.push_back(panel);
					}
				}
				return out;
			}
			if (wxWindow* modal = ModalDialog()) {
				return { modal };
			}
			return Windows();
		}

		bool Visible(wxWindow* w) {
			return w->IsShown() && (w->IsTopLevel() || w->IsShownOnScreen());
		}

		void Walk(wxWindow* w, int depth, int max_depth, bool all, const wxString& filter, Json& out, size_t limit) {
			if (out.size() >= limit || !Visible(w)) {
				return;
			}
			const std::string kind = Kind(w);
			const wxString text = TextOf(w);
			bool include = all || Interactive(kind) || kind == "panel" || !text.empty();
			if (include && !filter.empty()) {
				include = Contains(text, filter) || Contains(w->GetToolTipText(), filter) || Contains(w->GetName(), filter);
			}
			if (include) {
				Json entry = Describe(w, false);
				entry["depth"] = depth;
				out.push_back(std::move(entry));
			}
			if (depth >= max_depth || Compound(w)) {
				return;
			}
			for (wxWindow* child : w->GetChildren()) {
				if (!child->IsTopLevel()) {
					Walk(child, depth + 1, max_depth, all, filter, out, limit);
				}
			}
		}

		void Collect(wxWindow* w, const std::function<bool(wxWindow*)>& match, std::vector<wxWindow*>& out) {
			if (!Visible(w)) {
				return;
			}
			if (match(w)) {
				out.push_back(w);
			}
			if (Compound(w)) {
				return;
			}
			for (wxWindow* child : w->GetChildren()) {
				if (!child->IsTopLevel()) {
					Collect(child, match, out);
				}
			}
		}

		struct Target {
			wxWindow* widget = nullptr;
			std::optional<Response> error;
		};

		bool HasTarget(const Json& body) {
			return body.contains("ref") || body.contains("text") || body.contains("label") || body.contains("name") || body.contains("tip") || body.contains("kind");
		}

		// One widget by ref, by its text, by the label to its left, by name, tip or kind.
		Target Resolve(const Json& body) {
			if (const auto ref = body.find("ref"); ref != body.end()) {
				wxWindow* w = ByRef(ref->get<int>());
				if (!w) {
					return { nullptr, Fail(404, "stale_ref", "No widget with this ref (closed or never listed); call /ui/tree again.") };
				}
				if (!Visible(w)) {
					return { nullptr, Fail(400, "hidden", "The widget is not visible.") };
				}
				return { w, std::nullopt };
			}
			const wxString text = FromUtf8(body, "text");
			const wxString label = FromUtf8(body, "label");
			const wxString name = FromUtf8(body, "name");
			const wxString tip = FromUtf8(body, "tip");
			const std::string kind = body.contains("kind") ? body["kind"].get<std::string>() : std::string();
			const bool exact = body.value("exact", false);
			const auto same = [exact](wxString value, const wxString& wanted) {
				value.Replace("&", "");
				return exact ? value.CmpNoCase(wanted) == 0 : Contains(value, wanted);
			};

			std::vector<wxWindow*> found;
			for (wxWindow* root : Scope(body)) {
				if (!label.empty()) {
					// The field in the same row, to the right of its label.
					std::vector<wxWindow*> labels;
					Collect(root, [&](wxWindow* w) {
						auto* static_text = dynamic_cast<wxStaticText*>(w);
						return static_text && same(static_text->GetLabelText(), label);
					}, labels);
					for (wxWindow* label_window : labels) {
						const wxRect label_rect(label_window->GetScreenPosition(), label_window->GetSize());
						wxWindow* best = nullptr;
						int best_distance = INT_MAX;
						std::vector<wxWindow*> ignored;
						Collect(root, [&](wxWindow* w) {
							const std::string widget_kind = Kind(w);
							if (!Interactive(widget_kind) || (!kind.empty() && widget_kind != kind)) {
								return false;
							}
							const wxRect rect(w->GetScreenPosition(), w->GetSize());
							const int dy = std::abs((rect.y + rect.height / 2) - (label_rect.y + label_rect.height / 2));
							if (rect.x < label_rect.x || dy > std::max(10, label_rect.height / 2 + 6)) {
								return false;
							}
							const int distance = rect.x - label_rect.GetRight() + dy * 4;
							if (distance < best_distance) {
								best_distance = distance;
								best = w;
							}
							return false;
						}, ignored);
						if (best && std::ranges::find(found, best) == found.end()) {
							found.push_back(best);
						}
					}
					continue;
				}
				Collect(root, [&](wxWindow* w) {
					const std::string widget_kind = Kind(w);
					if (!kind.empty() && widget_kind != kind) {
						return false;
					}
					if (!text.empty()) {
						auto* entry = dynamic_cast<wxTextEntry*>(w);
						if (!same(TextOf(w), text) && !(entry && same(entry->GetHint(), text))) {
							return false;
						}
					}
					if (!name.empty() && !same(w->GetName(), name)) {
						return false;
					}
					if (!tip.empty() && !same(w->GetToolTipText(), tip)) {
						return false;
					}
					// A text search wants the widget that carries the text, not the window around it.
					return text.empty() || widget_kind != "window";
				}, found);
			}
			if (found.empty()) {
				return { nullptr, Fail(404, "not_found", "No visible widget matches.") };
			}
			if (const auto index = body.find("index"); index != body.end()) {
				const size_t wanted = index->get<size_t>();
				if (wanted >= found.size()) {
					return { nullptr, Fail(404, "not_found", "index is past the matches.", { { "matches", found.size() } }) };
				}
				return { found[wanted], std::nullopt };
			}
			if (found.size() > 1) {
				Json candidates = Json::array();
				for (size_t i = 0; i < found.size() && i < 25; ++i) {
					candidates.push_back(Describe(found[i], false));
				}
				return { nullptr, Fail(409, "ambiguous", "Several widgets match; add index, kind, window or use a ref.", { { "candidates", candidates } }) };
			}
			return { found.front(), std::nullopt };
		}

		//=====================================================================
		// Synthetic input

		UiModifiers ModifiersOf(const Json& body) {
			return body.contains("modifiers") ? ParseUiModifiers(body["modifiers"].get<std::string>()).value_or(UiModifiers {}) : UiModifiers {};
		}

		UiButton ButtonOf(const Json& body) {
			return body.contains("button") ? ParseUiButton(body["button"].get<std::string>()).value_or(UiButton::Left) : UiButton::Left;
		}

		void ApplyModifiers(wxKeyboardState& state, const UiModifiers& modifiers) {
			state.SetControlDown(modifiers.ctrl);
			state.SetShiftDown(modifiers.shift);
			state.SetAltDown(modifiers.alt);
			state.SetMetaDown(modifiers.meta);
		}

		void Send(wxWindow* target, wxEvent& event) {
			event.SetEventObject(target);
			event.SetId(target->GetId());
			target->GetEventHandler()->ProcessEvent(event);
		}

		void SendCommand(wxWindow* target, wxEventType type, int value = 0, const wxString& text = wxString()) {
			wxCommandEvent event(type, target->GetId());
			event.SetInt(value);
			event.SetString(text);
			Send(target, event);
		}

		// The deepest visible child under a point given in `root`'s client coordinates.
		wxWindow* ChildAt(wxWindow* root, wxPoint& point) {
			wxWindow* current = root;
			bool descended = true;
			while (descended && !dynamic_cast<MapCanvas*>(current)) {
				descended = false;
				const wxWindowList& children = current->GetChildren();
				for (auto it = children.rbegin(); it != children.rend(); ++it) {
					wxWindow* child = *it;
					if (child->IsTopLevel() || !child->IsShown()) {
						continue;
					}
					const wxPoint local = child->ScreenToClient(current->ClientToScreen(point));
					if (wxRect(child->GetClientSize()).Contains(local)) {
						current = child;
						point = local;
						descended = true;
						break;
					}
				}
			}
			return current;
		}

		struct MouseTypes {
			wxEventType down;
			wxEventType up;
			wxEventType dclick;
		};

		MouseTypes TypesOf(UiButton button) {
			switch (button) {
				case UiButton::Right:
					return { wxEVT_RIGHT_DOWN, wxEVT_RIGHT_UP, wxEVT_RIGHT_DCLICK };
				case UiButton::Middle:
					return { wxEVT_MIDDLE_DOWN, wxEVT_MIDDLE_UP, wxEVT_MIDDLE_DCLICK };
				case UiButton::Left:
					break;
			}
			return { wxEVT_LEFT_DOWN, wxEVT_LEFT_UP, wxEVT_LEFT_DCLICK };
		}

		void SendMouse(wxWindow* target, wxEventType type, wxPoint point, std::optional<UiButton> held, const UiModifiers& modifiers) {
			wxMouseEvent event(type);
			event.SetPosition(point);
			event.SetLeftDown(held == UiButton::Left);
			event.SetRightDown(held == UiButton::Right);
			event.SetMiddleDown(held == UiButton::Middle);
			ApplyModifiers(event, modifiers);
			Send(target, event);
		}

		// Press and release at a point of `root`; the press picks the widget that receives every event.
		void Click(wxWindow* root, wxPoint point, UiButton button, bool twice, const UiModifiers& modifiers) {
			wxWindow* target = ChildAt(root, point);
			const MouseTypes types = TypesOf(button);
			wxWeakRef<wxWindow> alive(target);
			SendMouse(target, wxEVT_MOTION, point, std::nullopt, modifiers);
			if (alive) {
				SendMouse(target, types.down, point, button, modifiers);
			}
			if (alive) {
				SendMouse(target, types.up, point, std::nullopt, modifiers);
			}
			if (twice && alive) {
				SendMouse(target, types.dclick, point, button, modifiers);
			}
			if (twice && alive) {
				SendMouse(target, types.up, point, std::nullopt, modifiers);
			}
			if (button == UiButton::Right && alive) {
				wxContextMenuEvent menu(wxEVT_CONTEXT_MENU, target->GetId(), target->ClientToScreen(point));
				Send(target, menu);
			}
		}

		// Runs after the response, outside the request: the action may open a dialog or a menu with
		// its own event loop. Nothing runs if the widget was destroyed in between.
		void Later(wxWindow* context, std::function<void(wxWindow*)> action) {
			wxWeakRef<wxWindow> weak(context);
			g_gui.root->CallAfter([weak, action = std::move(action)]() {
				// A modal dialog may have opened since the request was checked.
				if (wxWindow* window = weak.get(); window && ReachableNow(window)) {
					action(window);
				} else if (window) {
					spdlog::info("AI control: queued /ui action dropped, a modal dialog is open");
				}
			});
		}

		MapWindow* ViewOf(MapCanvas* canvas) {
			return wxDynamicCast(canvas->GetParent(), MapWindow);
		}

		struct PointResult {
			std::optional<wxPoint> point;
			std::optional<Response> error;
		};

		// The centre of a map tile in the canvas's client coordinates.
		PointResult TilePoint(wxWindow* w, const Json& tile) {
			auto* canvas = dynamic_cast<MapCanvas*>(w);
			MapWindow* view = canvas ? ViewOf(canvas) : nullptr;
			if (!canvas || !view) {
				return { std::nullopt, Fail(400, "bad_point", "tile works only on a map view.") };
			}
			const int floor = canvas->GetFloor();
			if (tile.size() > 2 && tile[2].get<int>() != floor) {
				return { std::nullopt, Fail(400, "other_floor", std::format("The map view shows floor {}; change the floor first.", floor)) };
			}
			int scroll_x = 0;
			int scroll_y = 0;
			view->GetViewStart(&scroll_x, &scroll_y);
			MainMapViewport viewport;
			viewport.view_scroll_x = scroll_x;
			viewport.view_scroll_y = scroll_y;
			viewport.zoom = canvas->GetZoom();
			viewport.floor = floor;
			viewport.scale_factor = canvas->GetContentScaleFactor();
			double x = 0.0;
			double y = 0.0;
			MainMapViewMath::MapTileToScreenDIP(tile[0].get<int>(), tile[1].get<int>(), floor, viewport, &x, &y);
			const double half = TILE_SIZE / (2.0 * viewport.zoom * viewport.scale_factor);
			const wxPoint point(static_cast<int>(std::floor(x + half)), static_cast<int>(std::floor(y + half)));
			if (!wxRect(canvas->GetClientSize()).Contains(point)) {
				return { std::nullopt, Fail(400, "off_screen", "The tile is outside the visible part of the map view.") };
			}
			return { point, std::nullopt };
		}

		// A point inside the widget: x and y, a map tile, or the centre.
		PointResult PointIn(wxWindow* w, const Json& source) {
			if (source.is_array()) {
				return { wxPoint(source[0].get<int>(), source[1].get<int>()), std::nullopt };
			}
			if (const auto tile = source.find("tile"); tile != source.end()) {
				return TilePoint(w, *tile);
			}
			if (source.contains("x")) {
				return { wxPoint(source["x"].get<int>(), source["y"].get<int>()), std::nullopt };
			}
			const wxSize size = w->GetClientSize();
			return { wxPoint(size.x / 2, size.y / 2), std::nullopt };
		}

		//=====================================================================
		// Route handlers

		// A user cannot reach a window behind an open modal dialog, nor a disabled widget; neither can
		// /ui input.
		std::optional<Response> InputBlocked(wxWindow* w) {
			if (wxModalDialogHook::GetOpenCount() > 0) {
				wxWindow* modal = ModalDialog();
				if (!modal) {
					return Fail(409, "native_dialog", "A system dialog is open; only the user can answer it.");
				}
				if (!InsideModal(w, modal)) {
					return Fail(409, "modal_open", "A modal dialog is open; only its widgets take input.", { { "modal", RefOf(modal) } });
				}
			}
			if (!w->IsEnabled()) {
				return Fail(400, "disabled", "The widget is disabled.");
			}
			return std::nullopt;
		}

		Response ClickItem(wxWindow* w, const Json& body, bool twice) {
			const wxString item = FromUtf8(body, "item");
			const std::optional<int> row = body.contains("row") ? std::optional(body["row"].get<int>()) : std::nullopt;
			const auto find_in = [&](wxItemContainerImmutable* container) -> int {
				if (row) {
					return *row < static_cast<int>(container->GetCount()) ? *row : -1;
				}
				for (unsigned int i = 0; i < container->GetCount(); ++i) {
					if (Contains(container->GetString(i), item)) {
						return static_cast<int>(i);
					}
				}
				return -1;
			};

			if (auto* book = dynamic_cast<wxBookCtrlBase*>(w)) {
				int index = row && *row < static_cast<int>(book->GetPageCount()) ? *row : -1;
				for (size_t i = 0; !row && index < 0 && i < book->GetPageCount(); ++i) {
					if (Contains(book->GetPageText(i), item)) {
						index = static_cast<int>(i);
					}
				}
				if (index < 0) {
					return Fail(404, "no_item", "No such tab.");
				}
				Later(book, [index](wxWindow* window) {
					auto* target = static_cast<wxBookCtrlBase*>(window);
					if (index < static_cast<int>(target->GetPageCount())) {
						target->SetSelection(index); // sends the page-changing and page-changed events
					}
				});
				return Ok({ { "queued", true }, { "row", index } });
			}
			if (auto* list = dynamic_cast<wxListCtrl*>(w)) {
				const int column = list->InReportView() ? std::min(body.value("column", 0), std::max(0, list->GetColumnCount() - 1)) : 0;
				long index = row && *row < list->GetItemCount() ? *row : -1;
				for (long i = 0; !row && index < 0 && i < list->GetItemCount(); ++i) {
					if (Contains(list->GetItemText(i, list->InReportView() ? column : 0), item)) {
						index = i;
					}
				}
				if (index < 0) {
					return Fail(404, "no_item", "No such item in the list.");
				}
				list->EnsureVisible(index);
				Later(list, [index, twice](wxWindow* window) {
					auto* target = static_cast<wxListCtrl*>(window);
					for (long i = target->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i >= 0; i = target->GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED)) {
						if (i != index) {
							target->SetItemState(i, 0, wxLIST_STATE_SELECTED);
						}
					}
					target->SetItemState(index, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
					if (twice) {
						wxListEvent activated(wxEVT_LIST_ITEM_ACTIVATED, target->GetId());
						activated.m_itemIndex = index;
						activated.m_item.SetId(index);
						Send(target, activated);
					}
				});
				return Ok({ { "queued", true }, { "row", index } });
			}
			if (auto* grid = dynamic_cast<wxGrid*>(w)) {
				if (!row || *row >= grid->GetNumberRows()) {
					return Fail(404, "no_item", "A grid row is chosen with row.");
				}
				const int column = std::min(body.value("column", 0), std::max(0, grid->GetNumberCols() - 1));
				Later(grid, [index = *row, column](wxWindow* window) {
					auto* target = static_cast<wxGrid*>(window);
					if (index < target->GetNumberRows() && column < target->GetNumberCols()) {
						target->SetGridCursor(index, column);
						target->MakeCellVisible(index, column);
						target->SelectRow(index);
					}
				});
				return Ok({ { "queued", true }, { "row", *row } });
			}
			if (auto* vlist = dynamic_cast<wxVListBox*>(w)) {
				if (!row || *row >= static_cast<int>(vlist->GetItemCount())) {
					return Fail(404, "no_item", "Items of this list are chosen with row.");
				}
				const int index = *row;
				Later(vlist, [index, twice](wxWindow* window) {
					auto* target = static_cast<wxVListBox*>(window);
					if (target->HasMultipleSelection()) {
						target->DeselectAll();
						target->Select(index);
						target->SetCurrent(index);
					} else {
						target->SetSelection(index);
					}
					SendCommand(target, wxEVT_LISTBOX, index);
					if (twice) {
						SendCommand(target, wxEVT_LISTBOX_DCLICK, index);
					}
				});
				return Ok({ { "queued", true }, { "row", index } });
			}
			if (auto* radio_box = dynamic_cast<wxRadioBox*>(w)) {
				const int index = find_in(radio_box);
				if (index < 0) {
					return Fail(404, "no_item", "No such choice.");
				}
				Later(radio_box, [index](wxWindow* window) {
					auto* target = static_cast<wxRadioBox*>(window);
					target->SetSelection(index);
					SendCommand(target, wxEVT_RADIOBOX, index, target->GetString(index));
				});
				return Ok({ { "queued", true }, { "row", index } });
			}
			auto* container = dynamic_cast<wxItemContainer*>(w);
			if (!container) {
				return Fail(400, "not_a_list", "item and row work on lists, tables, combo boxes, radio boxes and tabs.");
			}
			const int index = find_in(container);
			if (index < 0) {
				return Fail(404, "no_item", "No such item.");
			}
			Later(w, [index, twice](wxWindow* window) {
				auto* target = dynamic_cast<wxItemContainer*>(window);
				if (!target || index >= static_cast<int>(target->GetCount())) {
					return;
				}
				target->SetSelection(index);
				const wxString text = target->GetString(index);
				if (dynamic_cast<wxListBox*>(window)) {
					SendCommand(window, wxEVT_LISTBOX, index, text);
					if (twice) {
						SendCommand(window, wxEVT_LISTBOX_DCLICK, index, text);
					}
				} else if (dynamic_cast<wxChoice*>(window)) {
					SendCommand(window, wxEVT_CHOICE, index, text);
				} else {
					SendCommand(window, wxEVT_COMBOBOX, index, text);
				}
			});
			return Ok({ { "queued", true }, { "row", index } });
		}

		Response ClickWidget(wxWindow* w, const Json& body) {
			const UiButton button = ButtonOf(body);
			const bool twice = body.value("double", false);
			const UiModifiers modifiers = ModifiersOf(body);
			if (body.contains("item") || body.contains("row")) {
				return ClickItem(w, body, twice);
			}
			const bool plain = !body.contains("x") && !body.contains("tile") && button == UiButton::Left && !twice && !modifiers.Any();
			if (plain && dynamic_cast<wxAnyButton*>(w)) {
				Later(w, [](wxWindow* window) {
					if (auto* toggle = dynamic_cast<wxToggleButton*>(window)) {
						toggle->SetValue(!toggle->GetValue());
						SendCommand(window, wxEVT_TOGGLEBUTTON, toggle->GetValue() ? 1 : 0);
					} else if (auto* bitmap_toggle = dynamic_cast<wxBitmapToggleButton*>(window)) {
						bitmap_toggle->SetValue(!bitmap_toggle->GetValue());
						SendCommand(window, wxEVT_TOGGLEBUTTON, bitmap_toggle->GetValue() ? 1 : 0);
					} else {
						SendCommand(window, wxEVT_BUTTON);
					}
				});
				return Ok({ { "queued", true } });
			}
			if (plain && (dynamic_cast<wxCheckBox*>(w) || dynamic_cast<wxRadioButton*>(w))) {
				Later(w, [](wxWindow* window) {
					if (auto* check = dynamic_cast<wxCheckBox*>(window)) {
						check->SetValue(!check->GetValue());
						SendCommand(window, wxEVT_CHECKBOX, check->GetValue() ? 1 : 0);
					} else if (auto* radio = dynamic_cast<wxRadioButton*>(window)) {
						radio->SetValue(true);
						SendCommand(window, wxEVT_RADIOBUTTON, 1);
					}
				});
				return Ok({ { "queued", true } });
			}
			const PointResult point = PointIn(w, body);
			if (point.error) {
				return *point.error;
			}
			Later(w, [at = *point.point, button, twice, modifiers](wxWindow* window) {
				Click(window, at, button, twice, modifiers);
			});
			return Ok({ { "queued", true }, { "point", Json::array({ point.point->x, point.point->y }) } });
		}

		// Checks the value now and sets it after the response: setting a value runs the widget's
		// handlers, which may open a dialog with its own event loop.
		Response SetWidget(wxWindow* w, const Json& body) {
			const Json& value = body["value"];
			const wxString text = value.is_string() ? wxString::FromUTF8(value.get<std::string>()) : wxString::FromUTF8(value.dump());
			std::function<void(wxWindow*)> action;
			if (dynamic_cast<wxTextCtrl*>(w)) {
				action = [text, submit = body.value("submit", false)](wxWindow* window) {
					auto* edit = static_cast<wxTextCtrl*>(window);
					wxWeakRef<wxWindow> alive(window);
					edit->SetFocus();
					edit->SetValue(text); // sends wxEVT_TEXT
					if (submit && alive) {
						SendCommand(edit, wxEVT_TEXT_ENTER, 0, edit->GetValue());
					}
				};
			} else if (dynamic_cast<wxSpinCtrl*>(w)) {
				long number = 0;
				if (value.is_number_integer()) {
					number = value.get<long>();
				} else if (!text.ToLong(&number)) {
					return Fail(400, "bad_value", "A spin box needs a whole number.");
				}
				action = [number](wxWindow* window) {
					auto* spin = static_cast<wxSpinCtrl*>(window);
					spin->SetValue(static_cast<int>(number));
					wxSpinEvent event(wxEVT_SPINCTRL, spin->GetId());
					event.SetPosition(spin->GetValue());
					Send(spin, event);
				};
			} else if (dynamic_cast<wxSpinCtrlDouble*>(w)) {
				double number = 0.0;
				if (value.is_number()) {
					number = value.get<double>();
				} else if (!text.ToDouble(&number)) {
					return Fail(400, "bad_value", "A spin box needs a number.");
				}
				action = [number](wxWindow* window) {
					auto* spin = static_cast<wxSpinCtrlDouble*>(window);
					spin->SetValue(number);
					wxSpinDoubleEvent event(wxEVT_SPINCTRLDOUBLE, spin->GetId(), spin->GetValue());
					Send(spin, event);
				};
			} else if (dynamic_cast<wxSlider*>(w)) {
				long number = 0;
				if (value.is_number()) {
					number = static_cast<long>(value.get<double>());
				} else if (!text.ToLong(&number)) {
					return Fail(400, "bad_value", "A slider needs a number.");
				}
				action = [number](wxWindow* window) {
					auto* slider = static_cast<wxSlider*>(window);
					slider->SetValue(static_cast<int>(number));
					SendCommand(slider, wxEVT_SLIDER, slider->GetValue());
				};
			} else if (auto* combo_box = dynamic_cast<wxComboBox*>(w); combo_box && !value.is_number_integer() && combo_box->FindString(text) == wxNOT_FOUND && !(combo_box->GetWindowStyle() & wxCB_READONLY)) {
				action = [text](wxWindow* window) {
					static_cast<wxComboBox*>(window)->SetValue(text); // free text in an editable combo box
				};
			} else if (auto* container = dynamic_cast<wxItemContainerImmutable*>(w); container && (Kind(w) == "combo" || dynamic_cast<wxRadioBox*>(w) || dynamic_cast<wxListBox*>(w))) {
				int index = value.is_number_integer() ? value.get<int>() : container->FindString(text);
				for (unsigned int i = 0; index < 0 && !value.is_number_integer() && i < container->GetCount(); ++i) {
					if (Contains(container->GetString(i), text)) {
						index = static_cast<int>(i);
					}
				}
				if (index < 0 || index >= static_cast<int>(container->GetCount())) {
					return Fail(404, "no_item", "No such item.");
				}
				action = [index](wxWindow* window) {
					auto* target = dynamic_cast<wxItemContainerImmutable*>(window);
					if (!target || index >= static_cast<int>(target->GetCount())) {
						return;
					}
					target->SetSelection(index);
					const wxString chosen = target->GetString(index);
					if (dynamic_cast<wxRadioBox*>(window)) {
						SendCommand(window, wxEVT_RADIOBOX, index, chosen);
					} else if (dynamic_cast<wxListBox*>(window)) {
						SendCommand(window, wxEVT_LISTBOX, index, chosen);
					} else if (dynamic_cast<wxChoice*>(window)) {
						SendCommand(window, wxEVT_CHOICE, index, chosen);
					} else {
						SendCommand(window, wxEVT_COMBOBOX, index, chosen);
					}
				};
			} else if (dynamic_cast<wxCheckBox*>(w) || dynamic_cast<wxToggleButton*>(w) || dynamic_cast<wxBitmapToggleButton*>(w) || dynamic_cast<wxRadioButton*>(w)) {
				const bool wanted = value.is_boolean() ? value.get<bool>() : (text == "1" || text.CmpNoCase("true") == 0);
				action = [wanted](wxWindow* window) {
					if (auto* check = dynamic_cast<wxCheckBox*>(window); check && check->GetValue() != wanted) {
						check->SetValue(wanted);
						SendCommand(check, wxEVT_CHECKBOX, wanted ? 1 : 0);
					} else if (auto* toggle = dynamic_cast<wxToggleButton*>(window); toggle && toggle->GetValue() != wanted) {
						toggle->SetValue(wanted);
						SendCommand(toggle, wxEVT_TOGGLEBUTTON, wanted ? 1 : 0);
					} else if (auto* bitmap_toggle = dynamic_cast<wxBitmapToggleButton*>(window); bitmap_toggle && bitmap_toggle->GetValue() != wanted) {
						bitmap_toggle->SetValue(wanted);
						SendCommand(bitmap_toggle, wxEVT_TOGGLEBUTTON, wanted ? 1 : 0);
					} else if (auto* radio = dynamic_cast<wxRadioButton*>(window); radio && wanted && !radio->GetValue()) {
						radio->SetValue(true);
						SendCommand(radio, wxEVT_RADIOBUTTON, 1);
					}
				};
			} else {
				return Fail(400, "not_editable", "set works on edits, spin boxes, sliders, combo boxes, lists, radio boxes, check boxes and toggle buttons; use click otherwise.");
			}
			Later(w, std::move(action));
			return Ok({ { "queued", true } });
		}

		// Every menu item of the main menu bar, submenus included.
		void MenuItems(wxMenu* menu, std::vector<wxMenuItem*>& out) {
			for (wxMenuItem* item : menu->GetMenuItems()) {
				if (item->IsSubMenu()) {
					MenuItems(item->GetSubMenu(), out);
				} else if (!item->IsSeparator()) {
					out.push_back(item);
				}
			}
		}

		std::vector<wxMenuItem*> AllMenuItems() {
			std::vector<wxMenuItem*> out;
			if (wxMenuBar* bar = g_gui.root ? g_gui.root->GetMenuBar() : nullptr) {
				for (size_t i = 0; i < bar->GetMenuCount(); ++i) {
					MenuItems(bar->GetMenu(i), out);
				}
			}
			return out;
		}

		// Chooses a menu item: checkable items toggle (radio items turn on) like a click would.
		void TriggerMenuItem(wxMenuItem* item) {
			wxCommandEvent event(wxEVT_MENU, item->GetId());
			if (item->IsCheckable()) {
				const bool checked = item->GetKind() == wxITEM_RADIO ? true : !item->IsChecked();
				item->Check(checked);
				event.SetInt(checked ? 1 : 0);
			}
			event.SetEventObject(item->GetMenu());
			g_gui.root->GetEventHandler()->ProcessEvent(event);
		}

		std::string ShortcutOf(wxMenuItem* item) {
			const std::unique_ptr<wxAcceleratorEntry> accel(item->GetAccel());
			return accel ? Utf8(accel->ToString()) : std::string();
		}

		// A menu item whose accelerator is this key combination; it runs the item's command.
		wxMenuItem* ItemForAccelerator(const wxAcceleratorEntry& wanted) {
			for (wxMenuItem* item : AllMenuItems()) {
				const std::unique_ptr<wxAcceleratorEntry> accel(item->GetAccel());
				if (accel && accel->GetFlags() == wanted.GetFlags() && accel->GetKeyCode() == wanted.GetKeyCode()) {
					return item;
				}
			}
			return nullptr;
		}

		void SendKey(wxWindow* target, int code, wxChar unicode, const UiModifiers& modifiers) {
			wxWeakRef<wxWindow> alive(target);
			for (const wxEventType type : { wxEVT_KEY_DOWN, wxEVT_CHAR, wxEVT_KEY_UP }) {
				if (!alive || (type == wxEVT_CHAR && unicode == 0)) {
					continue;
				}
				wxKeyEvent event(type);
				event.m_keyCode = type == wxEVT_CHAR ? unicode : code;
				event.m_uniChar = unicode;
				ApplyModifiers(event, modifiers);
				Send(target, event);
			}
		}

		struct KeyStroke {
			wxAcceleratorEntry entry;
			UiModifiers modifiers;
		};

		std::optional<std::vector<KeyStroke>> ParseKeys(const wxString& keys) {
			std::vector<KeyStroke> strokes;
			if (keys.empty()) {
				return strokes;
			}
			// "Ctrl+Z, Ctrl+Y" presses one combination after the other; a lone "," is the comma key.
			wxArrayString parts;
			if (keys.Strip(wxString::both) == ",") {
				parts.Add(",");
			} else {
				parts = wxSplit(keys, ',', '\0');
			}
			for (wxString part : parts) {
				part = part.Strip(wxString::both);
				wxAcceleratorEntry entry;
				if (part.empty() || !entry.FromString(part)) {
					return std::nullopt;
				}
				const int flags = entry.GetFlags();
				strokes.push_back({ entry, UiModifiers { .ctrl = (flags & wxACCEL_CTRL) != 0, .shift = (flags & wxACCEL_SHIFT) != 0, .alt = (flags & wxACCEL_ALT) != 0, .meta = false } });
			}
			return strokes;
		}

		wxWindow* KeyDestination(wxWindow* explicit_target) {
			if (explicit_target) {
				return explicit_target;
			}
			if (wxWindow* focus = wxWindow::FindFocus()) {
				return focus;
			}
			return DefaultWindow();
		}

		// The character a printable key types, Shift included, on a US keyboard layout.
		wxChar TypedChar(int code, bool shift) {
			if (code >= 'A' && code <= 'Z') {
				return static_cast<wxChar>(shift ? code : std::tolower(code));
			}
			static constexpr std::string_view plain = "1234567890-=[]\\;',./`";
			static constexpr std::string_view shifted = "!@#$%^&*()_+{}|:\"<>?~";
			if (const size_t at = plain.find(static_cast<char>(code)); shift && at != std::string_view::npos) {
				return static_cast<wxChar>(shifted[at]);
			}
			return static_cast<wxChar>(code);
		}

		// Keys a focused text field handles itself, ahead of menu shortcuts, as a native edit does.
		// Synthetic key events never reach a native edit, so they are applied through wxTextEntry.
		bool EditKey(wxWindow* window, wxTextEntry* entry, const KeyStroke& stroke) {
			const int code = stroke.entry.GetKeyCode();
			const UiModifiers& modifiers = stroke.modifiers;
			if (modifiers.alt) {
				return false;
			}
			if (modifiers.ctrl) {
				switch (code) {
					case 'A':
						entry->SelectAll();
						return true;
					case 'C':
						entry->Copy();
						return true;
					case 'X':
						entry->Cut();
						return true;
					case 'V':
						entry->Paste();
						return true;
					case 'Z':
						entry->Undo();
						return true;
					case 'Y':
						entry->Redo();
						return true;
					default:
						return false;
				}
			}
			if (code >= 0x20 && code < 0x7f) {
				if (entry->IsEditable()) {
					entry->WriteText(wxString(TypedChar(code, modifiers.shift)));
				}
				return true;
			}
			long from = 0;
			long to = 0;
			entry->GetSelection(&from, &to);
			const long last = entry->GetLastPosition();
			// With Shift the selection grows from the end that does not move.
			const auto move = [&](long anchor, long position) {
				if (modifiers.shift) {
					entry->SetSelection(std::min(anchor, position), std::max(anchor, position));
				} else {
					entry->SetInsertionPoint(position);
				}
			};
			switch (code) {
				case WXK_LEFT:
					move(to, modifiers.shift ? std::max(0L, from - 1) : std::max(0L, from - (from == to ? 1 : 0)));
					return true;
				case WXK_RIGHT:
					move(from, modifiers.shift ? std::min(last, to + 1) : std::min(last, to + (from == to ? 1 : 0)));
					return true;
				case WXK_HOME:
					move(to, 0);
					return true;
				case WXK_END:
					move(from, last);
					return true;
				case WXK_BACK:
				case WXK_DELETE:
					if (from == to) {
						from = code == WXK_BACK ? std::max(0L, from - 1) : from;
						to = code == WXK_DELETE ? std::min(entry->GetLastPosition(), to + 1) : to;
					}
					if (entry->IsEditable() && from < to) {
						entry->Remove(from, to);
					}
					return true;
				case WXK_RETURN:
				case WXK_NUMPAD_ENTER:
					if (window->HasFlag(wxTE_PROCESS_ENTER)) {
						SendCommand(window, wxEVT_TEXT_ENTER, 0, entry->GetValue());
						return true;
					}
					if (auto* text = dynamic_cast<wxTextCtrl*>(window); text && text->IsMultiLine()) {
						if (entry->IsEditable()) {
							entry->WriteText("\n");
						}
						return true;
					}
					// A native dialog presses its default button only on real input, so press it here.
					if (auto* top = dynamic_cast<wxTopLevelWindow*>(wxGetTopLevelParent(window))) {
						if (auto* button = dynamic_cast<wxButton*>(top->GetDefaultItem()); button && button->IsEnabled()) {
							SendCommand(button, wxEVT_BUTTON);
							return true;
						}
					}
					return false;
				default:
					return false;
			}
		}

		Response PressKeys(const Json& body) {
			wxWindow* target = nullptr;
			if (HasTarget(body)) {
				const Target resolved = Resolve(body);
				if (resolved.error) {
					return *resolved.error;
				}
				target = resolved.widget;
				if (auto blocked = InputBlocked(target)) {
					return *blocked;
				}
			} else if (wxModalDialogHook::GetOpenCount() > 0 && !ModalDialog()) {
				return Fail(409, "native_dialog", "A system dialog is open; only the user can answer it.");
			}
			const wxString keys = FromUtf8(body, "keys");
			const wxString text = FromUtf8(body, "text");
			const auto strokes = ParseKeys(keys);
			if (!strokes) {
				return Fail(400, "bad_keys", "Could not parse keys; use combinations like \"Ctrl+Z\" or \"Shift+F5\".");
			}
			const bool explicit_target = target != nullptr;
			wxWeakRef<wxWindow> weak_target(target);
			g_gui.root->CallAfter([weak_target, explicit_target, strokes = *strokes, text]() {
				if (explicit_target && !weak_target) {
					return;
				}
				if (wxWindow* focus = weak_target.get()) {
					focus->SetFocus();
				}
				for (const KeyStroke& stroke : strokes) {
					if (explicit_target && !weak_target) {
						return; // an earlier key closed the target
					}
					wxWindow* destination = KeyDestination(weak_target.get());
					if (!ReachableNow(destination)) {
						return;
					}
					if (auto* entry = dynamic_cast<wxTextEntry*>(destination); entry && EditKey(destination, entry, stroke)) {
						continue;
					}
					if (wxModalDialogHook::GetOpenCount() <= 0) {
						if (wxMenuItem* item = ItemForAccelerator(stroke.entry); item && item->IsEnabled()) {
							TriggerMenuItem(item);
							continue;
						}
					}
					if (!destination) {
						return;
					}
					const int code = stroke.entry.GetKeyCode();
					wxChar unicode = 0;
					if (!stroke.modifiers.ctrl && !stroke.modifiers.alt && code >= 0x20 && code < 0x7f) {
						unicode = TypedChar(code, stroke.modifiers.shift);
					}
					SendKey(destination, code, unicode, stroke.modifiers);
				}
				if (!text.empty()) {
					wxWindow* destination = KeyDestination(weak_target.get());
					if ((explicit_target && !weak_target) || !ReachableNow(destination)) {
						return;
					}
					if (auto* entry = dynamic_cast<wxTextEntry*>(destination)) {
						entry->WriteText(text); // native edits ignore synthetic character events
						return;
					}
					for (const wxUniChar character : text) {
						if (!destination) {
							return;
						}
						const wxChar unicode = static_cast<wxChar>(character.GetValue());
						SendKey(destination, static_cast<int>(std::towupper(static_cast<wint_t>(unicode))), unicode, UiModifiers {});
						destination = KeyDestination(weak_target.get());
					}
				}
			});
			return Ok({ { "queued", true } });
		}

		Response Scroll(wxWindow* w, const Json& body) {
			const PointResult point = PointIn(w, body);
			if (point.error) {
				return *point.error;
			}
			const int dx = body.value("dx", 0);
			const int dy = body.value("dy", 0);
			const UiModifiers modifiers = ModifiersOf(body);
			Later(w, [at = *point.point, dx, dy, modifiers](wxWindow* window) {
				wxPoint local = at;
				wxWindow* target = ChildAt(window, local);
				wxWeakRef<wxWindow> alive(target);
				for (const auto& [notches, axis] : { std::pair { dy, wxMOUSE_WHEEL_VERTICAL }, std::pair { dx, wxMOUSE_WHEEL_HORIZONTAL } }) {
					if (notches == 0 || !alive) {
						continue;
					}
					wxMouseEvent event(wxEVT_MOUSEWHEEL);
					event.SetPosition(local);
					event.m_wheelRotation = notches * 120;
					event.m_wheelDelta = 120;
					event.m_linesPerAction = 3;
					event.m_wheelAxis = axis;
					ApplyModifiers(event, modifiers);
					Send(target, event);
				}
			});
			return Ok({ { "queued", true } });
		}

		Response Drag(wxWindow* w, const Json& body) {
			const PointResult from = PointIn(w, body["from"]);
			if (from.error) {
				return *from.error;
			}
			const PointResult to = PointIn(w, body["to"]);
			if (to.error) {
				return *to.error;
			}
			const UiButton button = ButtonOf(body);
			const UiModifiers modifiers = ModifiersOf(body);
			const int steps = body.value("steps", UiDragDefaultSteps);
			Later(w, [start = *from.point, end = *to.point, button, modifiers, steps](wxWindow* window) {
				wxPoint local = start;
				wxWindow* target = ChildAt(window, local);
				// Every event goes to the widget under the press, in its coordinates, like a captured mouse.
				const wxPoint offset = local - start;
				const MouseTypes types = TypesOf(button);
				wxWeakRef<wxWindow> alive(target);
				SendMouse(target, wxEVT_MOTION, local, std::nullopt, modifiers);
				if (alive) {
					SendMouse(target, types.down, local, button, modifiers);
				}
				for (int i = 1; i <= steps && alive; ++i) {
					const wxPoint at = start + wxPoint((end.x - start.x) * i / steps, (end.y - start.y) * i / steps) + offset;
					SendMouse(target, wxEVT_MOTION, at, button, modifiers);
				}
				if (alive) {
					SendMouse(target, types.up, end + offset, std::nullopt, modifiers);
				}
			});
			return Ok({ { "queued", true } });
		}

		Response Close(wxWindow* w) {
			if (wxAuiPaneInfo* pane = PaneOf(w)) {
				const wxString name = pane->name;
				g_gui.root->CallAfter([name]() {
					if (wxModalDialogHook::GetOpenCount() > 0) {
						spdlog::info("AI control: queued /ui close dropped, a modal dialog is open");
						return;
					}
					if (wxAuiManager* aui = Aui()) {
						wxAuiPaneInfo& found = aui->GetPane(name);
						if (found.IsOk()) {
							aui->ClosePane(found);
							aui->Update();
						}
					}
				});
				return Ok({ { "queued", true } });
			}
			if (!w->IsTopLevel()) {
				return Fail(400, "not_closable", "close works on windows, dialogs and panels.");
			}
			Later(w, [](wxWindow* window) {
				window->Close(); // a dialog treats this like its Cancel button
			});
			return Ok({ { "queued", true } });
		}

		//=====================================================================
		// Screenshots

		std::optional<wxBitmap> GrabScreen(const wxRect& rect) {
			if (rect.width <= 0 || rect.height <= 0) {
				return std::nullopt;
			}
			wxBitmap bitmap(rect.width, rect.height, 24);
			wxScreenDC screen;
			wxMemoryDC memory(bitmap);
			if (!memory.Blit(0, 0, rect.width, rect.height, &screen, rect.x, rect.y)) {
				return std::nullopt;
			}
			memory.SelectObject(wxNullBitmap);
			return bitmap;
		}

		// The widget as it looks on screen, also when covered by other windows where the platform
		// allows it (Windows: PrintWindow of the top-level window, OpenGL map views included).
		std::optional<wxBitmap> GrabWidget(wxWindow* w) {
			const wxRect rect(w->GetScreenPosition(), w->GetSize());
#ifdef __WXMSW__
			wxWindow* top = wxGetTopLevelParent(w);
			if (!top) {
				return std::nullopt;
			}
			const HWND hwnd = static_cast<HWND>(top->GetHWND());
			RECT window_rect {};
			if (!::GetWindowRect(hwnd, &window_rect)) {
				return std::nullopt;
			}
			const int width = window_rect.right - window_rect.left;
			const int height = window_rect.bottom - window_rect.top;
			if (width <= 0 || height <= 0) {
				return std::nullopt;
			}
			// A plain screen-compatible bitmap: PrintWindow leaves a wxMemoryDC's bitmap black.
			std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
			bool printed = false;
			const HDC screen = ::GetDC(nullptr);
			const HDC memory = ::CreateCompatibleDC(screen);
			const HBITMAP target = ::CreateCompatibleBitmap(screen, width, height);
			if (memory && target) {
				const HGDIOBJ previous = ::SelectObject(memory, target);
				printed = ::PrintWindow(hwnd, memory, PW_RENDERFULLCONTENT) != 0;
				::SelectObject(memory, previous);
				BITMAPINFO info {};
				info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				info.bmiHeader.biWidth = width;
				info.bmiHeader.biHeight = -height; // top-down rows
				info.bmiHeader.biPlanes = 1;
				info.bmiHeader.biBitCount = 32;
				info.bmiHeader.biCompression = BI_RGB;
				printed = printed && ::GetDIBits(memory, target, 0, static_cast<UINT>(height), pixels.data(), &info, DIB_RGB_COLORS) == height;
			}
			if (target) {
				::DeleteObject(target);
			}
			if (memory) {
				::DeleteDC(memory);
			}
			::ReleaseDC(nullptr, screen);
			if (!printed) {
				return std::nullopt;
			}
			wxImage full(width, height, false);
			unsigned char* rgb = full.GetData();
			for (size_t i = 0, count = static_cast<size_t>(width) * height; i < count; ++i) {
				rgb[i * 3 + 0] = pixels[i * 4 + 2];
				rgb[i * 3 + 1] = pixels[i * 4 + 1];
				rgb[i * 3 + 2] = pixels[i * 4 + 0];
			}
			const wxRect crop = wxRect(rect.x - window_rect.left, rect.y - window_rect.top, rect.width, rect.height).Intersect(wxRect(0, 0, width, height));
			if (crop.IsEmpty()) {
				return std::nullopt;
			}
			return wxBitmap(full.GetSubImage(crop));
#else
			if (rect.width <= 0 || rect.height <= 0) {
				return std::nullopt;
			}
			wxBitmap bitmap(rect.width, rect.height, 24);
			wxWindowDC source(w);
			wxMemoryDC memory(bitmap);
			if (!memory.Blit(0, 0, rect.width, rect.height, &source, 0, 0)) {
				return std::nullopt;
			}
			memory.SelectObject(wxNullBitmap);
			return bitmap;
#endif
		}

		Response Screenshot(const Json& body) {
			wxWindow* w = nullptr;
			if (HasTarget(body)) {
				const Target target = Resolve(body);
				if (target.error) {
					return *target.error;
				}
				w = target.widget;
			} else if (body.contains("window")) {
				const std::vector<wxWindow*> scope = Scope(body);
				if (scope.empty()) {
					return Fail(404, "not_found", "No such window.");
				}
				w = scope.front();
			} else {
				w = DefaultWindow();
			}
			if (!w || !Visible(w)) {
				return Fail(400, "hidden", "The window is not visible.");
			}
			const std::string path = body["path"].get<std::string>();
			const std::filesystem::path target_path = Utf8Path(path);
			std::error_code fs_error;
			if (!body.value("overwrite", false) && std::filesystem::exists(target_path, fs_error)) {
				return Fail(409, "file_exists", "The file exists; pass \"overwrite\": true to replace it.");
			}
			if (wxWindow* top = wxGetTopLevelParent(w)) {
				top->Update(); // paint pending changes before the capture
			}
			const bool screen = body.value("screen", false);
			const std::optional<wxBitmap> bitmap = screen ? GrabScreen(wxRect(w->GetScreenPosition(), w->GetSize())) : GrabWidget(w);
			if (!bitmap || !bitmap->IsOk()) {
				return Fail(500, "grab_failed", "Could not capture the widget.");
			}
			wxImage image = bitmap->ConvertToImage();
			if (const double scale = body.value("scale", 1.0); scale > 0.0 && scale < 1.0) {
				image.Rescale(std::max(1, static_cast<int>(image.GetWidth() * scale)), std::max(1, static_cast<int>(image.GetHeight() * scale)), wxIMAGE_QUALITY_HIGH);
			}
			if (!image.SaveFile(wxString::FromUTF8(path), wxBITMAP_TYPE_PNG)) {
				return Fail(500, "save_failed", "Could not write the PNG.");
			}
			return Ok({ { "path", path }, { "width", image.GetWidth() }, { "height", image.GetHeight() }, { "widget", Describe(w, false) } });
		}

		Json WindowEntry(wxWindow* w, wxWindow* modal, wxWindow* active) {
			Json entry = Describe(w, false);
			entry["global"] = RectJson(wxRect(w->GetScreenPosition(), w->GetSize()));
			if (w == modal) {
				entry["modal"] = true;
			}
			if (w == active) {
				entry["active"] = true;
			}
			return entry;
		}

		Response ListWindows() {
			Json list = Json::array();
			wxWindow* modal = ModalDialog();
			wxWindow* active_window = wxGetActiveWindow();
			wxWindow* active = active_window ? wxGetTopLevelParent(active_window) : nullptr;
			std::unordered_set<wxWindow*> listed;
			for (wxWindow* window : Windows()) {
				if (listed.insert(window).second) {
					list.push_back(WindowEntry(window, modal, active));
				}
			}
			for (wxWindow* panel : Panels()) {
				if (listed.insert(panel).second) {
					list.push_back(WindowEntry(panel, modal, active));
				}
			}
			Json out { { "windows", std::move(list) } };
			if (wxModalDialogHook::GetOpenCount() > 0 && !modal) {
				// A native dialog (message box, file chooser) has no widgets /ui can reach.
				out["nativeDialog"] = true;
			}
			if (wxWindow* focus = wxWindow::FindFocus()) {
				out["focus"] = RefOf(focus);
			}
			return Ok(std::move(out));
		}

		Response ListCommands() {
			Json list = Json::array();
			MainMenuBar* menu = g_gui.root ? g_gui.root->GetMainMenuBar() : nullptr;
			if (menu) {
				menu->Update(); // enabled and checked states as the menu would show them now
				for (const MainMenuBar::ActionEntry& action : menu->ActionEntries()) {
					wxString text = action.item->GetItemLabelText();
					Json entry { { "id", action.name }, { "text", Utf8(text) }, { "enabled", action.item->IsEnabled() } };
					if (const std::string shortcut = ShortcutOf(action.item); !shortcut.empty()) {
						entry["shortcut"] = shortcut;
					}
					if (action.item->IsCheckable()) {
						entry["checked"] = action.item->IsChecked();
					}
					list.push_back(std::move(entry));
				}
			}
			return Ok({ { "commands", std::move(list) } });
		}

		Response RunCommand(const Json& body) {
			const std::string id = body["id"].get<std::string>();
			MainMenuBar* menu = g_gui.root ? g_gui.root->GetMainMenuBar() : nullptr;
			if (!menu) {
				return Fail(400, "no_menu", "The editor has no menu bar.");
			}
			if (wxModalDialogHook::GetOpenCount() > 0) {
				// The main window, and its menu bar, is disabled while a modal dialog is open.
				wxWindow* modal = ModalDialog();
				return modal ? Fail(409, "modal_open", "A modal dialog is open; close it before running a menu command.", { { "modal", RefOf(modal) } })
							 : Fail(409, "native_dialog", "A system dialog is open; only the user can answer it.");
			}
			menu->Update();
			for (const MainMenuBar::ActionEntry& action : menu->ActionEntries()) {
				if (action.name != id) {
					continue;
				}
				if (!action.item->IsEnabled()) {
					return Fail(400, "disabled", "The command is disabled now.");
				}
				const int item_id = action.item->GetId();
				g_gui.root->CallAfter([item_id]() {
					if (wxModalDialogHook::GetOpenCount() > 0) {
						spdlog::info("AI control: queued /ui command dropped, a modal dialog is open");
						return; // the menu bar is disabled
					}
					for (wxMenuItem* item : AllMenuItems()) {
						if (item->GetId() == item_id) {
							TriggerMenuItem(item);
							return;
						}
					}
				});
				return Ok({ { "queued", true } });
			}
			return Fail(404, "unknown_command", "No such command id; see /ui/commands.");
		}

		Response RunUiRoute(RouteId route, const Json& body);

	} // namespace

	Response HandleUiRoute(RouteId route, const nlohmann::json& body) {
		if (!g_gui.root) {
			return Fail(503, "busy", "The editor window is not ready.");
		}
		AssertCapture::Failures().clear();
		Response response;
		{
			const AssertCapture capture;
			response = RunUiRoute(route, body);
		}
		if (!AssertCapture::Failures().empty() && response.body.is_object()) {
			response.body["wxAssertions"] = AssertCapture::Failures();
		}
		return response;
	}

	namespace {

	Response RunUiRoute(RouteId route, const Json& body) {
		switch (route) {
			case RouteId::UiWindows:
				return ListWindows();
			case RouteId::UiCommands:
				return ListCommands();
			case RouteId::UiCommand:
				return RunCommand(body);
			case RouteId::UiKey:
				return PressKeys(body);
			case RouteId::UiScreenshot:
				return Screenshot(body);
			case RouteId::UiTree: {
				std::vector<wxWindow*> roots;
				if (body.contains("ref")) {
					const Target target = Resolve(body);
					if (target.error) {
						return *target.error;
					}
					roots = { target.widget };
				} else {
					roots = Scope(body);
				}
				Json out = Json::array();
				const size_t limit = static_cast<size_t>(body.value("limit", UiTreeDefaultLimit));
				const int depth = body.value("depth", UiTreeDefaultDepth);
				const wxString filter = FromUtf8(body, "filter");
				for (wxWindow* root : roots) {
					Walk(root, 0, depth, body.value("all", false), filter, out, limit);
				}
				const bool truncated = out.size() >= limit;
				return Ok({ { "widgets", std::move(out) }, { "truncated", truncated } });
			}
			default:
				break;
		}
		const Target target = Resolve(body);
		if (target.error) {
			return *target.error;
		}
		wxWindow* w = target.widget;
		if (route == RouteId::UiClick || route == RouteId::UiSet || route == RouteId::UiScroll || route == RouteId::UiDrag || route == RouteId::UiClose) {
			if (auto blocked = InputBlocked(w)) {
				return *blocked;
			}
		}
		switch (route) {
			case RouteId::UiFind:
				return Ok({ { "widget", Describe(w, false) } });
			case RouteId::UiDescribe:
				return Ok({ { "widget", Describe(w, true) } });
			case RouteId::UiClick:
				return ClickWidget(w, body);
			case RouteId::UiSet:
				return SetWidget(w, body);
			case RouteId::UiScroll:
				return Scroll(w, body);
			case RouteId::UiDrag:
				return Drag(w, body);
			case RouteId::UiClose:
				return Close(w);
			default:
				break;
		}
		return Fail(404, "not_found", "Unknown /ui route; GET /capabilities lists them.");
	}

	} // namespace

} // namespace AiControl
