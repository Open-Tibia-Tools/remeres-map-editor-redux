#include "ui/theme_recolor.h"

#include <algorithm>

namespace {

	bool Same(ThemeRgb a, ThemeRgb b) {
		return a.r == b.r && a.g == b.g && a.b == b.b;
	}

} // namespace

ThemeSwitchOutcome DecideThemeSwitch(bool can_switch_live, bool was_dark, bool now_dark) noexcept {
	if (was_dark == now_dark) {
		return ThemeSwitchOutcome::Unchanged;
	}
	return can_switch_live ? ThemeSwitchOutcome::Applied : ThemeSwitchOutcome::RestartRequired;
}

ThemeChoice DecideToolkitAppearance(ThemeChoice choice, bool system_resolved_once, bool system_dark) noexcept {
	if (choice != ThemeChoice::System || !system_resolved_once) {
		return choice;
	}
	return system_dark ? ThemeChoice::Dark : ThemeChoice::Light;
}

std::optional<ThemeRgb> ThemeRecolorMap::Map(ThemeRgb colour) const {
	for (const ThemeColourPair& entry : entries_) {
		if (Same(entry.from, colour)) {
			return entry.to;
		}
	}
	return std::nullopt;
}

ThemeRecolorMap BuildThemeRecolorMap(std::span<const ThemeColourPair> pairs) {
	ThemeRecolorMap map;
	for (const ThemeColourPair& pair : pairs) {
		const auto existing = std::ranges::find_if(map.entries_, [&](const ThemeColourPair& e) { return Same(e.from, pair.from); });
		if (existing == map.entries_.end()) {
			map.entries_.push_back(pair);
			continue;
		}
		const bool recorded = std::ranges::any_of(map.ambiguous_, [&](ThemeRgb c) { return Same(c, pair.from); });
		if (!Same(existing->to, pair.to) && !recorded) {
			map.ambiguous_.push_back(pair.from);
		}
	}
	return map;
}
