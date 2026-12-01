#ifndef RME_UTIL_NANOVG_CANVAS_H_
#define RME_UTIL_NANOVG_CANVAS_H_

#include "app/main.h"

#include <cstdint>
#include <memory>
#include <optional>

#include <wx/timer.h>

#include "game/creature.h"
#include "rendering/core/graphics.h"
#include "util/canvas_scroll.h"
#include "util/ui_tile_animation.h"
#include "ui/icons/sprite_frame_cache.h"
#include "util/lru_image_cache.h"
#include "util/nvg_image_handle.h"

struct NVGcontext;

/**
 * @class NanoVGCanvas
 * @brief Base class for wxGLCanvas controls that use NanoVG for hardware-accelerated 2D rendering.
 *
 * This class provides a standardized pattern for creating high-performance, custom-drawn
 * UI controls using NanoVG. It handles OpenGL context management, NanoVG initialization,
 * texture caching, and virtual scrolling.
 *
 * ## Usage
 * Subclass NanoVGCanvas and override:
 * - `OnNanoVGPaint()` - Your custom drawing logic
 * - `DoGetBestClientSize()` - Return preferred control size
 *
 * ## Example
 * ```cpp
 * class MyGridPanel : public NanoVGCanvas {
 * protected:
 *     void OnNanoVGPaint(NVGcontext* vg, int width, int height) override {
 *         nvgBeginPath(vg);
 *         nvgRoundedRect(vg, 10, 10, 100, 50, 4.0f);
 *         nvgFillColor(vg, nvgRGBA(80, 80, 80, 255));
 *         nvgFill(vg);
 *     }
 * };
 * ```
 */
/**
 * @class ScopedGLContext
 * @brief RAII helper to ensure a NanoVGCanvas's OpenGL context is current.
 */
class ScopedGLContext {
public:
	explicit ScopedGLContext(class NanoVGCanvas* canvas);
	~ScopedGLContext() = default; // Restoration of previous context is not reliably possible in wx without a global tracker

private:
	class NanoVGCanvas* m_canvas;
};

class NanoVGCanvas : public wxGLCanvas {
	friend class ScopedGLContext;

public:
	/**
	 * @brief Constructs a NanoVGCanvas control.
	 * @param parent Parent window
	 * @param id Window ID (default: wxID_ANY)
	 * @param style Additional window styles (default includes vertical scrollbar)
	 */
	NanoVGCanvas(wxWindow* parent, wxWindowID id = wxID_ANY, long style = wxVSCROLL | wxWANTS_CHARS);

	/**
	 * @brief Destructor - cleans up OpenGL and NanoVG resources.
	 */
	virtual ~NanoVGCanvas();

	// Non-copyable
	NanoVGCanvas(const NanoVGCanvas&) = delete;
	NanoVGCanvas& operator=(const NanoVGCanvas&) = delete;

	/**
	 * @brief Gets the current scroll position in pixels.
	 * @return Current vertical scroll offset
	 */
	[[nodiscard]] int GetScrollPosition() const {
		return m_scrollPos;
	}

	/**
	 * @brief Sets the scroll position.
	 * @param pos New scroll position in pixels
	 */
	void SetScrollPosition(int pos);

	/**
	 * @brief Gets the NanoVG context (only valid after first paint).
	 * @return NanoVG context pointer, or nullptr if not initialized
	 */
	[[nodiscard]] NVGcontext* GetNVGContext() const {
		return m_nvg.get();
	}

	int GetOrCreateItemImage(uint32_t itemId, std::optional<uint16_t> subtype = std::nullopt);

	/**
	 * @brief Gets or creates a cached NanoVG image for a static asset.
	 */
	int GetOrCreateStaticImage(const std::string& assetPath);

	/**
	 * @brief Gets or creates a cached NanoVG image for a Sprite (GameSprite or generic).
	 */
	int GetOrCreateSpriteTexture(NVGcontext* vg, Sprite* sprite);

	/**
	 * @brief Gets or creates a cached NanoVG image for an EditorIcon.
	 */
	int GetOrCreateEditorIconTexture(NVGcontext* vg, int editor_icon_id, SpriteSize size = SPRITE_SIZE_32x32);
	int GetOrCreateEditorIconTexture(NVGcontext* vg, class EditorIcon* icon, SpriteSize size = SPRITE_SIZE_32x32);

	/**
	 * @brief Marks the textures fetched while it lives as the cell under the pointer (or not).
	 *
	 * In the On Hover mode of Show > UI Tile Animation only textures fetched
	 * inside a scope with hovered = true show the current frame; all others stay
	 * on their first frame. Always animates every cell, Off none.
	 */
	class HoverAnimation {
	public:
		HoverAnimation(NanoVGCanvas* canvas, bool hovered) :
			m_canvas(canvas), m_previous(canvas ? canvas->m_animateHovered : false) {
			if (m_canvas) {
				m_canvas->m_animateHovered = hovered;
			}
		}
		HoverAnimation(NanoVGCanvas& canvas, bool hovered) :
			HoverAnimation(&canvas, hovered) { }
		~HoverAnimation() {
			if (m_canvas) {
				m_canvas->m_animateHovered = m_previous;
			}
		}
		HoverAnimation(const HoverAnimation&) = delete;
		HoverAnimation& operator=(const HoverAnimation&) = delete;

	private:
		NanoVGCanvas* m_canvas;
		bool m_previous;
	};

protected:
	/**
	 * @brief Override this to implement your custom NanoVG drawing.
	 * @param vg The NanoVG context
	 * @param width Canvas width in pixels
	 * @param height Canvas height in pixels
	 *
	 * The coordinate system is already translated by -scrollPos on Y axis.
	 * Use GetScrollPosition() if you need the raw scroll value.
	 */
	virtual void OnNanoVGPaint(NVGcontext* vg, int width, int height) = 0;

	/**
	 * @brief Override to return preferred control size.
	 * @return Best client size for sizer calculations
	 */
	virtual wxSize DoGetBestClientSize() const override;

	/**
	 * @brief Creates or retrieves a cached NanoVG image from RGBA data.
	 * @param id Unique identifier for the image (e.g., item ID)
	 * @param data RGBA pixel data
	 * @param width Image width
	 * @param height Image height
	 * @return NanoVG image handle, or 0 on failure
	 */
	int GetOrCreateImage(uint64_t id, const uint8_t* data, int width, int height);
	int CreateGenericSpriteTexture(NVGcontext* vg, Sprite* sprite, uint64_t spriteId);

	/**
	 * @brief Gets or creates the texture of a creature outfit.
	 *
	 * The frame comes from rme::ui::UiSpriteFactory, shared with every view.
	 * Inside a HoverAnimation scope for the hovered cell the body and the mount
	 * show their current idle frames; elsewhere the still pose.
	 */
	int GetOrCreateOutfitTexture(GameSprite& sprite, const Outfit& outfit, Direction direction = SOUTH);

	/**
	 * @brief Deletes a cached image.
	 * @param id Image identifier to delete
	 */
	void DeleteCachedImage(uint64_t id);

	/**
	 * @brief Adds an externally created image to the cache, which owns it from now on.
	 * @param id Unique identifier
	 * @param imageHandle NanoVG image handle (> 0)
	 */
	void AddCachedImage(uint64_t id, int imageHandle);

	/**
	 * @brief Remembers that the image of `id` could not be made, so it is not tried again.
	 */
	void MarkImageMissing(uint64_t id);

	/**
	 * @brief Clears all cached images.
	 * Call this when the data set changes entirely.
	 */
	void ClearImageCache();

	/**
	 * @brief What the cache knows about an image: absent, missing or a live image.
	 * @param id Image identifier
	 */
	[[nodiscard]] rme::ui::CachedImageState GetCachedImage(uint64_t id) const;

	/**
	 * @brief Updates the scrollbar based on content size.
	 * @param contentHeight Total height of content in pixels
	 */
	void UpdateScrollbar(int contentHeight);

	/**
	 * @brief Makes the GL context current. Call before any GL operations.
	 * @return true if context is valid and made current
	 */
	bool MakeContextCurrent();

public: // Public for ScopedGLContext and future extensions
	// Background color (can be overridden by subclasses)
	float m_bgRed = 45.0f / 255.0f;
	float m_bgGreen = 45.0f / 255.0f;
	float m_bgBlue = 45.0f / 255.0f;

private:
	void InitGL();
	void OnPaint(wxPaintEvent& evt);
	void OnSize(wxSizeEvent& evt);
	void OnMouseWheel(wxMouseEvent& evt);
	void OnEraseBackground(wxEraseEvent& evt);
	void OnScroll(wxScrollWinEvent& evt);
	void OnAnimationTimer(wxTimerEvent& evt);
	void OnMouseEnter(wxMouseEvent& evt);

	// Moves the view to `position` (clamped), updates the scrollbar and repaints.
	void ApplyScroll(int position);

	// After the content moved under a still pointer (rme::ui::scroll::HoverNeedsResync),
	// the view gets a motion event at the pointer, so its hover state (highlight,
	// tooltip, On Hover animation) follows. A scroll resyncs at once; a layout change
	// (UpdateScrollbar) once the subclass has finished updating its data.
	void SyncHoverAtPointer(rme::ui::scroll::State before);
	void QueueHoverResync(rme::ui::scroll::State before);
	void SendMotionAtPointer();
	bool m_syncingHover = false;
	bool m_hoverResyncQueued = false;

	// Animated UI tiles (Show > UI Tile Animation): every cell, only the cell under
	// the pointer (HoverAnimation) or none. A paint that drew an animated frame asks
	// for the next repaint at its next frame; a paint that drew none asks for none,
	// so the timer stops once the pointer has left the hovered cell.
	[[nodiscard]] bool CellAnimates() const;
	[[nodiscard]] int AnimationFrameFor(const GameSprite& sprite);
	int GetOrCreateCreatureTexture(CreatureSprite& creature);
	// A texture of a factory frame under this key; a frame that shows nothing
	// is cached as missing. Uses the global UI sprite filtering preference.
	int CreateFrameTexture(uint64_t key, const rme::ui::SpriteFrame& frame);
	void NoteAnimatedSprite(const GameSprite& sprite);
	void NoteAnimatedStep(int frames, int delay_ms);
	int m_animationDelayMs = 0;
	size_t m_paintAnimatedFrames = 0;
	bool m_animateHovered = false;
	rme::ui::animation::Mode m_animationMode = rme::ui::animation::Mode::OnHover;
	bool m_smoothFiltering = false;
	uint64_t m_graphicsGeneration = 0;
	bool m_pointerOver = false;
	wxTimer m_animationTimer;

	std::unique_ptr<wxGLContext> m_glContext;
	std::unique_ptr<NVGcontext, NVGDeleter> m_nvg;
	bool m_glInitialized = false;

	// Texture cache: id -> owned NanoVG image or a remembered failure, least recently used out
	// first. Its limit grows with the animation frames a paint drew (TextureCacheLimit).
	// Mutable: a lookup moves the hit to the front.
	mutable rme::ui::LruImageCache<NvgImageHandle> m_imageCache { rme::ui::animation::kTextureCacheBase };

	// Scroll state
	int m_scrollPos = 0;
	int m_contentHeight = 0;
	int m_layoutWidth = 0; // client width at the last UpdateScrollbar
	[[nodiscard]] rme::ui::scroll::State ScrollState() const noexcept {
		return { m_scrollPos, m_contentHeight, m_layoutWidth };
	}
	int m_scrollStep = 40; // Pixels per wheel notch

protected:
	/**
	 * @brief Whether the pointer is considered to be over this canvas for On Hover animations.
	 * Subclasses like floating tooltip popups can override this when hovered via an owner control.
	 */
	[[nodiscard]] virtual bool IsPointerOver() const;

	/**
	 * @brief Sets the scroll step (pixels per wheel notch).
	 * @param step Pixels to scroll per wheel event
	 */
	void SetScrollStep(int step) {
		m_scrollStep = step;
	}
};

#endif // RME_UTIL_NANOVG_CANVAS_H_
