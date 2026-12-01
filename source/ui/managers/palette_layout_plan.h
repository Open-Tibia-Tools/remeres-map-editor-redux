#ifndef RME_UI_MANAGERS_PALETTE_LAYOUT_PLAN_H_
#define RME_UI_MANAGERS_PALETTE_LAYOUT_PLAN_H_

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Pure decisions behind saving and restoring the palette panes (Config::PALETTE_LAYOUT).
// LayoutManager / PaletteManager apply them to wxAUI.

// The pane info strings of Config::PALETTE_LAYOUT ("info|info|"), without empty entries.
[[nodiscard]] std::vector<std::string> SplitPaletteLayout(std::string_view layout);

struct PaletteRestoreStep {
	std::size_t saved_index = 0; // entry in the saved layout
	std::optional<std::size_t> existing_palette; // palette to reuse; std::nullopt creates a new one

	bool operator==(const PaletteRestoreStep&) const = default;
};

// One step per saved pane, in saved order. A saved pane goes to the existing palette with the
// same pane name (the palette list is reordered by activation, so its order means nothing),
// otherwise to the next existing palette no saved pane names, otherwise to a new palette.
[[nodiscard]] std::vector<PaletteRestoreStep> PlanPaletteRestore(std::span<const std::string> saved_names, std::span<const std::string> existing_names);

// The name a pane gets when saved info is applied to it: the saved name, unless it is empty or
// another pane already has it (wxAUI asserts on duplicate pane names); then the current name.
[[nodiscard]] std::string ResolveRestoredPaneName(std::string_view saved_name, std::string_view current_name, bool saved_name_taken);

enum class PaneVisibility {
	Shown,
	Hidden,
};

struct PaletteLayoutSavePlan {
	std::vector<std::size_t> palettes; // palettes written to the layout, in this order
	bool show_hidden = false; // every palette is hidden: save the first one shown, at its last size

	bool operator==(const PaletteLayoutSavePlan&) const = default;
};

struct PaneSize {
	int width = 0;
	int height = 0;

	bool operator==(const PaneSize&) const = default;
};

// The size a palette pane had the last time it was shown. Saving a hidden palette uses it, so it
// never depends on the size of a hidden window; resizes while the pane is hidden are ignored.
class LastShownPaneSize {
public:
	void OnResize(bool shown_on_screen, PaneSize size) noexcept {
		if (shown_on_screen && size.width > 0 && size.height > 0) {
			value_ = size;
		}
	}
	[[nodiscard]] std::optional<PaneSize> Get() const noexcept {
		return value_;
	}

private:
	std::optional<PaneSize> value_;
};

// The best size a hidden palette is saved with (PaletteLayoutSavePlan::show_hidden): the size it
// had while shown, for a docked, not maximized pane. std::nullopt keeps the pane's own best size.
[[nodiscard]] std::optional<PaneSize> HiddenPaneSaveSize(std::optional<PaneSize> last_shown, bool docked, bool maximized) noexcept;

// The shown palettes, in list order. If every palette is hidden, only the first one (the most
// recently active; shown on the next start at the size it had when hidden), so palettes closed
// earlier do not come back. std::nullopt without palettes: the saved layout is kept.
[[nodiscard]] std::optional<PaletteLayoutSavePlan> PlanPaletteLayoutSave(std::span<const PaneVisibility> palettes);

#endif
