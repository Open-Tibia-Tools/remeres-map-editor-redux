#ifndef RME_APP_CLIENT_ASSET_PROBE_H_
#define RME_APP_CLIENT_ASSET_PROBE_H_

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Pure decisions used to verify a DAT/SPR client's configured flags against its files.
namespace client_asset_probe {
	inline constexpr size_t kSpritePixelCount = 32 * 32;

	// True when blob is a well-formed legacy sprite run list with colored pixels of
	// colored_bpp bytes (3 = RGB, 4 = RGBA). The list may stop before the last pixel:
	// a transparent tail is not stored, and the decoder fills it in. Bytes left over
	// after the runs are rejected (stricter than the decoder, which ignores them).
	[[nodiscard]] constexpr bool ValidateSpriteRunEncoding(std::span<const uint8_t> blob, uint8_t colored_bpp) noexcept {
		size_t read = 0;
		size_t written_pixels = 0;
		while (read + 4 <= blob.size() && written_pixels < kSpritePixelCount) {
			const size_t transparent = static_cast<size_t>(blob[read] | (blob[read + 1] << 8));
			const size_t colored = static_cast<size_t>(blob[read + 2] | (blob[read + 3] << 8));
			read += 4;
			if (written_pixels + transparent + colored > kSpritePixelCount) {
				return false;
			}
			const size_t colored_bytes = colored * colored_bpp;
			if (read + colored_bytes > blob.size()) {
				return false;
			}
			read += colored_bytes;
			written_pixels += transparent + colored;
		}
		return read == blob.size();
	}

	// How many sampled sprites decode as RGB and as RGBA (one sprite can match both).
	struct EncodingVotes {
		int opaque = 0;
		int alpha = 0;
	};

	// transparency (RGBA sprites) when one encoding clearly wins, nullopt on a tie.
	[[nodiscard]] constexpr std::optional<bool> DecideTransparency(EncodingVotes votes) noexcept {
		if (votes.alpha > votes.opaque) {
			return true;
		}
		if (votes.opaque > votes.alpha) {
			return false;
		}
		return std::nullopt;
	}

	// Index layout of a .spr: a u16 sprite count (extended = false) or a u32 count
	// (extended = true). Each candidate scores how many sampled sprites decode at all.
	struct IndexCandidateScore {
		bool structurally_valid = false;
		int decodable_samples = 0;
	};

	// extended when only one index layout is valid or one decodes more samples;
	// nullopt when neither decodes any sample or both score the same.
	[[nodiscard]] constexpr std::optional<bool> DecideExtended(IndexCandidateScore compact, IndexCandidateScore extended) noexcept {
		const int compact_score = compact.structurally_valid ? compact.decodable_samples : -1;
		const int extended_score = extended.structurally_valid ? extended.decodable_samples : -1;
		if (compact_score <= 0 && extended_score <= 0) {
			return std::nullopt;
		}
		if (extended_score > compact_score) {
			return true;
		}
		if (compact_score > extended_score) {
			return false;
		}
		return std::nullopt;
	}

	// Up to count values spread evenly over values (first and last included), keeping order.
	[[nodiscard]] inline std::vector<uint32_t> SelectEvenSamples(std::span<const uint32_t> values, size_t count) {
		std::vector<uint32_t> samples;
		if (values.empty() || count == 0) {
			return samples;
		}
		if (values.size() <= count) {
			samples.assign(values.begin(), values.end());
			return samples;
		}
		samples.reserve(count);
		if (count == 1) {
			samples.push_back(values.front());
			return samples;
		}
		for (size_t i = 0; i < count; ++i) {
			samples.push_back(values[i * (values.size() - 1) / (count - 1)]);
		}
		return samples;
	}

	// Flags read from the .spr file; a flag the probe could not decide is nullopt.
	struct SpriteFileFlags {
		std::optional<bool> transparency;
		std::optional<bool> extended;
	};

	enum class ClientFlag {
		Transparency,
		Extended,
	};

	struct FlagMismatch {
		ClientFlag flag = ClientFlag::Transparency;
		bool configured = false;
		bool detected = false;

		friend constexpr bool operator==(const FlagMismatch&, const FlagMismatch&) = default;
	};

	// Flags whose detected value is known and differs from the configured one.
	[[nodiscard]] inline std::vector<FlagMismatch> CompareClientFlags(bool configured_transparency, bool configured_extended, const SpriteFileFlags& detected) {
		std::vector<FlagMismatch> mismatches;
		if (detected.transparency && *detected.transparency != configured_transparency) {
			mismatches.push_back({ ClientFlag::Transparency, configured_transparency, *detected.transparency });
		}
		if (detected.extended && *detected.extended != configured_extended) {
			mismatches.push_back({ ClientFlag::Extended, configured_extended, *detected.extended });
		}
		return mismatches;
	}

	// Load warning for one mismatch, e.g. "Client 13.10: Tibia.spr has RGB sprites
	// (transparency = false), but the client is configured with transparency = true. ..."
	[[nodiscard]] inline std::string DescribeFlagMismatch(std::string_view client_name, std::string_view sprites_file, const FlagMismatch& mismatch) {
		const auto boolText = [](bool value) { return value ? "true" : "false"; };
		const bool transparency = mismatch.flag == ClientFlag::Transparency;
		const std::string_view flag_name = transparency ? "transparency" : "extended";
		const std::string_view finding = transparency
			? (mismatch.detected ? "has RGBA sprites" : "has RGB sprites")
			: (mismatch.detected ? "has a 32-bit sprite count" : "has a 16-bit sprite count");
		return std::format(
			"Client {}: {} {} ({} = {}), but the client is configured with {} = {}. "
			"Loaded with the detected value for this session; fix it in Preferences > Client Version.",
			client_name, sprites_file, finding, flag_name, boolText(mismatch.detected), flag_name, boolText(mismatch.configured)
		);
	}
}

#endif
