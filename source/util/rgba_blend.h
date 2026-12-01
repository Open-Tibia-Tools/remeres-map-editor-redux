// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_RGBA_BLEND_H_
#define RME_UTIL_RGBA_BLEND_H_

#include <cstdint>
#include <span>

namespace rme::ui {

	/// Lays one straight-alpha RGBA pixel over another ("source over"), keeping
	/// the result straight alpha: a half-transparent pixel over a transparent one
	/// keeps its colour, and two half-transparent pixels add up their coverage.
	constexpr void BlendPixelOver(std::span<uint8_t, 4> dst, std::span<const uint8_t, 4> src) noexcept {
		const int src_a = src[3];
		if (src_a == 0) {
			return;
		}
		const int dst_a = dst[3];
		if (src_a == 255 || dst_a == 0) {
			dst[0] = src[0];
			dst[1] = src[1];
			dst[2] = src[2];
			dst[3] = src[3];
			return;
		}
		// Coverage in 0..255*255: source plus what the destination adds under it.
		const int src_cover = src_a * 255;
		const int dst_cover = dst_a * (255 - src_a);
		const int out_cover = src_cover + dst_cover;
		for (int c = 0; c < 3; ++c) {
			dst[c] = static_cast<uint8_t>((src[c] * src_cover + dst[c] * dst_cover + out_cover / 2) / out_cover);
		}
		dst[3] = static_cast<uint8_t>((out_cover + 127) / 255);
	}

	/// Blends a src_w x src_h RGBA image onto a dst_w x dst_h one at (at_x, at_y);
	/// pixels outside the destination are clipped.
	constexpr void BlendImageOver(std::span<uint8_t> dst, int dst_w, int dst_h, std::span<const uint8_t> src, int src_w, int src_h, int at_x, int at_y) noexcept {
		for (int sy = 0; sy < src_h; ++sy) {
			const int dy = at_y + sy;
			if (dy < 0 || dy >= dst_h) {
				continue;
			}
			for (int sx = 0; sx < src_w; ++sx) {
				const int dx = at_x + sx;
				if (dx < 0 || dx >= dst_w) {
					continue;
				}
				const size_t src_index = (static_cast<size_t>(sy) * src_w + sx) * 4;
				const size_t dst_index = (static_cast<size_t>(dy) * dst_w + dx) * 4;
				BlendPixelOver(dst.subspan(dst_index).first<4>(), src.subspan(src_index).first<4>());
			}
		}
	}

} // namespace rme::ui

#endif
