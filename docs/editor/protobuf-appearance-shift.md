# Signed Sprite Draw Offsets (DAT Displacement & Protobuf Shift)

## 1. Pattern & Key Files
- `item_definitions/formats/dat/draw_offset.h`: header-only, pure.
  - `ResolveDrawOffset(int64_t)` gives an `int16_t` offset, or `0` with `out_of_range`.
  - `ResolveProtobufShift(uint32_t)` reads the proto `uint32` as a two's-complement `int32` first.
- `item_definitions/formats/protobuf/protobuf_item_parser.cpp`: `applyShiftFlags` resolves `shift.x/y`.
- `item_definitions/formats/dat/dat_item_parser.cpp`: `DatFlagDisplacement` resolves the `u16` pair.
- `DatCatalogEntry::drawoffset_x/y` and `GameSprite::drawoffset_x/y` are `int16_t`. They are consumed through `GameSprite::getDrawOffset()` (`std::pair<int,int>`, `screen = draw - offset`).

## 2. When to Use It
Do:
- Route every new source of a draw offset through `ResolveDrawOffset` and report `out_of_range` (a warning or `spdlog::warn`).
- Treat a negative offset as valid. Asset editors shift sprites right/down with negative `shift` values (e.g. -14), and `screen = draw - offset` moves them that way.
Don't:
- Don't store offsets as unsigned or clamp to `uint16_t` max. A -14 would become 65535 and push the sprite far off its tile.
- Don't change `appearances.proto` `shift` to a signed type for this. Reading the `uint32` and casting is wire-compatible with 32- and 64-bit varint encodings.

## 3. Minimal Usage
```cpp
const DrawOffsetResult x = ResolveProtobufShift(flags.shift().x());
if (x.out_of_range) {
	spdlog::warn("Protobuf item {} shift.x ({}) is outside the renderer range; using 0", id, static_cast<int32_t>(flags.shift().x()));
}
entry.drawoffset_x = x.value;
```

## 4. Invariants & Pitfalls
- The renderer range is `[-32768, 32767]`. Out-of-range values become `0`, not the nearest bound, so a corrupt value cannot hide a sprite.
- DAT displacements are `u16` on disk. Values above 32767 are rejected with a load warning instead of turning negative.
- Pre-7.55 DAT displacement stays the fixed `8, 8`.
- `GameSprite::cached_draw_offset` adds `max_part - 32` for large sprites on top of the signed offset, so the two combine correctly.
