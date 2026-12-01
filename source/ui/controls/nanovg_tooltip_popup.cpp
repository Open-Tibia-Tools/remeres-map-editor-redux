//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"
#include "ui/controls/nanovg_tooltip_popup.h"

#include "app/settings.h"
#include "ui/theme.h"
#include "util/nanovg_canvas.h"

#include <nanovg.h>
#include <wx/display.h>
#include <wx/sizer.h>
#include <wx/weakref.h>

#include <algorithm>
#include <cstdlib>

namespace rme::ui::tooltip {

	namespace {
		constexpr int kOffsetDip = 16;
		constexpr int kWatchMs = 250;
	} // namespace

	wxPoint PlacePopupNearPointer(
		const wxSize& size,
		const wxPoint& screen_point,
		const wxRect& display_area,
		int offset
	) noexcept {
		const PopupOrigin origin = ComputePopupOrigin(
			size.x,
			size.y,
			screen_point.x,
			screen_point.y,
			display_area.GetLeft(),
			display_area.GetTop(),
			display_area.GetRight() + 1,
			display_area.GetBottom() + 1,
			offset
		);
		return wxPoint(origin.x, origin.y);
	}

	class NanoVGTooltipPopup::InnerCanvas final : public NanoVGCanvas {
	public:
		explicit InnerCanvas(NanoVGTooltipPopup& owner) :
			NanoVGCanvas(&owner, wxID_ANY, wxBORDER_NONE),
			owner_(owner) { }

		void SetRenderer(const INanoVGTooltipRenderer* renderer) {
			renderer_ = renderer;
		}

	protected:
		void OnNanoVGPaint(NVGcontext* vg, int width, int height) override {
			if (!renderer_ || !vg) {
				return;
			}
			const float dpi_scale = static_cast<float>(FromDIP(100)) / 100.0f;
			const wxSize exact = renderer_->MeasureWithNVG(vg, dpi_scale);
			if (std::abs(exact.x - width) > 2 || std::abs(exact.y - height) > 2) {
				owner_.SyncLayoutFromPaint(exact);
			}
			renderer_->Paint(vg, *this, width, height, dpi_scale);
		}

		wxSize DoGetBestClientSize() const override {
			return FromDIP(wxSize(220, 80));
		}

		bool IsPointerOver() const override {
			// The popup is positioned beside the cursor so it never covers it; while shown
			// for the hovered owner cell, treat it as hovered for On Hover UI animations.
			return IsShownOnScreen() && (!wxTheApp || wxTheApp->IsActive());
		}

	private:
		NanoVGTooltipPopup& owner_;
		const INanoVGTooltipRenderer* renderer_ = nullptr;
	};

	NanoVGTooltipPopup::NanoVGTooltipPopup(wxWindow* parent) :
		wxPopupWindow(parent, wxBORDER_NONE) {
		canvas_ = new InnerCanvas(*this);
		auto* sizer = new wxBoxSizer(wxVERTICAL);
		sizer->Add(canvas_, wxSizerFlags(1).Expand());
		SetSizer(sizer);
	}

	NanoVGTooltipPopup::~NanoVGTooltipPopup() {
		anim_timer_.Stop();
	}

	void NanoVGTooltipPopup::ShowAt(std::unique_ptr<INanoVGTooltipRenderer> renderer, const wxPoint& screen_point) {
		if (!renderer) {
			HideTip();
			return;
		}
		anim_timer_.Stop();
		anim_step_ = 0;
		++show_generation_;
		renderer_ = std::move(renderer);
		renderer_->SetAnimationStep(0);
		anchor_point_ = screen_point;
		canvas_->SetRenderer(renderer_.get());

		const float dpi_scale = static_cast<float>(FromDIP(100)) / 100.0f;
		NVGcontext* vg = canvas_->GetNVGContext();
		const wxSize size = vg ? renderer_->MeasureWithNVG(vg, dpi_scale) : renderer_->MeasurePrePaint(canvas_, dpi_scale);

		SetClientSize(size);
		canvas_->SetSize(size);

		wxPoint position(screen_point.x + FromDIP(kOffsetDip), screen_point.y + FromDIP(kOffsetDip));
		const int display_index = wxDisplay::GetFromPoint(screen_point);
		if (display_index != wxNOT_FOUND) {
			const wxRect area = wxDisplay(static_cast<unsigned int>(display_index)).GetClientArea();
			position = PlacePopupNearPointer(size, screen_point, area, FromDIP(kOffsetDip));
		}

		Move(position);
		if (!IsShown()) {
			Show();
		}
		canvas_->Refresh(false);
		const uint32_t anim_interval_ms = renderer_->AnimationIntervalMs();
		if (anim_interval_ms > 0) {
			anim_timer_.Start(static_cast<int>(anim_interval_ms));
		}
	}

	void NanoVGTooltipPopup::SyncLayoutFromPaint(const wxSize& measured_size) {
		if (measured_size.x <= 0 || measured_size.y <= 0 || !IsShown()) {
			return;
		}
		const wxSize target = measured_size;
		const uint64_t generation = show_generation_;
		wxWeakRef<NanoVGTooltipPopup> self(this);
		CallAfter([self, target, generation]() {
			if (!self || self->show_generation_ != generation || !self->IsShown() || !self->renderer_) {
				return;
			}
			if (self->GetClientSize() == target) {
				return;
			}
			self->SetClientSize(target);
			self->canvas_->SetSize(target);
			const int display_index = wxDisplay::GetFromPoint(self->anchor_point_);
			if (display_index != wxNOT_FOUND) {
				const wxRect area = wxDisplay(static_cast<unsigned int>(display_index)).GetClientArea();
				self->Move(PlacePopupNearPointer(target, self->anchor_point_, area, self->FromDIP(kOffsetDip)));
			}
			self->canvas_->Refresh(false);
		});
	}

	void NanoVGTooltipPopup::HideTip() {
		anim_timer_.Stop();
		anim_step_ = 0;
		++show_generation_;
		if (IsShown()) {
			Hide();
		}
		if (canvas_) {
			canvas_->SetRenderer(nullptr);
		}
		renderer_.reset();
	}

	void NanoVGTooltipPopup::OnAnimTimer() {
		if (!IsShown() || !renderer_ || !canvas_) {
			anim_timer_.Stop();
			return;
		}
		++anim_step_;
		renderer_->SetAnimationStep(anim_step_);
		canvas_->Refresh(false);
	}

	NanoVGTooltipController::NanoVGTooltipController(wxWindow* owner, HitTestFn hit_test, BuildRendererFn build_renderer) :
		owner_(owner),
		hit_test_(std::move(hit_test)),
		build_renderer_(std::move(build_renderer)) { }

	NanoVGTooltipController::~NanoVGTooltipController() {
		Hide();
		if (popup_) {
			popup_->Destroy();
			popup_ = nullptr;
		}
	}

	bool NanoVGTooltipController::IsEnabled() const {
		return g_settings.getBoolean(Config::PALETTE_TOOLTIP_ENABLED);
	}

	std::chrono::milliseconds NanoVGTooltipController::ConfiguredDelay() const {
		const int ms = std::clamp(g_settings.getInteger(Config::PALETTE_TOOLTIP_DELAY_MS), 100, 5000);
		return std::chrono::milliseconds(ms);
	}

	void NanoVGTooltipController::OnHoverIndex(int index) {
		if (!IsEnabled()) {
			delay_.Reset();
			Hide();
			return;
		}
		if (delay_.Hover(index, HoverDelay::Clock::now())) {
			Hide();
			if (index >= 0) {
				timer_.StartOnce(static_cast<int>(ConfiguredDelay().count()));
			}
		}
	}

	void NanoVGTooltipController::OnLeave() {
		delay_.Reset();
		Hide();
	}

	void NanoVGTooltipController::OnClick() {
		Hide();
		delay_.MarkShown();
	}

	void NanoVGTooltipController::OnWheel() {
		Hide();
		delay_.Reset();
	}

	void NanoVGTooltipController::OnShow(bool shown) {
		if (!shown) {
			delay_.Reset();
			Hide();
		}
	}

	void NanoVGTooltipController::OnListRebuilt() {
		delay_.Reset();
		Hide();
	}

	void NanoVGTooltipController::Hide() {
		timer_.Stop();
		shown_index_.reset();
		if (popup_) {
			popup_->HideTip();
		}
	}

	bool NanoVGTooltipController::IsPointerOverOwner(const wxPoint& pointer) const {
		return owner_ && owner_->IsShownOnScreen() && wxTheApp && wxTheApp->IsActive() && wxFindWindowAtPoint(pointer) == owner_;
	}

	void NanoVGTooltipController::OnTimer() {
		if (popup_ && popup_->IsShown()) {
			const wxPoint pointer = wxGetMousePosition();
			if (!IsEnabled() || !IsPointerOverOwner(pointer)) {
				delay_.Reset();
				Hide();
				return;
			}
			const int current_index = hit_test_ ? hit_test_(owner_->ScreenToClient(pointer)) : -1;
			if (!shown_index_.has_value() || current_index != *shown_index_) {
				delay_.Reset();
				Hide();
				if (current_index >= 0) {
					OnHoverIndex(current_index);
				}
			}
			return;
		}
		ShowDue();
	}

	void NanoVGTooltipController::ShowDue() {
		if (!IsEnabled() || !owner_ || !owner_->IsShownOnScreen()) {
			return;
		}
		const auto now = HoverDelay::Clock::now();
		const auto target_delay = ConfiguredDelay();
		const std::optional<int> due = delay_.Due(now, target_delay);
		if (!due) {
			if (const auto remaining = delay_.Remaining(now, target_delay); remaining > std::chrono::milliseconds::zero()) {
				timer_.StartOnce(static_cast<int>(remaining.count()) + 1);
			}
			return;
		}

		const int index = *due;
		const wxPoint pointer = wxGetMousePosition();
		const wxPoint client = owner_->ScreenToClient(pointer);
		if (!IsPointerOverOwner(pointer) || !hit_test_ || hit_test_(client) != index) {
			return;
		}

		auto renderer = build_renderer_ ? build_renderer_(index) : nullptr;
		if (!renderer) {
			return;
		}

		if (!popup_) {
			popup_ = new NanoVGTooltipPopup(owner_);
		}
		popup_->ShowAt(std::move(renderer), pointer);
		shown_index_ = index;
		delay_.MarkShown();
		timer_.Start(kWatchMs);
	}

} // namespace rme::ui::tooltip
