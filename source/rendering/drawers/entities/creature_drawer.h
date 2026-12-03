//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_RENDERING_CREATURE_DRAWER_H_
#define RME_RENDERING_CREATURE_DRAWER_H_

#include "app/definitions.h"
#include "game/outfit.h"
#include "game/creature.h"

// Forward declarations

class SpriteDrawer;
class SpriteBatch;

#include <optional>
#include <utility>
#include "map/position.h"

class GraphicManager;
struct LightBuffer;
struct RenderView;
struct RenderFrameContext;

struct CreatureDrawOptions {
	DrawColor color;
	bool ingame = false;
	// Walking creature: steps walked plus progress through the current step (see WalkAnimation). Negative while standing.
	float walkProgress = -1.0f;
	Position map_pos;
	std::optional<MapBounds> transient_selection_bounds;
	LightBuffer* light_buffer = nullptr;
	const RenderView* view = nullptr;
	bool preview_local_player = false;
	const RenderFrameContext* ctx = nullptr;
	float depth = 0.0f;
};

class CreatureDrawer {
public:
	CreatureDrawer();
	~CreatureDrawer();

	void BlitCreature(SpriteBatch& sprite_batch, SpriteDrawer* sprite_drawer, int screenx, int screeny, const Creature* c, const CreatureDrawOptions& options = {});
	void BlitCreature(SpriteBatch& sprite_batch, SpriteDrawer* sprite_drawer, int screenx, int screeny, const Outfit& outfit, Direction dir, const CreatureDrawOptions& options = {});

	[[nodiscard]] static std::pair<int, int> ResolveSpriteDisplacement(const Outfit& outfit, GraphicManager& gfx);
};

#endif
