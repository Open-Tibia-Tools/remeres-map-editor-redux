#ifndef RME_RENDERING_DRAWERS_ENTITIES_CREATURE_NAME_DRAWER_H_
#define RME_RENDERING_DRAWERS_ENTITIES_CREATURE_NAME_DRAWER_H_

#include "app/definitions.h"
#include "map/position.h"
#include <string_view>
#include <vector>

struct RenderView;
struct NVGcontext;
class Creature;

struct CreatureLabel {
	Position pos;
	std::string_view name;
	int spawntime = 0;
	bool is_npc = false;
	int displacement_x = 0;
	int displacement_y = 0;
};

struct CreatureLabelDrawOptions {
	bool show_names = true;
	bool show_timers = true;
};

class CreatureNameDrawer {
public:
	CreatureNameDrawer();
	~CreatureNameDrawer();

	void clear();
	bool empty() const noexcept {
		return labels.empty();
	}
	void addLabel(const Position& pos, std::string_view name, const Creature* c, int displacement_x = 0, int displacement_y = 0);
	void draw(NVGcontext* vg, const RenderView& view, const CreatureLabelDrawOptions& options = {});

	static void DrawTibiaNameAndBar(
		NVGcontext* vg,
		float tile_screen_x,
		float tile_screen_y,
		float inv_zoom,
		std::string_view name,
		int displacement_x,
		int displacement_y,
		float elevation_offset = 0.0f
	);

private:
	std::vector<CreatureLabel> labels;
};

#endif
