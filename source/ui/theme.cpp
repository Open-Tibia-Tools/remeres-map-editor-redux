#include "ui/theme.h"
#include "brushes/brush.h"
#include "brushes/ground/ground_brush.h"
#include "brushes/wall/wall_brush.h"
#include "brushes/doodad/doodad_brush.h"
#include "brushes/door/door_brush.h"
#include "brushes/border/optional_border_brush.h"
#include "brushes/table/table_brush.h"
#include "brushes/carpet/carpet_brush.h"
#include "ui/theme_recolor.h"

#include <array>
#include <vector>

wxDEFINE_EVENT(EVT_THEME_CHANGED, wxCommandEvent);

Theme::Type Theme::current_type = Theme::Type::System;
bool Theme::applied_dark = false;
bool Theme::applied_known = false;

namespace {

	ThemeRgb ToRgb(const wxColour& colour) {
		return ThemeRgb { colour.Red(), colour.Green(), colour.Blue() };
	}

	// Colours a window set explicitly (SetBackgroundColour/SetForegroundColour from Theme at
	// construction) move to the same role's colour in the new theme. Native defaults are left
	// to wx, which updates them itself.
	void RecolorTree(wxWindow* window, const ThemeRecolorMap& background_map, const ThemeRecolorMap& text_map) {
		if (window->UseBgCol()) {
			const wxColour old_bg = window->GetBackgroundColour();
			if (const auto mapped = background_map.Map(ToRgb(old_bg))) {
				window->SetBackgroundColour(wxColour(mapped->r, mapped->g, mapped->b, old_bg.Alpha()));
			}
		}
		if (window->UseForegroundColour()) {
			const wxColour old_fg = window->GetForegroundColour();
			if (const auto mapped = text_map.Map(ToRgb(old_fg))) {
				window->SetForegroundColour(wxColour(mapped->r, mapped->g, mapped->b, old_fg.Alpha()));
			}
		}
		for (wxWindow* child : window->GetChildren()) {
			RecolorTree(child, background_map, text_map);
		}
	}

	void NotifyTree(wxWindow* window) {
		wxCommandEvent event(EVT_THEME_CHANGED, window->GetId());
		event.SetEventObject(window);
		window->GetEventHandler()->ProcessEventLocally(event);
		for (wxWindow* child : window->GetChildren()) {
			NotifyTree(child);
		}
		// Custom-painted and NanoVG controls read Theme::Get while painting: a repaint is enough.
		window->Refresh();
	}

} // namespace

std::span<const Theme::Role> Theme::AllRoles() {
	static const std::vector<Role> roles = [] {
		std::vector<Role> all;
		for (int value = static_cast<int>(Role::Surface); value <= static_cast<int>(Role::BrushCategoryDefaultRaw); ++value) {
			all.push_back(static_cast<Role>(value));
		}
		return all;
	}();
	return roles;
}

namespace {

	bool ResolveDark(Theme::Type type) {
		switch (type) {
			case Theme::Type::Dark:
				return true;
			case Theme::Type::Light:
				return false;
			case Theme::Type::System:
			default:
				return wxSystemSettings::GetAppearance().IsDark();
		}
	}

	// wxWidgets on MSW sends wxEVT_SYS_COLOUR_CHANGED but does not re-theme existing native
	// windows when the OS switches between dark and light.
#ifdef __WXMSW__
	constexpr bool kFollowsSystemLive = false;
#else
	constexpr bool kFollowsSystemLive = true;
#endif

	ThemeChoice ToChoice(Theme::Type type) {
		switch (type) {
			case Theme::Type::Dark:
				return ThemeChoice::Dark;
			case Theme::Type::Light:
				return ThemeChoice::Light;
			case Theme::Type::System:
			default:
				return ThemeChoice::System;
		}
	}

	// The only place the editor asks the toolkit for an appearance. Returns whether the toolkit
	// can follow the change in existing windows. On MSW this takes effect only before the first
	// top-level window (later calls return CannotChange), so windows are created for one mode.
	bool RequestAppearance(Theme::Type type) {
		if (!wxTheApp) {
			return true;
		}
#if wxCHECK_VERSION(3, 3, 0)
		wxApp::Appearance appearance = wxApp::Appearance::System;
		switch (DecideToolkitAppearance(ToChoice(type), !kFollowsSystemLive, wxSystemSettings::GetAppearance().IsDark())) {
			case ThemeChoice::Dark:
				appearance = wxApp::Appearance::Dark; // MSW: DarkMode_Always
				break;
			case ThemeChoice::Light:
				appearance = wxApp::Appearance::Light; // MSW: dark mode stays off
				break;
			case ThemeChoice::System:
				appearance = wxApp::Appearance::System;
				break;
		}
		// Failure (e.g. GTK_THEME pinned to a light theme) leaves native windows as they are.
		return wxTheApp->SetAppearance(appearance) == wxApp::AppearanceResult::Ok;
#else
		(void)type;
		return true;
#endif
	}

} // namespace

bool Theme::IsDark() {
	return applied_known ? applied_dark : ResolveDark(current_type);
}

void Theme::ApplyRuntimeChange(bool was_dark) {
	const bool now_dark = ResolveDark(current_type);
	applied_dark = now_dark;
	applied_known = true;
	if (was_dark == now_dark) {
		return;
	}

	// Roles a window paints text with; the rest are fills. Each map lists its own kind first, so
	// a colour both kinds share (the light theme's white) follows the kind the window uses it as.
	const auto is_text_role = [](Role role) {
		switch (role) {
			case Role::Text:
			case Role::TextSubtle:
			case Role::TextOnAccent:
			case Role::TooltipLabel:
			case Role::TooltipActionId:
			case Role::TooltipUniqueId:
			case Role::TooltipDoorId:
			case Role::TooltipDepotId:
			case Role::TooltipTextValue:
			case Role::TooltipTeleport:
			case Role::TooltipWaypoint:
			case Role::TooltipBodyText:
			case Role::TooltipCountText:
				return true;
			default:
				return false;
		}
	};
	const auto pairs_for = [&](bool text_first) {
		std::vector<ThemeColourPair> pairs;
		pairs.reserve(AllRoles().size());
		for (const bool text_pass : { text_first, !text_first }) {
			for (const Role role : AllRoles()) {
				if (is_text_role(role) == text_pass) {
					pairs.push_back({ ToRgb(was_dark ? GetDark(role) : GetLight(role)), ToRgb(now_dark ? GetDark(role) : GetLight(role)) });
				}
			}
		}
		return pairs;
	};
	const ThemeRecolorMap background_map = BuildThemeRecolorMap(pairs_for(false));
	const ThemeRecolorMap text_map = BuildThemeRecolorMap(pairs_for(true));

	// Every top-level window: the main frame, floating panes, modeless and modal dialogs.
	for (wxWindow* top : wxTopLevelWindows) {
		RecolorTree(top, background_map, text_map);
	}
	for (wxWindow* top : wxTopLevelWindows) {
		NotifyTree(top);
	}
}

void Theme::OnSystemAppearanceChanged() {
	if (current_type != Type::System || !applied_known) {
		return;
	}
	if (DecideThemeSwitch(kFollowsSystemLive, applied_dark, ResolveDark(Type::System)) == ThemeSwitchOutcome::Applied) {
		ApplyRuntimeChange(applied_dark);
	}
}

ThemeSwitchOutcome Theme::setType(Theme::Type type) {
	const bool startup = !applied_known;
	current_type = type;
	const bool can_switch_live = RequestAppearance(type);
	if (startup) {
		// No window shows a theme yet.
		applied_dark = ResolveDark(type);
		applied_known = true;
		return ThemeSwitchOutcome::Applied;
	}
	const ThemeSwitchOutcome outcome = DecideThemeSwitch(can_switch_live, applied_dark, ResolveDark(type));
	if (outcome == ThemeSwitchOutcome::Applied) {
		ApplyRuntimeChange(applied_dark);
	}
	return outcome;
}

Theme::Type Theme::getType() {
	return current_type;
}

wxColour Theme::Get(Role role) {
	return IsDark() ? GetDark(role) : GetLight(role);
}

wxColour Theme::GetDark(Role role) {
	switch (role) {
		case Role::Surface:
			return wxColour(45, 45, 48);
		case Role::Background:
			return wxColour(30, 30, 30);
		case Role::Header:
			return wxColour(25, 25, 25);
		case Role::Accent:
			return wxColour(0, 120, 215);
		case Role::AccentHover:
			return wxColour(0, 150, 255);
		case Role::Text:
			return wxColour(230, 230, 230);
		case Role::TextSubtle:
			return wxColour(150, 150, 150);
		case Role::TextOnAccent:
			return wxColour(255, 255, 255);
		case Role::Border:
			return wxColour(60, 60, 60);
		case Role::Selected:
			return wxColour(0, 120, 215, 60); // Alpha translucency
		case Role::Error:
			return wxColour(200, 50, 50);
		case Role::Warning:
			return wxColour(240, 185, 64);
		case Role::Success:
			return wxColour(96, 196, 142);
		case Role::CardBase:
			return wxColour(50, 50, 55);
		case Role::CardBaseHover:
			return wxColour(60, 60, 65);
		case Role::CardBorder:
			return wxColour(80, 80, 80);
		case Role::PanelBackground:
			return wxColour(26, 28, 33);
		case Role::RaisedSurface:
			return wxColour(36, 39, 46);
		case Role::FooterSurface:
			return wxColour(28, 30, 36);
		case Role::SelectionFill:
			return wxColour(58, 95, 146);
		case Role::PrimaryButton:
			return wxColour(53, 108, 178);
		case Role::PrimaryButtonHover:
			return wxColour(68, 124, 196);
		case Role::SecondaryButton:
			return wxColour(52, 56, 65);
		case Role::SecondaryButtonHover:
			return wxColour(62, 67, 78);
		case Role::ButtonDisabled:
			return wxColour(44, 47, 54);
		// Tooltip colors (vibrant on dark background)
		case Role::TooltipBg:
			return wxColour(30, 30, 35);
		case Role::TooltipLabel:
			return wxColour(220, 220, 220);
		case Role::TooltipActionId:
			return wxColour(255, 165, 0); // Orange
		case Role::TooltipUniqueId:
			return wxColour(100, 149, 237); // Cornflower Blue
		case Role::TooltipDoorId:
			return wxColour(0, 139, 139); // Dark Cyan
		case Role::TooltipDepotId:
			return wxColour(0, 206, 209); // Cyan
		case Role::TooltipTextValue:
			return wxColour(255, 215, 0); // Gold
		case Role::TooltipTeleport:
			return wxColour(186, 85, 211); // Medium Orchid
		case Role::TooltipWaypoint:
			return wxColour(0, 160, 255); // Vivid Blue
		case Role::TooltipBodyText:
			return wxColour(220, 220, 220); // Light Gray
		case Role::TooltipCountText:
			return wxColour(200, 200, 200); // Light Gray
		case Role::TooltipBorderWaypoint:
		case Role::TooltipBorderItem:
		case Role::TooltipBorderDoor:
		case Role::TooltipBorderTeleport:
		case Role::TooltipBorderText:
		case Role::TooltipBorderHouse:
		case Role::TooltipBorderZone:
			return wxColour(58, 58, 64); // Standardized Charcoal Gray
		case Role::TooltipWindowBg:
			return wxColour(24, 26, 30);
		case Role::TooltipWindowOutline:
			return wxColour(13, 14, 16);
		case Role::TooltipWindowBevelLight:
			return wxColour(48, 52, 60);
		case Role::TooltipWindowBevelDark:
			return wxColour(14, 15, 17);
		case Role::TooltipSlotBg:
			return wxColour(18, 20, 24);
		case Role::TooltipSlotBevelLight:
			return wxColour(52, 56, 64);
		case Role::TooltipSlotBevelDark:
			return wxColour(14, 15, 17);
		case Role::TooltipDividerLight:
			return wxColour(46, 50, 58);
		case Role::TooltipDividerDark:
			return wxColour(14, 15, 17);
		case Role::TooltipTextWellBg:
			return wxColour(16, 17, 20);
		case Role::TooltipTitleText:
			return wxColour(255, 255, 255);
		case Role::TooltipSubtitleText:
			return wxColour(160, 165, 175);
		case Role::BrushCategoryGround:
			return wxColour(85, 230, 85);
		case Role::BrushCategoryWall:
			return wxColour(180, 185, 230);
		case Role::BrushCategoryWallDecoration:
			return wxColour(95, 175, 255);
		case Role::BrushCategoryDoor:
			return wxColour(255, 175, 55);
		case Role::BrushCategoryDoodad:
			return wxColour(255, 225, 45);
		case Role::BrushCategoryTable:
			return wxColour(225, 145, 70);
		case Role::BrushCategoryCarpet:
			return wxColour(225, 90, 235);
		case Role::BrushCategoryDefaultRaw:
			return wxColour(150, 155, 165);
		default:
			return *wxWHITE;
	}
}

wxColour Theme::GetLight(Role role) {
	switch (role) {
		case Role::Surface:
			return wxColour(240, 240, 240); // Standard dialog background
		case Role::Background:
			return *wxWHITE; // Lists, entries
		case Role::Header:
			return wxColour(220, 220, 220);
		case Role::Accent:
			return wxColour(0, 120, 215); // Keep blue
		case Role::AccentHover:
			return wxColour(0, 100, 180);
		case Role::Text:
			return *wxBLACK;
		case Role::TextSubtle:
			return wxColour(100, 100, 100);
		case Role::TextOnAccent:
			return *wxWHITE;
		case Role::Border:
			return wxColour(200, 200, 200);
		case Role::Selected:
			return wxColour(0, 120, 215, 60);
		case Role::Error:
			return wxColour(200, 0, 0);
		case Role::Warning:
			return wxColour(180, 120, 0);
		case Role::Success:
			return wxColour(32, 132, 76);
		case Role::CardBase:
			return *wxWHITE;
		case Role::CardBaseHover:
			return wxColour(245, 245, 245);
		case Role::CardBorder:
            return wxColour(168, 174, 184);
        case Role::PanelBackground:
			return wxColour(248, 249, 251);
		case Role::RaisedSurface:
			return *wxWHITE;
		case Role::FooterSurface:
			return wxColour(238, 240, 244);
		case Role::SelectionFill:
			return wxColour(209, 225, 245);
		case Role::PrimaryButton:
			return wxColour(45, 102, 173);
		case Role::PrimaryButtonHover:
			return wxColour(32, 90, 164);
		case Role::SecondaryButton:
            return wxColour(224, 228, 236);
        case Role::SecondaryButtonHover:
            return wxColour(209, 215, 226);
        case Role::ButtonDisabled:
			return wxColour(229, 232, 236);
		// Tooltip colors (readable on light background)
		case Role::TooltipBg:
			return wxColour(240, 240, 240);
		case Role::TooltipLabel:
			return wxColour(80, 80, 80);
		case Role::TooltipActionId:
			return wxColour(180, 100, 0); // Dark Orange
		case Role::TooltipUniqueId:
			return wxColour(30, 80, 180); // Dark Blue
		case Role::TooltipDoorId:
			return wxColour(0, 100, 100); // Teal
		case Role::TooltipDepotId:
			return wxColour(0, 130, 130); // Deep Teal
		case Role::TooltipTextValue:
			return wxColour(50, 50, 50); // Near Black
		case Role::TooltipTeleport:
			return wxColour(120, 40, 160); // Dark Purple
		case Role::TooltipWaypoint:
			return wxColour(20, 130, 20); // Dark Green
		case Role::TooltipBodyText:
			return wxColour(30, 30, 30); // Near Black
		case Role::TooltipCountText:
			return wxColour(60, 60, 60); // Dark Gray
		case Role::TooltipBorderWaypoint:
		case Role::TooltipBorderItem:
		case Role::TooltipBorderDoor:
		case Role::TooltipBorderTeleport:
		case Role::TooltipBorderText:
		case Role::TooltipBorderHouse:
		case Role::TooltipBorderZone:
			return wxColour(80, 80, 88); // Standardized Charcoal Gray (Light)
		case Role::TooltipWindowBg:
			return wxColour(235, 236, 240);
		case Role::TooltipWindowOutline:
			return wxColour(120, 122, 130);
		case Role::TooltipWindowBevelLight:
			return wxColour(255, 255, 255);
		case Role::TooltipWindowBevelDark:
			return wxColour(170, 172, 180);
		case Role::TooltipSlotBg:
			return wxColour(215, 216, 222);
		case Role::TooltipSlotBevelLight:
			return wxColour(255, 255, 255);
		case Role::TooltipSlotBevelDark:
			return wxColour(160, 162, 170);
		case Role::TooltipDividerLight:
			return wxColour(255, 255, 255);
		case Role::TooltipDividerDark:
			return wxColour(170, 172, 180);
		case Role::TooltipTextWellBg:
			return wxColour(225, 226, 230);
		case Role::TooltipTitleText:
			return wxColour(20, 20, 24);
		case Role::TooltipSubtitleText:
			return wxColour(90, 95, 105);
		case Role::BrushCategoryGround:
			return wxColour(30, 155, 40);
		case Role::BrushCategoryWall:
			return wxColour(110, 115, 165);
		case Role::BrushCategoryWallDecoration:
			return wxColour(30, 125, 235);
		case Role::BrushCategoryDoor:
			return wxColour(215, 100, 10);
		case Role::BrushCategoryDoodad:
			return wxColour(185, 125, 0);
		case Role::BrushCategoryTable:
			return wxColour(165, 95, 30);
		case Role::BrushCategoryCarpet:
			return wxColour(175, 40, 195);
		case Role::BrushCategoryDefaultRaw:
			return wxColour(120, 125, 135);
		default:
			return *wxBLACK;
	}
}

Theme::Role Theme::GetBrushCategoryRole(const Brush* brush) {
	if (!brush) {
		return Role::BrushCategoryDefaultRaw;
	}
	if (brush->is<GroundBrush>() || brush->is<OptionalBorderBrush>()) {
		return Role::BrushCategoryGround;
	}
	if (brush->is<WallDecorationBrush>()) {
		return Role::BrushCategoryWallDecoration;
	}
	if (brush->is<WallBrush>()) {
		return Role::BrushCategoryWall;
	}
	if (brush->is<DoorBrush>()) {
		return Role::BrushCategoryDoor;
	}
	if (brush->is<DoodadBrush>()) {
		return Role::BrushCategoryDoodad;
	}
	if (brush->is<TableBrush>()) {
		return Role::BrushCategoryTable;
	}
	if (brush->is<CarpetBrush>()) {
		return Role::BrushCategoryCarpet;
	}
	return Role::BrushCategoryDefaultRaw;
}
