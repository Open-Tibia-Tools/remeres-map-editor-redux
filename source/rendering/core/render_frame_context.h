#ifndef RME_RENDERING_CORE_RENDER_FRAME_CONTEXT_H_
#define RME_RENDERING_CORE_RENDER_FRAME_CONTEXT_H_

#include <cstdint>

class AtlasManager;
class GraphicManager;
class ItemDefinitionStore;
struct DrawingOptions;
struct RenderView;

struct RenderFrameContext {
	AtlasManager& atlas;
	GraphicManager& gfx;
	const ItemDefinitionStore& item_definitions;
	const DrawingOptions& options;
	const RenderView& view;
	// Tile/item animation clock; paused while Show Tile Animation is off.
	long elapsed_time = 0;
	uint32_t current_house_id = 0;
	// Creature animation clock (rme::rendering::animation::ElapsedMs), never paused by the tile toggle.
	int64_t creature_elapsed_ms = 0;

	/// Derive a per-floor (or per-view) context without dropping trailing timing fields.
	[[nodiscard]] constexpr RenderFrameContext withView(const RenderView& target_view) const noexcept
	{
		return RenderFrameContext {
			.atlas = atlas,
			.gfx = gfx,
			.item_definitions = item_definitions,
			.options = options,
			.view = target_view,
			.elapsed_time = elapsed_time,
			.current_house_id = current_house_id,
			.creature_elapsed_ms = creature_elapsed_ms,
		};
	}
};

#endif
