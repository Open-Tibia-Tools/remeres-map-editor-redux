# Client Sprite Format Verification (DAT/SPR)

## 1. Pattern & Key Files
- `app/client_asset_probe.h`: header-only, pure functions.
  - `ValidateSpriteRunEncoding` checks one legacy RLE sprite as RGB (3 B) or RGBA (4 B).
  - `DecideTransparency` and `DecideExtended` turn sample votes into a decision.
  - `SelectEvenSamples` spreads samples over the index.
  - `CompareClientFlags` and `DescribeFlagMismatch` produce the load warning text.
- `app/client_asset_detector.{h,cpp}`: `ClientAssetDetector::detectSpriteFlags(spr_path)`.
  - Reads the index once per layout: u16 count (compact) or u32 count (extended).
  - Samples 64 sprites spread over the index, for transparency and extended.
  - `detect()` (Preferences) uses the same probe.
- `app/managers/version_manager.cpp`: `CloneWithDetectedSpriteFlags` runs in `PrepareVersionLoad` before the asset bundle loads.

## 2. When to Use It
Do:
- Trust the `.spr` over `clients.toml` for transparency and extended. A wrong `transparency` makes every sprite decode as garbage: "?" in palettes, black PNG export.
- Apply detected flags through a `ClientVersion::clone()` passed as `AssetLoadRequest::client_version`, and add one load warning per flag.

Don't:
- Don't mutate the configured `ClientVersion` during a load. A failed or cancelled two-phase switch must leave it untouched, and `saveVersions()` would silently write a heuristic result to `clients.toml`.
- Don't probe DAT feature flags at load time. For known signatures the DAT probe only echoes the configuration, and for unknown ones it costs up to ~40 full parses.

## 3. Minimal Usage
```cpp
const auto detected = ClientAssetDetector::detectSpriteFlags(client.getSpritesPath());
const auto mismatches = client_asset_probe::CompareClientFlags(client.isTransparent(), client.isExtended(), detected);
if (!mismatches.empty()) {
	auto verified = client.clone(); // apply detected flags, push DescribeFlagMismatch(...) warnings
	asset_request.client_version = verified.get(); // lives only inside PrepareVersionLoad
}
```

## 4. Invariants & Pitfalls
- A run list may stop before pixel 1024, because the decoder fills the transparent tail. Requiring exactly 1024 pixels rejects most real sprites, and both encodings then tie.
- Index offsets need not be ascending: Object Builder points duplicates back at earlier data. Only bounds are checked.
- A tie or an invalid index gives `nullopt`. The load then keeps the configured flags, with an spdlog line and no warning.
- Protobuf clients are not probed. Cost is ~10 ms cold and ~2 ms warm on a 550k-sprite 13.10 `.spr`.
