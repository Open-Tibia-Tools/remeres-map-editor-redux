//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_PALETTE_CONTROLS_BRUSH_DECAY_CHECK_H_
#define RME_PALETTE_CONTROLS_BRUSH_DECAY_CHECK_H_

#include <cstdint>
#include <vector>

class Brush;
class ItemDefinitionView;
class wxWindow;

namespace rme::ui::palette {

	[[nodiscard]] bool ItemHasDecay(const ItemDefinitionView& def) noexcept;
	[[nodiscard]] bool BrushHasDecay(const Brush& brush, std::vector<uint16_t>& scratch);

	void RegisterDecayIndicatorTarget(wxWindow* window);
	void UnregisterDecayIndicatorTarget(wxWindow* window);
	void RefreshDecayIndicatorTargets();

} // namespace rme::ui::palette

#endif
