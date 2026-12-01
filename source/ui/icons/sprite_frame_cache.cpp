// SPDX-License-Identifier: MIT
#include "ui/icons/sprite_frame_cache.h"

#include <utility>

namespace rme::ui {

	const SpriteFrame* SpriteFrameCache::Find(uint64_t key) {
		const auto it = entries_.find(key);
		if (it == entries_.end()) {
			return nullptr;
		}
		lru_.splice(lru_.begin(), lru_, it->second.lru);
		return &it->second.frame;
	}

	const SpriteFrame& SpriteFrameCache::Insert(uint64_t key, SpriteFrame frame) {
		if (const auto it = entries_.find(key); it != entries_.end()) {
			bytes_ -= it->second.frame.Bytes();
			lru_.erase(it->second.lru);
			entries_.erase(it);
		}

		bytes_ += frame.Bytes();
		lru_.push_front(key);
		auto& entry = entries_[key];
		entry.frame = std::move(frame);
		entry.lru = lru_.begin();

		// The new frame is at the front, so it is never the one dropped.
		while (bytes_ > budget_ && lru_.size() > 1) {
			const auto last = entries_.find(lru_.back());
			bytes_ -= last->second.frame.Bytes();
			entries_.erase(last);
			lru_.pop_back();
		}
		return entry.frame;
	}

	void SpriteFrameCache::Clear() noexcept {
		entries_.clear();
		lru_.clear();
		bytes_ = 0;
	}

} // namespace rme::ui
