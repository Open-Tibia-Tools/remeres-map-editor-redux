//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_GROUND_BORDER_VARIANT_PICKER_H_
#define RME_UI_GROUND_BORDER_VARIANT_PICKER_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include <wx/gdicmn.h>

class GroundBrush;
class wxWindow;

namespace GroundBorderVariantPreview {

	// Item ids on the 3x3 tiles around one tile of `brush`, row by row, after bordering it with one
	// border set (nullopt: the default set). The eight neighbours get a lower ground without borders of
	// its own, so the outer borders show as they would on a map; that ground is left out of the result.
	// Empty when the brush places no ground item.
	struct Tiles {
		std::vector<std::vector<uint16_t>> items; // 9 entries: the centre's ground first, then the items
	};

	[[nodiscard]] Tiles Build(const GroundBrush& brush, std::optional<std::size_t> variant);

} // namespace GroundBorderVariantPreview

// A popup of the brush's border sets, Default first, each with a 3x3 preview. `on_selected` gets
// nullopt for Default or the variant index. Click or 1-9 picks; arrows move, Enter picks, Esc closes.
void ShowGroundBorderVariantPopup(
	wxWindow* parent,
	const wxPoint& screen_position,
	const GroundBrush& brush,
	std::optional<std::size_t> current,
	std::function<void(std::optional<std::size_t>)> on_selected
);

#endif
