#ifndef RME_RENDERING_CORE_SPRITE_BATCH_SYNC_H_
#define RME_RENDERING_CORE_SPRITE_BATCH_SYNC_H_

#include <algorithm>
#include <cstddef>

namespace rme::rendering {

    /**
     * @brief Next capacity-bounded chunk slice for SpriteBatch::flush().
     */
    struct SpriteBatchChunk {
        size_t size = 0;
        size_t next_processed = 0;
    };

    /**
     * @brief Computes the next capacity-limited chunk size and updated processed offset.
     */
    [[nodiscard]] constexpr SpriteBatchChunk NextSpriteBatchChunk(
        size_t processed, size_t total, size_t max_batch
    ) noexcept
    {
        if (max_batch == 0 || processed >= total) {
            return {0, processed};
        }
        const size_t chunk_size = std::min(total - processed, max_batch);
        return {chunk_size, processed + chunk_size};
    }

    /**
     * @brief Pure upload/execute state and section-rotation tracker for triple-buffered indirect command rings.
     *
     * Keeps section advance and upload readiness decoupled from OpenGL handles so synchronization
     * decisions can be verified directly in Catch2.
     */
    template <size_t SectionCount = 3>
    class IndirectCommandRingState {
        static_assert(SectionCount > 0, "IndirectCommandRingState requires at least one section");

    public:
        [[nodiscard]] constexpr size_t currentSection() const noexcept
        {
            return current_section_;
        }

        [[nodiscard]] constexpr bool hasUploadedCommands() const noexcept
        {
            return has_uploaded_commands_;
        }

        [[nodiscard]] constexpr bool canExecute() const noexcept
        {
            return has_uploaded_commands_;
        }

        constexpr void beginUpload() noexcept
        {
            has_uploaded_commands_ = false;
        }

        constexpr void markUploaded() noexcept
        {
            has_uploaded_commands_ = true;
        }

        constexpr void failUpload() noexcept
        {
            has_uploaded_commands_ = false;
        }

        /// Returns the section index executed and rotates to the next section when commands were uploaded.
        constexpr size_t consumeExecute() noexcept
        {
            const size_t executed_section = current_section_;
            if (!has_uploaded_commands_) {
                return executed_section;
            }
            has_uploaded_commands_ = false;
            current_section_ = (current_section_ + 1) % SectionCount;
            return executed_section;
        }

        constexpr void reset() noexcept
        {
            current_section_ = 0;
            has_uploaded_commands_ = false;
        }

    private:
        size_t current_section_ = 0;
        bool has_uploaded_commands_ = false;
    };

} // namespace rme::rendering

#endif // RME_RENDERING_CORE_SPRITE_BATCH_SYNC_H_
