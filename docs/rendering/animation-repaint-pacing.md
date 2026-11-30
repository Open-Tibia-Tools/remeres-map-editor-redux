# Performance Modes and Paced Animation Repaint

## 1. Pattern & Key Files
- `rendering/core/sprite_animation.{h,cpp}` — `SpriteAnimation::getTimeToNextFrame()`: pure, per tile, milliseconds until `getFrame()` can change, `std::nullopt` when it never changes again.
- `rendering/core/chunk_cache_manager.{h,cpp}` — `noteNextAnimationChange()` takes the minimum over the visible, complete chunks' `animated_sprites`; `nextAnimationChangeAt()` returns it on the animation clock.
- `rendering/core/animation_repaint_pacing.h` — `AnimationRepaintDelayMs()`: the timer delay (1 ms .. 1 s); `ShouldRestartAnimationRepaintTimer()`: when a running timer may be moved.
- `rendering/core/animation_repaint_pacing.h` — `DecideAnimationRepaint()`: paced, continuous or no repaint for an idle view (pure; `MapCanvas::OnIdle` only gathers its inputs).
- `rendering/ui/map_display.cpp` — `MapCanvas::OnIdle` / `ScheduleAnimationRepaint()`: a one-shot `wxTimer` instead of the `RequestMore` repaint loop.
- `rendering/core/performance_mode.h` — `PerformanceMode` (Standard, Balanced, Power saver) → `PerformanceProfile` (repaint pacing, highest animated zoom) and `AnimatesAtZoom()`.
- Setting `Config::PERFORMANCE_MODE` → `DrawingOptions::performance`, one choice in Preferences > Performance.

## 2. When to Use It
Do:
- Report every sprite whose frame is re-patched per frame through `animated_sprites`, so its next change is seen by the pacer.
- Keep the continuous loop for work the pacer does not track: chunks waiting for sprites (`HasIncompleteChunks()`) and the interactive previews (brush hover over the canvas, paste, selection drag), which draw animated sprites outside the chunks.
- Move a running timer only to an earlier change (a pan or edit can bring one on screen); never restart it on every idle, since idle follows every mouse move and a restart counts the delay from scratch.
Don't:
- Don't pace by the shortest animation step: asynchronous animations shift their phase per tile and would stutter.
- Don't compute next changes in Standard mode; it must stay identical to the continuous loop.
- Don't add a separate checkbox per trade-off: extend `PerformanceProfile` and the three modes instead.
- Don't test animation LOD with a raw zoom constant; use `AnimatesAtZoom(options.performance, zoom)`.

## 3. Minimal Usage
```cpp
const std::optional<int64_t> at = drawer->NextAnimationChangeAt();
if (at && rme::rendering::ShouldRestartAnimationRepaintTimer(timer->IsRunning(), scheduled_at, *at)) {
	scheduled_at = *at;
	timer->StartOnce(rme::rendering::AnimationRepaintDelayMs(*at, g_gui.gfx.getElapsedTime()));
}
```

## 4. Invariants & Pitfalls
- `getTimeToNextFrame()` must mirror `getFrame()` branch by branch; `tests/test_sprite_animation_next_frame.cpp` checks it against a millisecond scan of `getFrame()`.
- Only chunks that pass the animated-frame patch conditions (complete, `show_preview`, `AnimatesAtZoom`) count; Power saver freezes them below 25% (zoom > 4). A brush preview left on the canvas while the cursor is outside it only advances with the map's own paced repaints.
- Creatures are baked at frame 0 on the map, so they never request a paced repaint.

Manual check of the fallbacks (Balanced, an animated area such as water on screen, Task Manager open):
1. Idle with the cursor outside the map: the editor stays at a few percent of one core.
2. Pick a brush and hold the cursor over the map: the preview animates and CPU rises to the Standard level; move the cursor off the map and it drops again.
3. Drag a selection that holds animated items: they animate while dragging; after the drop CPU drops again.
4. Copy and paste an area: the paste preview behaves like the brush preview.
