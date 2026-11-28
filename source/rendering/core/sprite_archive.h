#ifndef RME_RENDERING_CORE_SPRITE_ARCHIVE_H_
#define RME_RENDERING_CORE_SPRITE_ARCHIVE_H_

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct ImageDimensions;
class FileReadHandle;

class SpriteArchive {
public:
	[[nodiscard]] static std::shared_ptr<SpriteArchive> load(const std::filesystem::path& path, bool is_extended, std::string& error, std::vector<std::string>& warnings);
	[[nodiscard]] static std::shared_ptr<SpriteArchive> loadProtobuf(const std::filesystem::path& catalog_path, std::string& error, std::vector<std::string>& warnings);
	// Reads the .spr header sprite count (u32 when extended, u16 otherwise)
	[[nodiscard]] static bool readSpriteCount(FileReadHandle& file, bool is_extended, uint32_t& sprite_count);

	[[nodiscard]] uint32_t spriteCount() const {
		return sprite_count_;
	}

	[[nodiscard]] bool isExtended() const {
		return is_extended_;
	}

	[[nodiscard]] const std::string& fileName() const {
		return filename_;
	}

	[[nodiscard]] bool isProtobuf() const {
		return backend_ == Backend::Protobuf;
	}

	// Largest width or height of any sprite in the archive: 32 for .spr, up to 384 for
	// protobuf sheets with extended layouts.
	[[nodiscard]] int maxSpriteDimension() const {
		return max_sprite_dimension_;
	}

	[[nodiscard]] ImageDimensions spriteDimensions(uint32_t sprite_id) const;
	[[nodiscard]] bool readCompressed(uint32_t sprite_id, std::unique_ptr<uint8_t[]>& target, uint16_t& size) const;
	[[nodiscard]] bool readRGBA(uint32_t sprite_id, bool use_alpha, std::unique_ptr<uint8_t[]>& target, ImageDimensions& dimensions) const;

private:
	enum class Backend : uint8_t {
		Legacy,
		Protobuf,
	};

	struct ProtobufSheet {
		uint32_t first_id = 0;
		uint32_t last_id = 0;
		uint16_t sprite_width = 32;
		uint16_t sprite_height = 32;
		std::string path;
		mutable std::shared_ptr<std::vector<uint8_t>> decoded_pixels;
		mutable uint64_t last_access_tick = 0;
		// Set while one thread is decoding this sheet, so concurrent requests wait for that
		// decode instead of each running their own (LZMA over the whole sheet is expensive).
		mutable std::shared_future<std::shared_ptr<std::vector<uint8_t>>> decode_future;

		void releaseDecodedPixels() const {
			decoded_pixels.reset();
			last_access_tick = 0;
		}
	};

	SpriteArchive(std::string filename, bool is_extended, uint32_t sprite_count, std::vector<uint32_t> sprite_offsets);
	SpriteArchive(std::string filename, uint32_t sprite_count, std::vector<ProtobufSheet> sheets, std::vector<int32_t> sheet_lookup);

	[[nodiscard]] bool readLegacyRgba(uint32_t sprite_id, bool use_alpha, std::unique_ptr<uint8_t[]>& target, ImageDimensions& dimensions) const;
	[[nodiscard]] bool readProtobufRgba(uint32_t sprite_id, std::unique_ptr<uint8_t[]>& target, ImageDimensions& dimensions) const;
	// Decodes one protobuf sheet without touching shared state, so callers can run it
	// concurrently for different sheets (sheet decoding is file I/O plus LZMA).
	[[nodiscard]] std::shared_ptr<std::vector<uint8_t>> decodeSheetPixels(const std::string& path) const;
	void pruneDecodedSheetCache(int32_t keep_sheet_index) const;

	std::string filename_;
	bool is_extended_ = false;
	uint32_t sprite_count_ = 0;
	int max_sprite_dimension_ = 32;
	std::vector<uint32_t> sprite_offsets_;

	Backend backend_ = Backend::Legacy;
	mutable std::mutex protobuf_mutex_;
	mutable uint64_t protobuf_sheet_access_tick_ = 0;
	mutable size_t decoded_sheet_count_ = 0;
	std::vector<ProtobufSheet> protobuf_sheets_;
	std::vector<int32_t> protobuf_sheet_lookup_;
};

#endif
