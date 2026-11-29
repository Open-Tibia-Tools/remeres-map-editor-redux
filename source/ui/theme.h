#ifndef RME_THEME_H_
#define RME_THEME_H_

#include <wx/wx.h>
#include <wx/settings.h>

#include <span>

class Brush;
enum class ThemeSwitchOutcome;

// Sent to every open window (each one, not propagated) after the theme changed at runtime, once
// the colours a window set from Theme at construction were already moved to the new theme.
// Bind it to redo what plain colours cannot: re-tinted icons, art providers, cached bitmaps.
wxDECLARE_EVENT(EVT_THEME_CHANGED, wxCommandEvent);

class Theme {
public:
	enum class Role {
		Surface, // Main panel background
		Background, // Darker backgrounds (grids, lists)
		Header, // Even darker for headers
		Accent, // Primary action / Highlight (Blue)
		AccentHover, // Lighter accent
		Text, // Primary text
		TextSubtle, // De-emphasized text
		TextOnAccent, // Text color when on accented background (usually white)
		Border, // Outline/Separator colors
		Selected, // Selection fill
		Error, // Warning/Error states
		Warning,
		Success,
		CardBase, // Rule card background
		CardBaseHover, // Rule card hover background
		CardBorder, // Rule card default border
		PanelBackground,
		RaisedSurface,
		FooterSurface,
		SelectionFill,
		PrimaryButton,
		PrimaryButtonHover,
		SecondaryButton,
		SecondaryButtonHover,
		ButtonDisabled,

		// Tooltip field value colors
		TooltipBg, // Tooltip background
		TooltipLabel, // Tooltip label text
		TooltipActionId, // Action ID value
		TooltipUniqueId, // Unique ID value
		TooltipDoorId, // Door ID value
		TooltipDepotId, // Depot ID value
		TooltipTextValue, // Readable text (signs, books)
		TooltipTeleport, // Teleport destination
		TooltipWaypoint, // Waypoint name
		TooltipBodyText, // Description / general body text
		TooltipCountText, // Container item count text

		TooltipBorderWaypoint,
		TooltipBorderItem,
		TooltipBorderDoor,
		TooltipBorderTeleport,
		TooltipBorderText,
		TooltipBorderHouse,
		TooltipBorderZone,

		// Tooltip Window Chrome & Bevels
		TooltipWindowBg,
		TooltipWindowOutline,
		TooltipWindowBevelLight,
		TooltipWindowBevelDark,
		TooltipSlotBg,
		TooltipSlotBevelLight,
		TooltipSlotBevelDark,
		TooltipDividerLight,
		TooltipDividerDark,
		TooltipTextWellBg,
		TooltipTitleText,
		TooltipSubtitleText,

		// Brush Category Colors
		BrushCategoryGround,
		BrushCategoryWall,
		BrushCategoryWallDecoration,
		BrushCategoryDoor,
		BrushCategoryDoodad,
		BrushCategoryTable,
		BrushCategoryCarpet,
		BrushCategoryDefaultRaw
	};

	enum class Type {
		System = 0,
		Dark = 1,
		Light = 2
	};

	// At runtime, moves every open window to the new theme where the toolkit can re-theme native
	// windows; elsewhere (MSW) nothing changes until a restart (see docs/ui/theme-switching.md).
	static ThemeSwitchOutcome setType(Type type);
	// The requested theme (what is saved); the windows may still show another until a restart.
	static Type getType();
	// Whether the theme the open windows show is dark. Get() follows it, never the live system
	// value, so custom painting always matches the native controls.
	static bool IsDark();
	// The OS appearance changed (wxEVT_SYS_COLOUR_CHANGED): with Type::System, follow it.
	static void OnSystemAppearanceChanged();
	// Every role, in declaration order.
	static std::span<const Role> AllRoles();

	static wxColour Get(Role role);
	static Role GetBrushCategoryRole(const Brush* brush);
	static wxColour GetBrushColour(const Brush* brush) {
		return Get(GetBrushCategoryRole(brush));
	}

	static int Grid(int units) {
		return wxWindow::FromDIP(units * 4, nullptr);
	}

	static wxFont GetFont(int pointSize = 9, bool bold = false) {
		wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
		font.SetPointSize(wxWindow::FromDIP(pointSize, nullptr));
		if (bold) {
			font.MakeBold();
		}
		return font;
	}

private:
	// Moves open windows from the old resolved theme to the current one, if they differ.
	static void ApplyRuntimeChange(bool was_dark);

	static Type current_type;
	static bool applied_dark; // the resolved theme the open windows currently show
	static bool applied_known;
	static wxColour GetDark(Role role);
	static wxColour GetLight(Role role);
};

#endif
