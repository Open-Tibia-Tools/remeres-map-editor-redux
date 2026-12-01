// SPDX-License-Identifier: MIT
#ifndef RME_UTIL_LRU_IMAGE_CACHE_H_
#define RME_UTIL_LRU_IMAGE_CACHE_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <memory>
#include <unordered_map>
#include <utility>

namespace rme::ui {

	// What the image cache knows about one id.
	struct CachedImageState {
		enum class Kind : uint8_t {
			Absent, // never asked for, or evicted: create it
			Missing, // asked for before and could not be made: do not try again
			Image, // `image` is a live NanoVG image
		};
		Kind kind = Kind::Absent;
		int image = 0;

		[[nodiscard]] bool Known() const noexcept {
			return kind != Kind::Absent;
		}
		// The image to draw; 0 (draw nothing) for a missing one.
		[[nodiscard]] int Drawable() const noexcept {
			return kind == Kind::Image ? image : 0;
		}
	};

	// The bookkeeping of NanoVGCanvas's texture cache: id -> owned image (or a remembered failure),
	// least recently used first out. `Image` owns its texture (NvgImageHandle): it is move-only, has
	// Get(), and deletes the texture when destroyed. `Alloc` lets tests make allocations fail.
	template <typename Image, template <typename> class Alloc = std::allocator>
	class LruImageCache {
	public:
		explicit LruImageCache(std::size_t limit) :
			max_entries(limit) { }

		// The state of `id`; a hit moves it to the front.
		[[nodiscard]] CachedImageState Find(uint64_t id) noexcept {
			const auto it = entries.find(id);
			if (it == entries.end()) {
				return {};
			}
			order.splice(order.begin(), order, it->second.lru);
			if (it->second.missing) {
				return { CachedImageState::Kind::Missing, 0 };
			}
			return { CachedImageState::Kind::Image, it->second.image.Get() };
		}

		// Stores `image` (owned from now on) for `id`, replacing what was there.
		void Put(uint64_t id, Image image) {
			Insert(id, std::move(image), false);
		}

		// Remembers that `id` could not be made.
		void PutMissing(uint64_t id) {
			Insert(id, Image {}, true);
		}

		void Erase(uint64_t id) noexcept {
			const auto it = entries.find(id);
			if (it != entries.end()) {
				order.erase(it->second.lru);
				entries.erase(it); // the image deletes its texture
			}
		}

		void Clear() noexcept {
			entries.clear();
			order.clear();
		}

		// Calls `visit(Image&)` for every stored image (e.g. to release them without a GL context).
		template <typename Visit>
		void ForEachImage(Visit&& visit) {
			for (auto& [id, entry] : entries) {
				visit(entry.image);
			}
		}

		void SetLimit(std::size_t limit) noexcept {
			max_entries = limit;
		}
		[[nodiscard]] std::size_t Limit() const noexcept {
			return max_entries;
		}
		[[nodiscard]] std::size_t Size() const noexcept {
			return entries.size();
		}
		// Always equal to Size(); a test checks that a failed insert leaves no stray LRU entry.
		[[nodiscard]] std::size_t OrderSize() const noexcept {
			return order.size();
		}

	private:
		using Order = std::list<uint64_t, Alloc<uint64_t>>;
		struct Entry {
			Image image;
			bool missing = false;
			typename Order::iterator lru;
		};
		using Entries = std::unordered_map<uint64_t, Entry, std::hash<uint64_t>, std::equal_to<uint64_t>, Alloc<std::pair<const uint64_t, Entry>>>;

		// Either the entry is stored and first in the LRU order, or (an allocation threw) the cache is
		// as it was apart from evictions, and `image` is deleted with the exception.
		void Insert(uint64_t id, Image image, bool missing) {
			if (const auto it = entries.find(id); it != entries.end()) {
				it->second.image = std::move(image); // deletes the old texture
				it->second.missing = missing;
				order.splice(order.begin(), order, it->second.lru);
				return;
			}
			while (!order.empty() && entries.size() >= max_entries) {
				entries.erase(order.back());
				order.pop_back();
			}
			order.push_front(id); // may throw: nothing added yet
			try {
				entries.emplace(id, Entry { std::move(image), missing, order.begin() });
			} catch (...) {
				order.pop_front(); // no LRU entry without its cache entry
				throw;
			}
		}

		std::size_t max_entries;
		Entries entries;
		Order order;
	};

} // namespace rme::ui

#endif
