// SPDX-License-Identifier: MIT
#ifndef RME_UI_CONTROLS_OUTFIT_VIEW_H_
#define RME_UI_CONTROLS_OUTFIT_VIEW_H_

#include "app/main.h"
#include "game/creature.h"
#include "game/outfit.h"
#include "util/nanovg_canvas.h"

#include <string>
#include <string_view>

// One creature outfit, fitted and centred in the view, from the shared UI
// sprite factory. The whole view is one cell: it animates under the pointer
// (or always) as Show > UI Tile Animation says.
class OutfitView : public NanoVGCanvas {
public:
	OutfitView(wxWindow* parent, const wxSize& size, long style = 0);

	void SetOutfit(const Outfit& outfit);
	[[nodiscard]] const Outfit& GetOutfit() const {
		return m_outfit;
	}

	void SetDirection(Direction direction);
	[[nodiscard]] Direction GetDirection() const {
		return m_direction;
	}

	/// Share of the view the outfit fills, 0 to 1 (1 by default).
	void SetFillRatio(float ratio);

	/// Shown when the look type has no sprite; an asset path such as ICON_DRAGON.
	void SetFallbackIcon(std::string_view asset_path);

protected:
	void OnNanoVGPaint(NVGcontext* vg, int width, int height) override;
	wxSize DoGetBestClientSize() const override;

private:
	Outfit m_outfit;
	Direction m_direction = SOUTH;
	float m_fillRatio = 1.0f;
	std::string m_fallbackIcon;
	wxSize m_bestSize;
};

#endif
