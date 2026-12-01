#include "ui/managers/palette_layout_plan.h"

#include <algorithm>

std::vector<std::string> SplitPaletteLayout(std::string_view layout) {
	std::vector<std::string> entries;
	while (!layout.empty()) {
		const std::size_t separator = layout.find('|');
		const std::string_view entry = layout.substr(0, separator);
		if (!entry.empty()) {
			entries.emplace_back(entry);
		}
		if (separator == std::string_view::npos) {
			break;
		}
		layout.remove_prefix(separator + 1);
	}
	return entries;
}

std::vector<PaletteRestoreStep> PlanPaletteRestore(std::span<const std::string> saved_names, std::span<const std::string> existing_names) {
	std::vector<PaletteRestoreStep> steps(saved_names.size());
	std::vector<bool> claimed(existing_names.size(), false);

	for (std::size_t saved = 0; saved < saved_names.size(); ++saved) {
		steps[saved].saved_index = saved;
		if (saved_names[saved].empty()) {
			continue;
		}
		for (std::size_t existing = 0; existing < existing_names.size(); ++existing) {
			if (!claimed[existing] && existing_names[existing] == saved_names[saved]) {
				claimed[existing] = true;
				steps[saved].existing_palette = existing;
				break;
			}
		}
	}

	// A palette no saved pane names (for example one created while the client loaded) takes
	// the next unmatched saved pane, so a restore does not open a second palette beside it.
	const auto named_by_saved = [&](std::size_t existing) {
		return std::ranges::find(saved_names, existing_names[existing]) != saved_names.end();
	};
	std::size_t next_free = 0;
	for (PaletteRestoreStep& step : steps) {
		if (step.existing_palette) {
			continue;
		}
		while (next_free < existing_names.size() && (claimed[next_free] || named_by_saved(next_free))) {
			++next_free;
		}
		if (next_free < existing_names.size()) {
			claimed[next_free] = true;
			step.existing_palette = next_free;
		}
	}
	return steps;
}

std::string ResolveRestoredPaneName(std::string_view saved_name, std::string_view current_name, bool saved_name_taken) {
	if (saved_name.empty() || saved_name_taken) {
		return std::string(current_name);
	}
	return std::string(saved_name);
}

std::optional<PaletteLayoutSavePlan> PlanPaletteLayoutSave(std::span<const PaneVisibility> palettes) {
	if (palettes.empty()) {
		return std::nullopt;
	}
	PaletteLayoutSavePlan plan;
	for (std::size_t index = 0; index < palettes.size(); ++index) {
		if (palettes[index] == PaneVisibility::Shown) {
			plan.palettes.push_back(index);
		}
	}
	if (plan.palettes.empty()) {
		// Only the first (most recently active) one: palettes closed earlier stay closed.
		plan.show_hidden = true;
		plan.palettes.push_back(0);
	}
	return plan;
}

std::optional<PaneSize> HiddenPaneSaveSize(std::optional<PaneSize> last_shown, bool docked, bool maximized) noexcept {
	if (!last_shown || !docked || maximized) {
		return std::nullopt;
	}
	return last_shown;
}
