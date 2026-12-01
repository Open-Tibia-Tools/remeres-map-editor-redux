#include "util/lru_image_cache.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <memory>
#include <new>
#include <utility>

namespace {

	// Counts deleted textures; each FakeImage owns one texture id like NvgImageHandle.
	int g_deleted = 0;

	class FakeImage {
	public:
		FakeImage() noexcept = default;
		explicit FakeImage(int texture) noexcept :
			id(texture) { }
		~FakeImage() {
			if (id > 0) {
				++g_deleted;
			}
		}
		FakeImage(FakeImage&& other) noexcept :
			id(std::exchange(other.id, 0)) { }
		FakeImage& operator=(FakeImage&& other) noexcept {
			if (this != &other) {
				if (id > 0) {
					++g_deleted;
				}
				id = std::exchange(other.id, 0);
			}
			return *this;
		}
		FakeImage(const FakeImage&) = delete;
		FakeImage& operator=(const FakeImage&) = delete;

		[[nodiscard]] int Get() const noexcept {
			return id;
		}

	private:
		int id = 0;
	};

	// Allocations left before the next one throws std::bad_alloc; negative: never.
	int g_allocations_until_failure = -1;

	template <typename T>
	struct FailingAllocator {
		using value_type = T;
		FailingAllocator() noexcept = default;
		template <typename U>
		FailingAllocator(const FailingAllocator<U>&) noexcept { }

		T* allocate(std::size_t count) {
			if (g_allocations_until_failure == 0) {
				throw std::bad_alloc();
			}
			if (g_allocations_until_failure > 0) {
				--g_allocations_until_failure;
			}
			return std::allocator<T> {}.allocate(count);
		}
		void deallocate(T* pointer, std::size_t count) noexcept {
			std::allocator<T> {}.deallocate(pointer, count);
		}
		template <typename U>
		bool operator==(const FailingAllocator<U>&) const noexcept {
			return true;
		}
	};

	using Cache = rme::ui::LruImageCache<FakeImage, FailingAllocator>;
	using Kind = rme::ui::CachedImageState::Kind;

} // namespace

TEST_CASE("the image cache tells an image, a missing image and an unknown id apart", "[image_cache]") {
	g_allocations_until_failure = -1;
	Cache cache(8);
	REQUIRE(cache.Find(1).kind == Kind::Absent);
	REQUIRE_FALSE(cache.Find(1).Known());

	cache.Put(1, FakeImage(11));
	cache.PutMissing(2);
	REQUIRE(cache.Find(1).kind == Kind::Image);
	REQUIRE(cache.Find(1).Drawable() == 11);
	REQUIRE(cache.Find(2).kind == Kind::Missing);
	REQUIRE(cache.Find(2).Known());
	REQUIRE(cache.Find(2).Drawable() == 0);
}

TEST_CASE("the image cache drops the least recently used image first", "[image_cache]") {
	g_allocations_until_failure = -1;
	g_deleted = 0;
	Cache cache(2);
	cache.Put(1, FakeImage(11));
	cache.Put(2, FakeImage(12));
	REQUIRE(cache.Find(1).Known()); // 1 is now the most recent
	cache.Put(3, FakeImage(13));
	REQUIRE(cache.Find(2).kind == Kind::Absent);
	REQUIRE(cache.Find(1).Known());
	REQUIRE(cache.Find(3).Known());
	REQUIRE(g_deleted == 1); // the evicted texture is deleted

	cache.Put(1, FakeImage(21)); // replacing deletes the old texture, adds no entry
	REQUIRE(g_deleted == 2);
	REQUIRE(cache.Size() == 2);
	REQUIRE(cache.Find(1).Drawable() == 21);
}

TEST_CASE("a failed allocation leaves the image cache consistent and leaks no texture", "[image_cache]") {
	g_allocations_until_failure = -1;
	Cache cache(8);
	cache.Put(1, FakeImage(11));
	cache.Put(2, FakeImage(12));

	SECTION("the LRU list insertion fails") {
		g_deleted = 0;
		g_allocations_until_failure = 0;
		REQUIRE_THROWS_AS(cache.Put(3, FakeImage(13)), std::bad_alloc);
		g_allocations_until_failure = -1;
		REQUIRE(g_deleted == 1); // the new texture is deleted with the exception
	}

	SECTION("the map insertion fails after the LRU entry was added") {
		g_deleted = 0;
		g_allocations_until_failure = 1; // the list node succeeds, the map node throws
		REQUIRE_THROWS_AS(cache.Put(3, FakeImage(13)), std::bad_alloc);
		g_allocations_until_failure = -1;
		REQUIRE(g_deleted == 1);
	}

	SECTION("a remembered failure that cannot be stored") {
		g_allocations_until_failure = 1;
		REQUIRE_THROWS_AS(cache.PutMissing(3), std::bad_alloc);
		g_allocations_until_failure = -1;
	}

	REQUIRE(cache.Size() == 2);
	REQUIRE(cache.OrderSize() == 2); // no LRU entry without its cache entry
	REQUIRE(cache.Find(3).kind == Kind::Absent);
	REQUIRE(cache.Find(1).Drawable() == 11);
	REQUIRE(cache.Find(2).Drawable() == 12);

	// The cache still works and evicts normally afterwards.
	cache.Put(3, FakeImage(13));
	REQUIRE(cache.Find(3).Drawable() == 13);
	REQUIRE(cache.OrderSize() == cache.Size());
}
