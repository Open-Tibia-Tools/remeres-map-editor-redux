#ifndef RME_UI_THEME_RECOLOR_H_
#define RME_UI_THEME_RECOLOR_H_

#include "ui/theme_contrast.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

// Runtime theme switching (#1165). Windows that were coloured once at construction keep the old
// theme's colours. The switch maps every colour that was a role's colour in the old theme to that
// role's colour in the new theme. Pure: no wx, the Theme feeds it one pair per role.

struct ThemeColourPair {
	ThemeRgb from; // the role's colour in the theme being left
	ThemeRgb to; // the same role's colour in the theme being entered
};

class ThemeRecolorMap {
public:
	// The new colour for a colour of the old theme, or nothing when it was no role's colour.
	[[nodiscard]] std::optional<ThemeRgb> Map(ThemeRgb colour) const;
	// Old colours shared by roles whose new colours differ; each maps to its first role's colour.
	[[nodiscard]] std::span<const ThemeRgb> Ambiguous() const {
		return ambiguous_;
	}
	[[nodiscard]] std::size_t size() const {
		return entries_.size();
	}

	friend ThemeRecolorMap BuildThemeRecolorMap(std::span<const ThemeColourPair> pairs);

private:
	std::vector<ThemeColourPair> entries_;
	std::vector<ThemeRgb> ambiguous_;
};

// What a theme change does to the open windows. `was_dark`: what they show now; `now_dark`: what
// the requested theme resolves to; `can_switch_live`: whether the toolkit can re-theme existing
// native windows (wxWidgets 3.3 on MSW refuses once a top-level window exists, see wxApp::
// SetAppearance). Switching only part of the UI is what leaves it half dark, half light, so a
// change the toolkit cannot follow waits for a restart instead.
enum class ThemeSwitchOutcome { Applied, Unchanged, RestartRequired };
[[nodiscard]] ThemeSwitchOutcome DecideThemeSwitch(bool can_switch_live, bool was_dark, bool now_dark) noexcept;

// The appearance asked of the toolkit (wxApp::SetAppearance) for a chosen theme. Where native
// windows cannot follow an OS switch (`system_resolved_once`, MSW), System is resolved to Dark or
// Light: wx's System there is DarkMode_Auto, which lets windows created after an OS switch follow
// it while the open ones stay as they are.
enum class ThemeChoice { System, Dark, Light };
[[nodiscard]] ThemeChoice DecideToolkitAppearance(ThemeChoice choice, bool system_resolved_once, bool system_dark) noexcept;

// One entry per distinct old colour, in `pairs` order: the first pair for an old colour wins.
// Callers list the roles a window most likely uses first (backgrounds for background colours,
// text roles for text colours), so a shared colour such as the light theme's white follows the
// common role instead of staying light. A pair whose colour does not change is kept (mapping to
// itself is harmless); later pairs that disagree are recorded as ambiguous.
[[nodiscard]] ThemeRecolorMap BuildThemeRecolorMap(std::span<const ThemeColourPair> pairs);

#endif
