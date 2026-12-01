// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_NVG_IMAGE_HANDLE_H_
#define RME_UTIL_NVG_IMAGE_HANDLE_H_

#include <nanovg.h>

#include <utility>

// Owns one NanoVG image and deletes it with its context. Deleting needs that
// context's GL context current; when it cannot be made current (a view torn
// down without its GL context), Release() drops the handle without deleting.
class NvgImageHandle {
public:
	NvgImageHandle() noexcept = default;
	NvgImageHandle(NVGcontext* vg, int image) noexcept :
		vg_(vg), image_(image) { }
	~NvgImageHandle() {
		Reset();
	}

	NvgImageHandle(NvgImageHandle&& other) noexcept :
		vg_(std::exchange(other.vg_, nullptr)), image_(std::exchange(other.image_, 0)) { }
	NvgImageHandle& operator=(NvgImageHandle&& other) noexcept {
		if (this != &other) {
			Reset();
			vg_ = std::exchange(other.vg_, nullptr);
			image_ = std::exchange(other.image_, 0);
		}
		return *this;
	}
	NvgImageHandle(const NvgImageHandle&) = delete;
	NvgImageHandle& operator=(const NvgImageHandle&) = delete;

	[[nodiscard]] int Get() const noexcept {
		return image_;
	}

	void Reset() noexcept {
		if (vg_ && image_ > 0) {
			nvgDeleteImage(vg_, image_);
		}
		vg_ = nullptr;
		image_ = 0;
	}

	void Release() noexcept {
		vg_ = nullptr;
		image_ = 0;
	}

private:
	NVGcontext* vg_ = nullptr;
	int image_ = 0;
};

#endif
