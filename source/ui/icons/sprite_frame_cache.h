// SPDX-License-Identifier: MIT
#ifndef RME_UI_ICONS_SPRITE_FRAME_CACHE_H_
#define RME_UI_ICONS_SPRITE_FRAME_CACHE_H_

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <unordered_map>

namespace rme::ui {

	// One composed UI frame of an item, sprite or outfit: RGBA, transparent background.
	struct SpriteFrame {
		std::unique_ptr<uint8_t[]> rgba;
		int width = 0;
		int height = 0;
		// False when no pixel shows; the buffer may still be there, fully transparent.
		bool visible = false;

		[[nodiscard]] explicit operator bool() const noexcept {
			return rgba && width > 0 && height > 0;
		}
		[[nodiscard]] std::size_t Bytes() const noexcept {
			return *this ? static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4 : 0;
		}
	};

	// Composed frames by key, least recently used dropped first once their pixels
	// pass the byte budget. A frame that failed to compose is kept as an empty
	// frame, so it is not composed again.
	class SpriteFrameCache {
	public:
		explicit SpriteFrameCache(std::size_t byte_budget) noexcept :
			budget_(byte_budget) { }

		/// The frame under this key, now the most recently used; nullptr when missing.
		/// Valid until the next Insert or Clear.
		[[nodiscard]] const SpriteFrame* Find(uint64_t key);

		/// Stores a frame (replacing one under the same key) and drops the least
		/// recently used others while over budget. Valid until the next Insert or Clear.
		const SpriteFrame& Insert(uint64_t key, SpriteFrame frame);

		void Clear() noexcept;

		[[nodiscard]] std::size_t Size() const noexcept {
			return entries_.size();
		}
		[[nodiscard]] std::size_t Bytes() const noexcept {
			return bytes_;
		}

	private:
		struct Entry {
			SpriteFrame frame;
			std::list<uint64_t>::iterator lru;
		};

		std::unordered_map<uint64_t, Entry> entries_;
		std::list<uint64_t> lru_;
		std::size_t bytes_ = 0;
		std::size_t budget_;
	};

} // namespace rme::ui

#endif
