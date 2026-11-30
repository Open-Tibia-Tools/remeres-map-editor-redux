//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#include "ui/icons/sprite_icon_service.h"
#include "app/main.h"
#include "app/settings.h"
#include "rendering/core/graphics.h"
#include "ui/icons/editor_icon.h"
#include "ui/icons/outfit_composite.h"
#include "ui/icons/sprite_icon_bounds.h"
#include "util/sprite_fit.h"
#include <wx/dcmemory.h>
#include <algorithm>
#include <ranges>
#include <span>

wxBitmap SpriteIconService::Generate(GameSprite* sprite, SpriteSize size, bool rescale) {
	ASSERT(sprite->width >= 1 && sprite->height >= 1);

	const int bgshade = g_settings.getInteger(Config::ICON_BACKGROUND);

	const auto layout_metrics = sprite->getPlainLayoutMetrics(-1, 0, 0, 0, 0);
    int image_size = ComputeBoundedIconDimension(layout_metrics.total_width, layout_metrics.total_height);
    if (image_size <= 0) {
        return {};
    }
    // A 2x1 or 1x2 item sits in the middle of its square icon, not at the top left.
    const int centre_x = rme::ui::CenteredOffset(layout_metrics.total_width, image_size);
    const int centre_y = rme::ui::CenteredOffset(layout_metrics.total_height, image_size);
    wxImage image(image_size, image_size);
    image.Create(image_size, image_size);
    image.InitAlpha();

    unsigned char r = (bgshade >> 16) & 0xFF;
    unsigned char g = (bgshade >> 8) & 0xFF;
    unsigned char b = bgshade & 0xFF;
    unsigned char* rawData = image.GetData();
    unsigned char* rawAlpha = image.GetAlpha();
    if (!rawData || !rawAlpha) {
        return {};
    }
    int count = image_size * image_size;

    std::span<unsigned char> bgData(rawData, static_cast<size_t>(count) * 3);
    std::span<unsigned char> alphaData(rawAlpha, count);

    for (int i : std::views::iota(0, count)) {
        bgData[i * 3 + 0] = r;
        bgData[i * 3 + 1] = g;
        bgData[i * 3 + 2] = b;
    }
    std::ranges::fill(alphaData, 255);

    for (uint8_t l = 0; l < sprite->layers; l++) {
        for (uint8_t w = 0; w < sprite->width; w++) {
            for (uint8_t h = 0; h < sprite->height; h++) {
                const int i = sprite->getIndex(w, h, l, 0, 0, 0, 0);
                std::unique_ptr<uint8_t[]> data = sprite->spriteList[i]->getRGBData();
                if (data) {
                    const auto dimensions = sprite->spriteList[i]->getDimensions();
                    wxImage img(dimensions.width, dimensions.height, data.get(), true);
                    img.SetMaskColour(0xFF, 0x00, 0xFF);
                    int x_offset = 0;
                    for (int column = w + 1; column < layout_metrics.num_columns; ++column) {
                        x_offset += layout_metrics.column_widths[column];
                    }
                    int y_offset = 0;
                    for (int row = h + 1; row < layout_metrics.num_rows; ++row) {
                        y_offset += layout_metrics.row_heights[row];
                    }
                    image.Paste(img, centre_x + x_offset, centre_y + y_offset);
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

wxBitmap SpriteIconService::Generate(GameSprite* sprite, SpriteSize size, const Outfit& outfit, bool rescale, Direction direction) {
	ASSERT(sprite->width >= 1 && sprite->height >= 1);

	// The same composition the NanoVG views draw (rme::ui::ComposeOutfit),
	// laid on the icon background and centred in the square icon.
	const auto composite = rme::ui::ComposeOutfit(*sprite, outfit, direction);
	if (!composite) {
		return {};
	}
	const int image_size = ComputeBoundedIconDimension(composite.width, composite.height);
	if (image_size <= 0) {
		return {};
	}
	const int centre_x = rme::ui::CenteredOffset(composite.width, image_size);
	const int centre_y = rme::ui::CenteredOffset(composite.height, image_size);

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

	for (int y = 0; y < composite.height; ++y) {
		const int dy = centre_y + y;
		if (dy < 0 || dy >= image_size) {
			continue;
		}
		for (int x = 0; x < composite.width; ++x) {
			const int dx = centre_x + x;
			if (dx < 0 || dx >= image_size) {
				continue;
			}
			const uint8_t* src = composite.rgba.get() + (static_cast<size_t>(y) * composite.width + x) * 4;
			const float a = src[3] / 255.0f;
			if (a <= 0.0f) {
				continue;
			}
			unsigned char* dst = rawData + (static_cast<size_t>(dy) * image_size + dx) * 3;
			dst[0] = static_cast<unsigned char>(src[0] * a + dst[0] * (1.0f - a));
			dst[1] = static_cast<unsigned char>(src[1] * a + dst[1] * (1.0f - a));
			dst[2] = static_cast<unsigned char>(src[2] * a + dst[2] * (1.0f - a));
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
