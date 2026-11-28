# Protobuf Appearance Flags → Item Fragment Flags

## 1. Pattern & Key Files
- `item_definitions/formats/protobuf/protobuf_item_parser.cpp`: `applyCommonFlags` maps `AppearanceFlags` onto `DatItemFragment` (flags, group, `way_speed`, text length, slot). `buildPassiveMetadataJson` keeps the remaining flags as passive JSON.
- `protobuf/appearances.proto`: the CipSoft fields, plus the OTClient / Assets Editor extension fields `hook_south = 70` and `hook_east = 71`.
- `item_definitions/core/item_definition_resolver.cpp`:
  - in `protobuf_only` a row takes the fragment as is (`way_speed` included);
  - in `protobuf_otb` the fragment flags are OR-ed into the OTB row, and `way_speed` stays from OTB.

## 2. When to Use It
Do:
- Map every appearance flag that has a DAT equivalent to the same `ItemFlag` the DAT parser uses (`dat_item_parser.cpp`). The editor's behaviour must not depend on the client format.
  - `bank.waypoints` → `way_speed`
  - `fullbank` → `FullTile`
  - `lenshelp` → `LensHelp`
  - `hook` / `hook_south` / `hook_east` → `HookSouth` / `HookEast`
- Add extension fields to the proto as `optional` with their published numbers. Old files simply lack them.

Don't:
- Don't leave a behavioural flag only in the passive JSON: the unreachable cleaner and Find Item read `FullTile`, and light gathering reads `LensHelp` (`light_gatherer.cpp`).
- Don't renumber or retype existing proto fields; files written by the client and by asset editors must keep parsing.

## 3. Minimal Usage
```cpp
if (flags.has_bank() && flags.bank().has_waypoints()) {
	fragment.way_speed = static_cast<uint16_t>(std::min<uint32_t>(flags.bank().waypoints(), std::numeric_limits<uint16_t>::max()));
}
if (flags.fullbank()) { fragment.flags |= flagMask(ItemFlag::FullTile); }
if (flags.hook_south()) { fragment.flags |= flagMask(ItemFlag::HookSouth); }
```

## 4. Invariants & Pitfalls
- `way_speed` keeps the default 100 when `bank` has no `waypoints`. An explicit 0 stays 0, as in DAT.
- `fullBank` and `lensHelp` also stay in the passive metadata JSON (stored per item in `ItemDefinitionStore`); behaviour must come from the `ItemFlag`s.
- `tests/test_protobuf_appearance_flags.cpp` writes a real `appearances.dat` and runs the parser. Extend it when a new flag is mapped.
