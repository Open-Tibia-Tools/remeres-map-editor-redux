#include "rendering/core/sprite_batch_sync.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using rme::rendering::IndirectCommandRingState;
using rme::rendering::NextSpriteBatchChunk;

namespace {

    std::vector<size_t> CollectChunkSizes(size_t total, size_t max_batch)
    {
        std::vector<size_t> chunks;
        size_t processed = 0;
        while (processed < total) {
            const auto chunk = NextSpriteBatchChunk(processed, total, max_batch);
            if (chunk.size == 0) {
                break;
            }
            chunks.push_back(chunk.size);
            processed = chunk.next_processed;
        }
        return chunks;
    }

} // namespace

TEST_CASE("NextSpriteBatchChunk slices pending sprites cleanly across boundary capacities", "[rendering][sprite_batch]")
{
    SECTION("zero pending sprites")
    {
        const auto chunk = NextSpriteBatchChunk(0, 0, 100000);
        REQUIRE(chunk.size == 0);
        REQUIRE(chunk.next_processed == 0);
        REQUIRE(CollectChunkSizes(0, 100000).empty());
    }

    SECTION("zero capacity guard")
    {
        const auto chunk = NextSpriteBatchChunk(0, 42, 0);
        REQUIRE(chunk.size == 0);
        REQUIRE(chunk.next_processed == 0);
    }

    SECTION("total equal to capacity")
    {
        const auto chunks = CollectChunkSizes(100000, 100000);
        REQUIRE(chunks == std::vector<size_t> {100000});
    }

    SECTION("total one above capacity")
    {
        const auto chunks = CollectChunkSizes(100001, 100000);
        REQUIRE(chunks == std::vector<size_t> {100000, 1});
    }

    SECTION("multi-chunk total ending in partial chunk")
    {
        const auto chunks = CollectChunkSizes(250500, 100000);
        REQUIRE(chunks == std::vector<size_t> {100000, 100000, 50500});
    }
}

TEST_CASE("IndirectCommandRingState enforces upload readiness and triple-buffered section wrap", "[rendering][mdi]")
{
    IndirectCommandRingState<3> state;
    REQUIRE(state.currentSection() == 0);
    REQUIRE_FALSE(state.canExecute());

    // execute() reads the section written by upload() before advancing, and wraps after section 2.
    state.beginUpload();
    state.markUploaded();
    REQUIRE(state.canExecute());
    REQUIRE(state.consumeExecute() == 0);
    REQUIRE_FALSE(state.canExecute());
    REQUIRE(state.currentSection() == 1);

    state.beginUpload();
    state.markUploaded();
    REQUIRE(state.consumeExecute() == 1);
    REQUIRE(state.currentSection() == 2);

    state.beginUpload();
    state.markUploaded();
    REQUIRE(state.consumeExecute() == 2);
    REQUIRE(state.currentSection() == 0);

    // Failed upload blocks execute without advancing the section, then a retry succeeds on that same section.
    state.beginUpload();
    state.failUpload();
    REQUIRE_FALSE(state.canExecute());
    REQUIRE(state.consumeExecute() == 0);
    REQUIRE(state.currentSection() == 0);

    state.beginUpload();
    state.markUploaded();
    REQUIRE(state.canExecute());
    REQUIRE(state.consumeExecute() == 0);
    REQUIRE(state.currentSection() == 1);
}
