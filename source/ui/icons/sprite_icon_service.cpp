//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/icons/sprite_icon_service.h"
#include "app/main.h"
#include "app/settings.h"
#include "rendering/core/graphics.h"
#include "ui/icons/editor_icon.h"
#include "ui/icons/ui_sprite_factory.h"
#include "ui/icons/sprite_icon_bounds.h"
#include "util/sprite_fit.h"
#include <wx/dcmemory.h>
#include <algorithm>
#include <ranges>
#include <span>

namespace {

	// A square icon: the frame centred on the icon background, then scaled to
	// the asked size. With no frame (nothing composed) the icon is background
	// only, fallback_width x fallback_height big.
	wxBitmap IconFromFrame(const rme::ui::SpriteFrame& frame, int fallback_width, int fallback_height, SpriteSize size, bool rescale) {
		const int content_width = frame ? frame.width : fallback_width;
		const int content_height = frame ? frame.height : fallback_height;
		const int image_size = ComputeBoundedIconDimension(content_width, content_height);
		if (image_size <= 0) {
			return {};
		}
		// A 2x1 or 1x2 item sits in the middle of its square icon, not at the top left.
		const int centre_x = rme::ui::CenteredOffset(content_width, image_size);
		const int centre_y = rme::ui::CenteredOffset(content_height, image_size);

		const int bgshade = g_settings.getInteger(Config::ICON_BACKGROUND);
		const unsigned char r = (bgshade >> 16) & 0xFF;
		const unsigned char g = (bgshade >> 8) & 0xFF;
		const unsigned char b = bgshade & 0xFF;

		wxImage image(image_size, image_size);
		image.InitAlpha();
		unsigned char* rawData = image.GetData();
		unsigned char* rawAlpha = image.GetAlpha();
		if (!rawData || !rawAlpha) {
			return {};
		}
		const int count = image_size * image_size;
		std::span<unsigned char> rgb(rawData, static_cast<size_t>(count) * 3);
		std::span<unsigned char> alpha(rawAlpha, static_cast<size_t>(count));
		for (int i : std::views::iota(0, count)) {
			rgb[i * 3 + 0] = r;
			rgb[i * 3 + 1] = g;
			rgb[i * 3 + 2] = b;
		}
		std::ranges::fill(alpha, 255);

		if (frame) {
			const std::span<const uint8_t> pixels(frame.rgba.get(), frame.Bytes());
			for (int y = 0; y < frame.height; ++y) {
				const int dy = centre_y + y;
				if (dy < 0 || dy >= image_size) {
					continue;
				}
				for (int x = 0; x < frame.width; ++x) {
					const int dx = centre_x + x;
					if (dx < 0 || dx >= image_size) {
						continue;
					}
					const auto src = pixels.subspan((static_cast<size_t>(y) * frame.width + x) * 4, 4);
					const float a = src[3] / 255.0f;
					if (a <= 0.0f) {
						continue;
					}
					// The background is opaque, so a plain mix is source over.
					const auto dst = rgb.subspan((static_cast<size_t>(dy) * image_size + dx) * 3, 3);
					for (size_t c = 0; c < 3; ++c) {
						dst[c] = static_cast<unsigned char>(src[c] * a + dst[c] * (1.0f - a));
					}
				}
			}
		}

		// Now comes the resizing / antialiasing
		if (rescale
			&& (size == SPRITE_SIZE_16x16 || size == SPRITE_SIZE_64x64 || image.GetWidth() > SPRITE_PIXELS
				|| image.GetHeight() > SPRITE_PIXELS)) {
			int new_size = 32;
			if (size == SPRITE_SIZE_16x16) {
				new_size = 16;
			} else if (size == SPRITE_SIZE_64x64) {
				new_size = 64;
			}
			image.Rescale(new_size, new_size, wxIMAGE_QUALITY_HIGH);
		}

		return wxBitmap(image);
	}

} // namespace

wxBitmap SpriteIconService::Generate(GameSprite* sprite, SpriteSize size, bool rescale) {
	ASSERT(sprite->width >= 1 && sprite->height >= 1);

	// The same frame the NanoVG views draw (rme::ui::UiSpriteFactory).
	const auto layout_metrics = sprite->getPlainLayoutMetrics(-1, 0, 0, 0, 0);
	return IconFromFrame(rme::ui::UiSpriteFactory::GameSpriteFrame(*sprite, 0), layout_metrics.total_width, layout_metrics.total_height, size, rescale);
}

wxBitmap SpriteIconService::Generate(GameSprite* sprite, SpriteSize size, const Outfit& outfit, bool rescale, Direction direction) {
	ASSERT(sprite->width >= 1 && sprite->height >= 1);

	// The same frame the NanoVG views draw (rme::ui::UiSpriteFactory).
	return IconFromFrame(rme::ui::UiSpriteFactory::OutfitFrame(*sprite, outfit, direction, 0, 0), 0, 0, size, rescale);
}

void SpriteIconService::DrawTo(EditorIcon* icon, wxDC* dc, SpriteSize sz, int start_x, int start_y, int width, int height) {
	if (!icon || !dc) {
		return;
	}

	wxBitmap* bmp = icon->getBitmap(sz);
	if (bmp && bmp->IsOk()) {
		dc->DrawBitmap(*bmp, start_x, start_y, true);
	}
}

void SpriteIconService::DrawTo(Sprite* sprite, wxDC* dc, SpriteSize sz, int start_x, int start_y, int width, int height) {
	if (!sprite || !dc) {
		return;
	}

	const int sprite_dim = (sz == SPRITE_SIZE_64x64) ? 64 : (sz == SPRITE_SIZE_32x32 ? 32 : 16);
	int src_width = (width == -1) ? sprite_dim : width;
	int src_height = (height == -1) ? sprite_dim : height;

	if (auto* cs = dynamic_cast<CreatureSprite*>(sprite)) {
		if (cs->parent) {
			DrawTo(cs->parent, dc, sz, cs->outfit, start_x, start_y, width, height);
		}
		return;
	}

	if (auto* gs = dynamic_cast<GameSprite*>(sprite)) {
		wxBitmap bmp = Generate(gs, sz);
		if (bmp.IsOk()) {
			wxMemoryDC mdc(bmp);
			dc->StretchBlit(start_x, start_y, src_width, src_height, &mdc, 0, 0, bmp.GetWidth(), bmp.GetHeight(), wxCOPY, true);
		}
		return;
	}
}

void SpriteIconService::DrawTo(GameSprite* sprite, wxDC* dc, SpriteSize sz, const Outfit& outfit, int start_x, int start_y, int width, int height) {
	if (!sprite || !dc) {
		return;
	}

	const int sprite_dim = (sz == SPRITE_SIZE_64x64) ? 64 : (sz == SPRITE_SIZE_32x32 ? 32 : 16);
	int src_width = (width == -1) ? sprite_dim : width;
	int src_height = (height == -1) ? sprite_dim : height;

	wxBitmap bmp = Generate(sprite, sz, outfit);
	if (bmp.IsOk()) {
		wxMemoryDC mdc(bmp);
		dc->StretchBlit(start_x, start_y, src_width, src_height, &mdc, 0, 0, bmp.GetWidth(), bmp.GetHeight(), wxCOPY, true);
	}
}
