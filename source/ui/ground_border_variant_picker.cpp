//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "app/main.h"

#include "ui/ground_border_variant_picker.h"

#include "brushes/brush.h"
#include "brushes/ground/border_variant_choice.h"
#include "brushes/ground/ground_brush.h"
#include "game/item.h"
#include "map/basemap.h"
#include "map/tile.h"
#include "rendering/core/game_sprite.h"
#include "rendering/core/normal_image.h"
#include "ui/theme.h"

#include <wx/dcbuffer.h>
#include <wx/display.h>
#include <wx/panel.h>
#include <wx/popupwin.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>

#include <algorithm>
#include <format>
#include <memory>
#include <string>
#include <utility>

namespace GroundBorderVariantPreview {

	namespace {

		// A ground the brush borders onto: lower z-order, no borders of its own, not a friend either way.
		// The lowest such ground is taken, so the pick does not change with unrelated data.
		const GroundBrush* NeighbourGround(const GroundBrush& brush) {
			// friendOf only reads; it is not marked const.
			auto* self = const_cast<GroundBrush*>(&brush);
			const GroundBrush* best = nullptr;
			for (const auto& [name, candidate_brush] : g_brushes.getMap()) {
				auto* candidate = candidate_brush ? candidate_brush->as<GroundBrush>() : nullptr;
				if (!candidate || candidate == &brush || candidate->getZ() >= brush.getZ() || candidate->getPlacementItemId() == 0) {
					continue;
				}
				if (candidate->hasOuterBorder() || candidate->hasInnerBorder() || candidate->hasOuterZilchBorder()
					|| candidate->hasInnerZilchBorder()) {
					continue;
				}
				if (candidate->friendOf(self) || self->friendOf(candidate)) {
					continue;
				}
				if (!best || candidate->getZ() < best->getZ()) {
					best = candidate;
				}
			}
			return best;
		}

	} // namespace

	Tiles Build(const GroundBrush& brush, std::optional<std::size_t> variant) {
		constexpr int Origin = 100;
		constexpr int Floor = 7;
		Tiles tiles;
		const uint16_t ground_id = brush.getPlacementItemId();
		if (ground_id == 0) {
			return tiles;
		}
		BaseMap map;
		for (int y = 0; y < 3; ++y) {
			for (int x = 0; x < 3; ++x) {
				map.createTile(Origin + x, Origin + y, Floor);
			}
		}
		std::unique_ptr<Item> ground = Item::Create(ground_id);
		if (!ground) {
			return tiles;
		}
		map.getTile(Origin + 1, Origin + 1, Floor)->setGround(std::move(ground));
		if (const GroundBrush* neighbour = NeighbourGround(brush)) {
			for (int index = 0; index < 9; ++index) {
				if (index != 4) {
					map.getTile(Origin + index % 3, Origin + index / 3, Floor)->setGround(Item::Create(neighbour->getPlacementItemId()));
				}
			}
		}

		const GroundBorderVariantSelection selection { &brush, variant };
		for (int y = 0; y < 3; ++y) {
			for (int x = 0; x < 3; ++x) {
				GroundBrush::doBorders(&map, map.getTile(Origin + x, Origin + y, Floor), &selection);
			}
		}

		for (int y = 0; y < 3; ++y) {
			for (int x = 0; x < 3; ++x) {
				const Tile* tile = map.getTile(Origin + x, Origin + y, Floor);
				std::vector<uint16_t>& ids = tiles.items.emplace_back();
				if (tile->ground && x == 1 && y == 1) {
					ids.push_back(tile->ground->getID());
				}
				for (const auto& item : tile->items) {
					ids.push_back(item->getID());
				}
			}
		}
		return tiles;
	}

} // namespace GroundBorderVariantPreview

namespace {

	constexpr int PreviewTile = 32;
	constexpr int PreviewGrid = 3 * PreviewTile;
	constexpr int MaxColumns = 4;

	struct Entry {
		std::optional<std::size_t> value;
		wxString label;
		wxBitmap preview;
	};

	// Blends one item's sprite (all parts and layers, first frame and pattern) into the preview, anchored at the
	// bottom right of its tile as on the map. The icon service is not used: it paints its own icon background
	// under the sprite, which would cover the tile cells.
	void BlendItemSprite(wxImage& image, uint16_t item_id, int tile_x, int tile_y) {
		const std::unique_ptr<Item> item = Item::Create(item_id);
		GameSprite* sprite = item ? item->getSprite() : nullptr;
		if (!sprite) {
			return;
		}
		const auto [offset_x, offset_y] = sprite->getDrawOffset();
		unsigned char* rgb = image.GetData();
		const int image_width = image.GetWidth();
		const int image_height = image.GetHeight();
		for (int layer = 0; layer < sprite->layers; ++layer) {
			for (int cx = 0; cx < sprite->width; ++cx) {
				for (int cy = 0; cy < sprite->height; ++cy) {
					const std::size_t index = sprite->getIndex(cx, cy, layer, 0, 0, 0, 0);
					if (index >= sprite->spriteList.size() || !sprite->spriteList[index]) {
						continue;
					}
					NormalImage* part = sprite->spriteList[index];
					const std::unique_ptr<uint8_t[]> rgba = part->getRGBAData(); // loads the part and its size first
					if (!rgba) {
						continue;
					}
					const ImageDimensions size = part->getDimensions();
					const int left = tile_x + PreviewTile - size.width - cx * PreviewTile - offset_x;
					const int top = tile_y + PreviewTile - size.height - cy * PreviewTile - offset_y;
					for (int py = 0; py < size.height; ++py) {
						const int y = top + py;
						if (y < 0 || y >= image_height) {
							continue;
						}
						for (int px = 0; px < size.width; ++px) {
							const int x = left + px;
							const uint8_t* src = &rgba[(static_cast<std::size_t>(py) * size.width + px) * 4];
							if (x < 0 || x >= image_width || src[3] == 0) {
								continue;
							}
							unsigned char* dst = &rgb[(static_cast<std::size_t>(y) * image_width + x) * 3];
							for (int channel = 0; channel < 3; ++channel) {
								dst[channel] = static_cast<unsigned char>((src[channel] * src[3] + dst[channel] * (255 - src[3])) / 255);
							}
						}
					}
				}
			}
		}
	}

	// `size`: the preview's side in pixels; tiles are composed at 32 px and scaled with nearest
	// neighbour so sprites stay sharp.
	wxBitmap RenderPreview(const GroundBorderVariantPreview::Tiles& tiles, int size) {
		wxImage image(PreviewGrid, PreviewGrid);
		const wxColour border = Theme::Get(Theme::Role::Border);
		for (int index = 0; index < 9; ++index) {
			const int x = (index % 3) * PreviewTile;
			const int y = (index / 3) * PreviewTile;
			const wxColour cell = (index % 2 == 0) ? Theme::Get(Theme::Role::Surface) : Theme::Get(Theme::Role::RaisedSurface);
			image.SetRGB(wxRect(x, y, PreviewTile, PreviewTile), border.Red(), border.Green(), border.Blue());
			image.SetRGB(wxRect(x + 1, y + 1, PreviewTile - 2, PreviewTile - 2), cell.Red(), cell.Green(), cell.Blue());
		}
		for (int index = 0; index < 9 && static_cast<std::size_t>(index) < tiles.items.size(); ++index) {
			for (const uint16_t id : tiles.items[static_cast<std::size_t>(index)]) {
				BlendItemSprite(image, id, (index % 3) * PreviewTile, (index / 3) * PreviewTile);
			}
		}
		if (size > 0 && size != PreviewGrid) {
			image.Rescale(size, size, wxIMAGE_QUALITY_NEAREST);
		}
		return wxBitmap(image);
	}

	std::vector<Entry> BuildEntries(const GroundBrush& brush, int preview_size) {
		std::vector<Entry> entries;
		const auto preview = [&](std::optional<std::size_t> variant) {
			return RenderPreview(GroundBorderVariantPreview::Build(brush, variant), preview_size);
		};
		entries.push_back({ std::nullopt, "Default", preview(std::nullopt) });
		const auto& variants = brush.getBorderVariants();
		for (std::size_t index = 0; index < variants.size(); ++index) {
			entries.push_back({ index, wxString::FromUTF8(variants[index].name), preview(index) });
		}
		return entries;
	}

	// Cards with a preview and a "n. name" label; the selected card is outlined in the accent colour.
	class ChoicePanel final : public wxPanel {
	public:
		ChoicePanel(wxWindow* parent, std::vector<Entry> entries, std::optional<std::size_t> current) :
			wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxWANTS_CHARS),
			entries_(std::move(entries)) {
			for (std::size_t index = 0; index < entries_.size(); ++index) {
				if (entries_[index].value == current) {
					selection_ = static_cast<int>(index);
				}
			}
			columns_ = std::clamp(static_cast<int>(entries_.size()), 1, MaxColumns);
			preview_size_ = FromDIP(PreviewGrid);
			card_width_ = preview_size_ + FromDIP(16);
			card_height_ = preview_size_ + FromDIP(36);
			const int rows = (static_cast<int>(entries_.size()) + columns_ - 1) / columns_;
			SetInitialSize(wxSize(columns_ * card_width_ + FromDIP(8), rows * card_height_ + FromDIP(8)));
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			Bind(wxEVT_PAINT, &ChoicePanel::OnPaint, this);
			Bind(wxEVT_LEFT_DOWN, &ChoicePanel::OnLeftDown, this);
		}

		[[nodiscard]] int Count() const {
			return static_cast<int>(entries_.size());
		}
		[[nodiscard]] int Selection() const {
			return selection_;
		}
		[[nodiscard]] std::optional<std::size_t> Value(int index) const {
			return entries_[static_cast<std::size_t>(index)].value;
		}
		void MoveSelection(int delta) {
			if (!entries_.empty()) {
				selection_ = std::clamp(selection_ + delta, 0, Count() - 1);
				Refresh(false);
				if (selection_changed_) {
					selection_changed_(selection_);
				}
			}
		}
		void SetActivateHandler(std::function<void(int)> handler) {
			activate_ = std::move(handler);
		}
		// Called after the keyboard moved the selection (the popup scrolls the card into view).
		void SetSelectionChangedHandler(std::function<void(int)> handler) {
			selection_changed_ = std::move(handler);
		}

		[[nodiscard]] wxRect CardRect(int index) const {
			const int x = FromDIP(4) + (index % columns_) * card_width_;
			const int y = FromDIP(4) + (index / columns_) * card_height_;
			return wxRect(x, y, card_width_, card_height_);
		}

		void OnPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			dc.SetBackground(wxBrush(Theme::Get(Theme::Role::Surface)));
			dc.Clear();
			dc.SetFont(Theme::GetFont(9));
			for (int index = 0; index < Count(); ++index) {
				const wxRect card = CardRect(index);
				const bool selected = index == selection_;
				const wxColour outline = selected ? Theme::Get(Theme::Role::Accent) : Theme::Get(Theme::Role::CardBorder);
				dc.SetPen(wxPen(outline, selected ? FromDIP(2) : 1));
				dc.SetBrush(wxBrush(selected ? Theme::Get(Theme::Role::SelectionFill) : Theme::Get(Theme::Role::CardBase)));
				wxRect background = card;
				background.Deflate(FromDIP(3));
				dc.DrawRoundedRectangle(background, FromDIP(5));
				const wxBitmap& preview = entries_[static_cast<std::size_t>(index)].preview;
				dc.DrawBitmap(preview, card.x + (card.width - preview.GetWidth()) / 2, card.y + FromDIP(7), true);
				dc.SetTextForeground(Theme::Get(Theme::Role::Text));
				const wxString label = wxString::FromUTF8(std::format("{}. ", index + 1)) + entries_[static_cast<std::size_t>(index)].label;
				const wxRect label_rect(card.x + FromDIP(5), card.y + FromDIP(10) + preview_size_, card.width - FromDIP(10), FromDIP(20));
				dc.DrawLabel(label, label_rect, wxALIGN_CENTER);
			}
		}

		void OnLeftDown(wxMouseEvent& event) {
			for (int index = 0; index < Count(); ++index) {
				if (CardRect(index).Contains(event.GetPosition())) {
					selection_ = index;
					Refresh(false);
					if (activate_) {
						activate_(index);
					}
					return;
				}
			}
		}

		std::vector<Entry> entries_;
		std::function<void(int)> activate_;
		std::function<void(int)> selection_changed_;
		int selection_ = 0;
		int columns_ = 1;
		int preview_size_ = 0;
		int card_width_ = 0;
		int card_height_ = 0;
	};

	class VariantPopup final : public wxPopupTransientWindow {
	public:
		VariantPopup(
			wxWindow* parent,
			std::vector<Entry> entries,
			std::optional<std::size_t> current,
			std::function<void(std::optional<std::size_t>)> on_selected
		) :
			wxPopupTransientWindow(parent, wxBORDER_SIMPLE | wxPU_CONTAINS_CONTROLS),
			on_selected_(std::move(on_selected)) {
			// Many sets would not fit on screen: the cards scroll inside at most 3/4 of the display.
			scroller_ = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
			choices_ = new ChoicePanel(scroller_, std::move(entries), current);
			choices_->SetActivateHandler([this](int index) { Select(index); });
			choices_->SetSelectionChangedHandler([this](int index) { ScrollToCard(index); });
			auto* content = new wxBoxSizer(wxVERTICAL);
			content->Add(choices_);
			scroller_->SetSizer(content);
			scroller_->SetScrollRate(0, FromDIP(16));

			const wxSize full = choices_->GetBestSize();
			const int display = wxDisplay::GetFromWindow(parent);
			const wxRect area = wxDisplay(display == wxNOT_FOUND ? 0u : static_cast<unsigned>(display)).GetClientArea();
			const int max_height = area.height * 3 / 4;
			const int scrollbar = full.y > max_height ? wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, this) : 0;
			scroller_->SetMinSize(wxSize(full.x + scrollbar, std::min(full.y, max_height)));

			auto* layout = new wxBoxSizer(wxVERTICAL);
			layout->Add(scroller_, 0, wxALL, FromDIP(2));
			SetSizerAndFit(layout);
			Bind(wxEVT_CHAR_HOOK, &VariantPopup::OnCharHook, this);
		}

		void Open(const wxPoint& screen_position) {
			Position(screen_position, wxSize(0, 0));
			Popup(choices_);
			choices_->SetFocus();
			ScrollToCard(choices_->Selection());
		}

	protected:
		void OnDismiss() override {
			Close();
		}

	private:
		// Scrolls just enough to show the card whole.
		void ScrollToCard(int index) {
			if (index < 0 || index >= choices_->Count()) {
				return;
			}
			int unit = 1;
			scroller_->GetScrollPixelsPerUnit(nullptr, &unit);
			unit = std::max(unit, 1);
			const wxRect card = choices_->CardRect(index);
			const int top = scroller_->GetViewStart().y * unit;
			const int height = scroller_->GetClientSize().y;
			if (card.y < top) {
				scroller_->Scroll(-1, card.y / unit);
			} else if (card.GetBottom() >= top + height) {
				scroller_->Scroll(-1, (card.GetBottom() - height) / unit + 1);
			}
		}

		void Close() {
			if (!closing_) {
				closing_ = true;
				Destroy();
			}
		}

		void Select(int index) {
			if (closing_ || index < 0 || index >= choices_->Count()) {
				return;
			}
			const std::optional<std::size_t> value = choices_->Value(index);
			auto on_selected = std::move(on_selected_);
			closing_ = true;
			Dismiss();
			Destroy();
			if (on_selected) {
				on_selected(value);
			}
		}

		void OnCharHook(wxKeyEvent& event) {
			const int key = event.GetKeyCode();
			if (key >= '1' && key <= '9') {
				Select(key - '1');
			} else if (key >= WXK_NUMPAD1 && key <= WXK_NUMPAD9) {
				Select(key - WXK_NUMPAD1);
			} else if (key == WXK_LEFT || key == WXK_UP) {
				choices_->MoveSelection(-1);
			} else if (key == WXK_RIGHT || key == WXK_DOWN) {
				choices_->MoveSelection(1);
			} else if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
				Select(choices_->Selection());
			} else if (key == WXK_ESCAPE) {
				Dismiss();
				Close();
			} else {
				event.Skip();
			}
		}

		wxScrolledWindow* scroller_ = nullptr;
		ChoicePanel* choices_ = nullptr;
		std::function<void(std::optional<std::size_t>)> on_selected_;
		bool closing_ = false;
	};

} // namespace

void ShowGroundBorderVariantPopup(
	wxWindow* parent,
	const wxPoint& screen_position,
	const GroundBrush& brush,
	std::optional<std::size_t> current,
	std::function<void(std::optional<std::size_t>)> on_selected
) {
	auto* popup = new VariantPopup(parent, BuildEntries(brush, parent->FromDIP(PreviewGrid)), current, std::move(on_selected));
	popup->Open(screen_position);
}
