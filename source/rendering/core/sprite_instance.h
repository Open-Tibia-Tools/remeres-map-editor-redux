#ifndef RME_RENDERING_CORE_SPRITE_INSTANCE_H_
#define RME_RENDERING_CORE_SPRITE_INSTANCE_H_

/**
 * Per-sprite instance data for instanced rendering.
 * Layout matches vertex attributes in sprite_batch.vert.
 *
 * 80 bytes per instance (16-byte aligned for GPU efficiency).
 * All attributes use GL_FLOAT to avoid glVertexArrayAttribIFormat driver bugs.
 */
#include <cstdint>

struct alignas(16) SpriteInstance {
    float x, y, w, h; // Byte 0-15:  Screen rect (Location 2)
    float u_min, v_min, u_max, v_max; // Byte 16-31: UV rect (Location 3)
    float r, g, b, a; // Byte 32-47: Tint color (Location 4)
	float atlas_layer; // Byte 48-51: Texture layer (Location 5)
	float house_id = 0.0f; // Byte 52-55: House ID for overlay shader (Location 6)
    float zone_flags_lo = 0.0f; // Byte 56-59: Low 16 bits of zone/indicator flags as exact float (Location 7.x)
    float zone_flags_hi = 0.0f; // Byte 60-63: High 16 bits of zone/indicator flags as exact float (Location 7.y)
    float depth = 0.0f; // Byte 64-67: Normalized depth [0.0, 1.0] (Location 8)
    float padding_[3] = {}; // Byte 68-79: Explicit 16-byte struct alignment padding
};
static_assert(sizeof(SpriteInstance) == 80, "SpriteInstance must be 80 bytes");

#endif
