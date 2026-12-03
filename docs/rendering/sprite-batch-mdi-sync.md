# SpriteBatch MDI Command-Ring Synchronization

## 1. Pattern & Key Files
- `rendering/core/sprite_batch.{h,cpp}` — `SpriteBatch::flush()` slices batches and binds the active `RingBuffer` byte offset on VAO binding `1`.
- `rendering/core/multi_draw_indirect_renderer.{h,cpp}` — triple-buffered `RingBuffer command_ring_` driving `glMultiDrawElementsIndirect`.
- `rendering/core/sprite_batch_sync.h` — pure `NextSpriteBatchChunk` and `IndirectCommandRingState<N>` tracking upload readiness and section rotation.
- `rendering/core/ring_buffer.{h,cpp}` — triple-buffered persistent coherent mapping with `SyncHandle` fence sync.

## 2. When to Use It
Do:
- Bind the active `RingBuffer` section byte offset directly via `glVertexArrayVertexBuffer` and issue `glMultiDrawElementsIndirect` with `baseInstance = 0`.
- Check the `[[nodiscard]] bool` return of `MultiDrawIndirectRenderer::upload()` and fall back to `glDrawElementsInstanced` if mapping/wait fails.
- Pair every `upload()` -> `execute()` cycle with `command_ring_.signalFinished()` and `ring_state_.consumeExecute()`.
Don't:
- Don't overwrite a single un-fenced indirect command buffer across multiple `SpriteBatch::flush()` calls per frame.
- Don't pass non-zero `baseInstance` into `glMultiDrawElementsIndirect` when a driver-safe binding offset can be set per chunk.

## 3. Minimal Usage
```cpp
mdi_renderer_.clear();
mdi_renderer_.addDrawCommand(6, static_cast<GLuint>(batch_size), 0, 0, 0);
if (mdi_renderer_.upload()) {
    mdi_renderer_.execute();
} else {
    glDrawElementsInstanced(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0, static_cast<GLsizei>(batch_size));
}
```

## 4. Invariants & Pitfalls
- `command_ring_` and `ring_state_` both start at section `0` and rotate modulo `RingBuffer::BUFFER_COUNT` (`3`); `cleanup()` resets both to `0`.
- `execute()` is a no-op unless `ring_state_.canExecute()` is `true` (cleared by `clear()`, `cleanup()`, failed `upload()`, or completed `execute()`).
- `RingBuffer::signalFinished()` checks `glFenceSync` and drains via `glFinish()` if fence creation returns null, preventing wraparound overwrites.
- `SpriteBatch::draw()` and `drawRectLines()` flush at `MAX_SPRITES_PER_BATCH` (`100000`), keeping normal batches within one chunk.
