//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_CONTROLS_NANOVG_TOOLTIP_POPUP_H_
#define RME_UI_CONTROLS_NANOVG_TOOLTIP_POPUP_H_

#include "ui/controls/hover_delay.h"

#include <wx/popupwin.h>
#include <wx/timer.h>
#include <wx/weakref.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

struct NVGcontext;
class NanoVGCanvas;

namespace rme::ui::tooltip {

	// Pure popup placement helper: places `size` `offset` px below-right of `screen_point`,
	// flipping left/up on display edges and never covering `screen_point` when space allows.
	[[nodiscard]] wxPoint PlacePopupNearPointer(
		const wxSize& size,
		const wxPoint& screen_point,
		const wxRect& display_area,
		int offset
	) noexcept;

	// Abstract renderer drawn inside a NanoVGTooltipPopup.
	class INanoVGTooltipRenderer {
	public:
		virtual ~INanoVGTooltipRenderer() = default;

		[[nodiscard]] virtual wxSize MeasurePrePaint(wxWindow* reference, float dpi_scale) const = 0;
		[[nodiscard]] virtual wxSize MeasureWithNVG(NVGcontext* vg, float dpi_scale) const = 0;
		[[nodiscard]] virtual uint32_t AnimationIntervalMs() const { return 0; }
		virtual void SetAnimationStep(uint32_t /*step*/) { }
		virtual void Paint(NVGcontext* vg, NanoVGCanvas& canvas, int width, int height, float dpi_scale) const = 0;
	};

	// Floating, non-focusing wxPopupWindow hosting a borderless, scroll-free NanoVGCanvas.
	class NanoVGTooltipPopup : public wxPopupWindow {
	public:
		explicit NanoVGTooltipPopup(wxWindow* parent);
		~NanoVGTooltipPopup() override;

		void ShowAt(std::unique_ptr<INanoVGTooltipRenderer> renderer, const wxPoint& screen_point);
		void HideTip();

		// Called by the inner NanoVGCanvas during paint if exact NVG bounds require resizing.
		void SyncLayoutFromPaint(const wxSize& measured_size);

	private:
		class InnerCanvas;
		class AnimTimer final : public wxTimer {
		public:
			explicit AnimTimer(NanoVGTooltipPopup& popup) :
				popup_(popup) { }
			void Notify() override {
				popup_.OnAnimTimer();
			}

		private:
			NanoVGTooltipPopup& popup_;
		};

		void OnAnimTimer();

		InnerCanvas* canvas_ = nullptr;
		std::unique_ptr<INanoVGTooltipRenderer> renderer_;
		wxPoint anchor_point_;
		AnimTimer anim_timer_ { *this };
		uint32_t anim_step_ = 0;
		uint64_t show_generation_ = 0;
	};

	// Reusable hover-delay & lifecycle controller driving a NanoVGTooltipPopup for any grid/control.
	class NanoVGTooltipController {
	public:
		using HitTestFn = std::function<int(const wxPoint& client_pos)>;
		using BuildRendererFn = std::function<std::unique_ptr<INanoVGTooltipRenderer>(int index)>;

		NanoVGTooltipController(wxWindow* owner, HitTestFn hit_test, BuildRendererFn build_renderer);
		~NanoVGTooltipController();

		NanoVGTooltipController(const NanoVGTooltipController&) = delete;
		NanoVGTooltipController& operator=(const NanoVGTooltipController&) = delete;

		void OnHoverIndex(int index);
		void OnLeave();
		void OnClick();
		void OnWheel();
		void OnShow(bool shown);
		void OnListRebuilt();
		void Hide();

	private:
		class TooltipTimer : public wxTimer {
		public:
			explicit TooltipTimer(NanoVGTooltipController& controller) :
				controller_(controller) { }
			void Notify() override {
				controller_.OnTimer();
			}

		private:
			NanoVGTooltipController& controller_;
		};

		[[nodiscard]] bool IsPointerOverOwner(const wxPoint& pointer) const;
		[[nodiscard]] bool IsEnabled() const;
		[[nodiscard]] std::chrono::milliseconds ConfiguredDelay() const;
		void OnTimer();
		void ShowDue();

		wxWindow* owner_ = nullptr;
		HitTestFn hit_test_;
		BuildRendererFn build_renderer_;
		HoverDelay delay_;
		TooltipTimer timer_ { *this };
		std::optional<int> shown_index_;
		// Child of owner_: destroyed with owner_, tracked via wxWeakRef to prevent dangling.
		wxWeakRef<NanoVGTooltipPopup> popup_;
	};

} // namespace rme::ui::tooltip

#endif
