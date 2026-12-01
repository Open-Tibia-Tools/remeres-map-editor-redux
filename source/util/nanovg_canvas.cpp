#include "app/main.h"
#include "util/nanovg_canvas.h"
#include "ui/managers/gl_context_manager.h"

#include "app/definitions.h"
#include "util/image_manager.h"
#include "rendering/core/text_renderer.h"
#include "ui/theme.h"

#include <glad/glad.h>

#define NANOVG_GL3_IMPLEMENTATION
#include "util/nvg_utils.h"
#include "util/ui_tile_animation.h"
#include "game/subtype_pattern.h"
#include <nanovg_gl.h>
#include "rendering/core/graphics.h"
#include "ui/icons/sprite_icon_service.h"
#include "ui/icons/outfit_composite.h"
#include "ui/icons/ui_sprite_factory.h"
#include "ui/icons/editor_icon.h"
#include "ui/icons/editor_icon_registry.h"
#include "ui/gui.h"

#include <wx/dcclient.h>
#include <wx/utils.h>
#include <algorithm>
#include <span>
#include <ranges>

ScopedGLContext::ScopedGLContext(NanoVGCanvas* canvas) : m_canvas(canvas) {
	if (m_canvas) {
		m_canvas->MakeContextCurrent();
	}
}

NanoVGCanvas::NanoVGCanvas(wxWindow* parent, wxWindowID id, long style) :
	wxGLCanvas(parent, GLContextManager::CanvasAttributes(), id, wxDefaultPosition, wxDefaultSize, style),
	m_animationTimer(this) {
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	Bind(wxEVT_TIMER, &NanoVGCanvas::OnAnimationTimer, this, m_animationTimer.GetId());
	Bind(wxEVT_ENTER_WINDOW, &NanoVGCanvas::OnMouseEnter, this);

	Bind(wxEVT_PAINT, &NanoVGCanvas::OnPaint, this);
	Bind(wxEVT_SIZE, &NanoVGCanvas::OnSize, this);
	Bind(wxEVT_MOUSEWHEEL, &NanoVGCanvas::OnMouseWheel, this);
	Bind(wxEVT_ERASE_BACKGROUND, &NanoVGCanvas::OnEraseBackground, this);

	// Scrollbar interaction events
	Bind(wxEVT_SCROLLWIN_TOP, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_BOTTOM, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_LINEUP, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_LINEDOWN, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_PAGEUP, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_PAGEDOWN, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_THUMBTRACK, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_SCROLLWIN_THUMBRELEASE, &NanoVGCanvas::OnScroll, this);
	Bind(wxEVT_DPI_CHANGED, [this](wxDPIChangedEvent& event) {
		Refresh(false);
		event.Skip();
	});
}

NanoVGCanvas::~NanoVGCanvas() {
	m_animationTimer.Stop();
	if (m_nvg) {
		IMAGE_MANAGER.InvalidateNanoVGContext(m_nvg.get());
	}
	if (m_glContext && MakeContextCurrent()) {
		ClearImageCache();
		m_nvg.reset();
	}
	// Without a current GL context the images cannot be deleted; forget them.
	m_imageCache.ForEachImage([](NvgImageHandle& image) { image.Release(); });
	g_gl_context.UnregisterCanvas(this);
}

void NanoVGCanvas::InitGL() {
	if (m_glInitialized) {
		return;
	}

	m_glContext = std::make_unique<wxGLContext>(this, g_gui.GetGLContext(this));
	if (!m_glContext->IsOK()) {
		m_glContext.reset();
		return;
	}

	if (!MakeContextCurrent()) {
		return;
	}

	if (!gladLoadGL()) {
		return;
	}

	m_nvg.reset(nvgCreateGL3(NVG_ANTIALIAS | NVG_STENCIL_STROKES));
	if (m_nvg) {
		// Load default font - same as TextRenderer for consistency
		TextRenderer::LoadFont(m_nvg.get());
		m_glInitialized = true;
	}
}

bool NanoVGCanvas::MakeContextCurrent() {
	if (!m_glContext) {
		return false;
	}

	if (!g_gl_context.EnsureContextCurrent(*m_glContext, this)) {
		return false;
	}

	g_gl_context.ApplyVSyncIfNeeded(*this);
	return true;
}

void NanoVGCanvas::OnPaint(wxPaintEvent&) {
	wxPaintDC dc(this); // validates the paint event

	InitGL();
	if (!m_nvg || !m_glContext) {
		return;
	}

	if (!MakeContextCurrent()) {
		return;
	}

	int w, h;
	GetClientSize(&w, &h);

	glViewport(0, 0, w, h);

	// Use theme background
	wxColour bg = Theme::Get(Theme::Role::Surface);
	glClearColor(bg.Red() / 255.0f, bg.Green() / 255.0f, bg.Blue() / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

	NVGcontext* vg = m_nvg.get();
	nvgBeginFrame(vg, w, h, GetContentScaleFactor());
	nvgSave(vg);
	nvgTranslate(vg, 0, static_cast<float>(-m_scrollPos));

	// Call subclass implementation
	const uint64_t generation = g_graphics.getGeneration();
	const bool smooth = rme::ui::animation::UseSmoothUiSprites();
	if (smooth != m_smoothFiltering || generation != m_graphicsGeneration) {
		ClearImageCache();
		m_smoothFiltering = smooth;
		m_graphicsGeneration = generation;
	}
	m_animationDelayMs = 0;
	m_paintAnimatedFrames = 0;
	m_animateHovered = false;
	m_animationMode = rme::ui::animation::CurrentMode();
	m_pointerOver = m_animationMode == rme::ui::animation::Mode::OnHover && IsPointerOver();
	OnNanoVGPaint(vg, w, h);

	nvgRestore(vg);
	nvgEndFrame(vg);

	SwapBuffers();

	// Room for every frame of what this paint animates, so in Always mode a full
	// palette does not evict and rebuild its frames at every step.
	m_imageCache.SetLimit(rme::ui::animation::TextureCacheLimit(m_paintAnimatedFrames));
	if (m_animationDelayMs > 0) {
		m_animationTimer.StartOnce(m_animationDelayMs);
	}
}

void NanoVGCanvas::OnAnimationTimer(wxTimerEvent& WXUNUSED(evt)) {
	// A hidden view stops here; it starts again with its next paint. Otherwise the
	// repaint shows the next frame or, with the pointer gone, the first frame and
	// then asks for no more.
	if (!IsShownOnScreen()) {
		return;
	}
	// Always animates without a pointer, so while another program is in front
	// nothing is redrawn; the view checks back now and then and goes on when the
	// editor returns.
	constexpr int kInactiveCheckMs = 500;
	if (m_animationMode == rme::ui::animation::Mode::Always && wxTheApp && !wxTheApp->IsActive()) {
		m_animationTimer.StartOnce(kInactiveCheckMs);
		return;
	}
	Refresh(false);
}

void NanoVGCanvas::OnMouseEnter(wxMouseEvent& evt) {
	// A view that does not repaint on hover still starts the cell under the pointer.
	if (rme::ui::animation::CurrentMode() == rme::ui::animation::Mode::OnHover) {
		Refresh(false);
	}
	evt.Skip();
}

bool NanoVGCanvas::IsPointerOver() const {
	if (!IsShownOnScreen()) {
		return false;
	}
	// The window at the pointer, so a dialog or another program on top counts as away.
	return wxFindWindowAtPoint(wxGetMousePosition()) == static_cast<const wxWindow*>(this);
}

bool NanoVGCanvas::CellAnimates() const {
	using rme::ui::animation::Mode;
	switch (m_animationMode) {
		case Mode::Always:
			return true;
		case Mode::OnHover:
			return m_animateHovered && m_pointerOver;
		case Mode::Off:
		default:
			return false;
	}
}

int NanoVGCanvas::AnimationFrameFor(const GameSprite& sprite) {
	if (!CellAnimates()) {
		return 0;
	}
	NoteAnimatedSprite(sprite);
	return rme::ui::animation::CurrentFrame(sprite);
}

void NanoVGCanvas::NoteAnimatedSprite(const GameSprite& sprite) {
	NoteAnimatedStep(sprite.isAnimated() ? sprite.frames : 0, rme::ui::animation::RepaintDelayMs(sprite));
}

void NanoVGCanvas::NoteAnimatedStep(int frames, int delay_ms) {
	if (delay_ms > 0) {
		if (m_animationDelayMs == 0 || delay_ms < m_animationDelayMs) {
			m_animationDelayMs = delay_ms;
		}
		if (frames > 1) {
			m_paintAnimatedFrames += static_cast<size_t>(frames);
		}
	}
}

void NanoVGCanvas::OnSize(wxSizeEvent& evt) {
	if (HasFlag(wxVSCROLL)) {
		UpdateScrollbar(m_contentHeight);
	}
	Refresh();
	evt.Skip();
}

void NanoVGCanvas::OnMouseWheel(wxMouseEvent& evt) {
	if (!HasFlag(wxVSCROLL)) {
		evt.Skip();
		return;
	}
	ApplyScroll(rme::ui::scroll::AfterWheel(m_scrollPos, evt.GetWheelRotation(), m_scrollStep, m_contentHeight, GetClientSize().y));
}

void NanoVGCanvas::ApplyScroll(int position) {
	if (!HasFlag(wxVSCROLL)) {
		return;
	}
	const rme::ui::scroll::State before = ScrollState();
	m_scrollPos = rme::ui::scroll::Clamp(position, m_contentHeight, GetClientSize().y);
	UpdateScrollbar(m_contentHeight);
	Refresh();
	SyncHoverAtPointer(before);
}

void NanoVGCanvas::SyncHoverAtPointer(rme::ui::scroll::State before) {
	const rme::ui::scroll::State after = ScrollState();
	// The pointer test walks the windows, so it runs only once something moved.
	if (before != after && rme::ui::scroll::HoverNeedsResync(before, after, IsPointerOver(), m_syncingHover)) {
		SendMotionAtPointer();
	}
}

void NanoVGCanvas::QueueHoverResync(rme::ui::scroll::State before) {
	const rme::ui::scroll::State after = ScrollState();
	// A resync running now does not block this one: it runs after that one ends.
	if (m_hoverResyncQueued || before == after || !rme::ui::scroll::HoverNeedsResync(before, after, IsPointerOver(), false)) {
		return;
	}
	m_hoverResyncQueued = true;
	// Pending calls die with the window, so `this` is valid when it runs.
	CallAfter([this] {
		m_hoverResyncQueued = false;
		if (!m_syncingHover && IsPointerOver()) {
			SendMotionAtPointer();
		}
	});
}

void NanoVGCanvas::SendMotionAtPointer() {
	m_syncingHover = true;
	wxMouseEvent motion(wxEVT_MOTION);
	motion.SetState(wxGetMouseState());
	motion.SetPosition(ScreenToClient(wxGetMousePosition()));
	motion.SetEventObject(this);
	motion.SetId(GetId());
	ProcessWindowEvent(motion);
	m_syncingHover = false;
}

void NanoVGCanvas::OnEraseBackground(wxEraseEvent&) {
	// No-op to prevent flicker
}

void NanoVGCanvas::OnScroll(wxScrollWinEvent& evt) {
	const int h = GetClientSize().y;
	const wxEventType type = evt.GetEventType();
	int position = m_scrollPos;

	if (type == wxEVT_SCROLLWIN_TOP) {
		position = 0;
	} else if (type == wxEVT_SCROLLWIN_BOTTOM) {
		position = m_contentHeight;
	} else if (type == wxEVT_SCROLLWIN_LINEUP) {
		position -= m_scrollStep;
	} else if (type == wxEVT_SCROLLWIN_LINEDOWN) {
		position += m_scrollStep;
	} else if (type == wxEVT_SCROLLWIN_PAGEUP) {
		position -= h;
	} else if (type == wxEVT_SCROLLWIN_PAGEDOWN) {
		position += h;
	} else if (type == wxEVT_SCROLLWIN_THUMBTRACK || type == wxEVT_SCROLLWIN_THUMBRELEASE) {
		position = evt.GetPosition();
	}

	ApplyScroll(position);
}

void NanoVGCanvas::SetScrollPosition(int pos) {
	ApplyScroll(pos);
}

int NanoVGCanvas::GetOrCreateItemImage(uint32_t itemId, std::optional<uint16_t> subtype) {
	int frame = 0;
	if (const auto definition = g_item_definitions.get(itemId)) {
		if (const auto* gs = dynamic_cast<GameSprite*>(g_gui.gfx.getSprite(definition.clientId()))) {
			frame = AnimationFrameFor(*gs);
		}
	}
	const uint64_t imageKey = rme::ui::animation::FrameCacheKey(rme::ui::UiSpriteFactory::ItemKey(itemId, subtype), frame);
	if (const rme::ui::CachedImageState cached = GetCachedImage(imageKey); cached.Known()) {
		return cached.Drawable();
	}
	return CreateFrameTexture(imageKey, rme::ui::UiSpriteFactory::Item(itemId, subtype, frame));
}

int NanoVGCanvas::GetOrCreateStaticImage(const std::string& assetPath) {
	NVGcontext* vg = GetNVGContext();
	if (!vg) {
		return 0;
	}

	return IMAGE_MANAGER.GetNanoVGImage(vg, assetPath);
}

int NanoVGCanvas::GetOrCreateSpriteTexture(NVGcontext* vg, Sprite* sprite) {
	if (!sprite) {
		return 0;
	}

	// A creature: its outfit from the shared composition (rme::ui::ComposeOutfit),
	// with the body and the mount on their own idle frames.
	if (auto* creature = dynamic_cast<CreatureSprite*>(sprite)) {
		return GetOrCreateCreatureTexture(*creature);
	}

	GameSprite* gs = dynamic_cast<GameSprite*>(sprite);
	const int frame = gs ? AnimationFrameFor(*gs) : 0;

	// Use full pointer as unique ID for 64-bit systems; each animation frame has its own entry.
	const uint64_t spriteId = rme::ui::animation::FrameCacheKey(gs ? rme::ui::UiSpriteFactory::SpriteKey(*gs) : reinterpret_cast<uint64_t>(sprite), frame);

	// Check cache first
	if (const rme::ui::CachedImageState cached = GetCachedImage(spriteId); cached.Known()) {
		return cached.Drawable();
	}

	// GameSprite: the shared frame from the UI sprite factory.
	if (gs && !gs->spriteList.empty()) {
		return CreateFrameTexture(spriteId, rme::ui::UiSpriteFactory::GameSpriteFrame(*gs, frame));
	}

	// Generic Fallback (Slow Path via wxDC)
	const int tex = CreateGenericSpriteTexture(vg, sprite, spriteId);
	if (tex <= 0) {
		MarkImageMissing(spriteId);
		return 0;
	}
	return tex;
}

int NanoVGCanvas::GetOrCreateCreatureTexture(CreatureSprite& creature) {
	if (!creature.parent) {
		return 0;
	}
	return GetOrCreateOutfitTexture(*creature.parent, creature.outfit);
}

int NanoVGCanvas::GetOrCreateOutfitTexture(GameSprite& sprite, const Outfit& outfit, Direction direction) {
	// Body and mount frames share the frame bits of the key; an outfit whose
	// frames do not fit is shown still and asks for no repaint.
	GameSprite* mount = rme::ui::OutfitMountSprite(outfit);
	int body_frame = 0;
	int mount_frame = 0;
	int frame_token = 0;
	bool body_walking = false;
	bool mount_walking = false;
	if (CellAnimates()) {
		const auto body_target = rme::ui::animation::SelectCreatureAnimationSprite(sprite);
		const auto mount_target = mount ? rme::ui::animation::SelectCreatureAnimationSprite(*mount) : rme::ui::animation::CreatureUiTarget {};
		const int body_frames = body_target.sprite ? static_cast<int>(body_target.sprite->frames) : 0;
		const int mount_frames = mount_target.sprite ? static_cast<int>(mount_target.sprite->frames) : 0;
		if (rme::ui::animation::OutfitTargetFramesFit(body_frames, mount_frames)) {
			const int body_now = body_target.sprite
				? rme::ui::animation::CreatureFrame(*body_target.sprite, body_target.using_walking_group)
				: 0;
			const int mount_now = mount_target.sprite
				? rme::ui::animation::CreatureFrame(*mount_target.sprite, mount_target.using_walking_group)
				: 0;
			if (const auto token = rme::ui::animation::OutfitFrameToken(body_now, mount_now)) {
				body_frame = body_now;
				mount_frame = mount_now;
				frame_token = *token;
				body_walking = body_target.using_walking_group;
				mount_walking = mount_target.using_walking_group;
				if (body_target.sprite) {
					NoteAnimatedStep(
						body_target.sprite->frames,
						rme::ui::animation::CreatureRepaintDelayMs(*body_target.sprite, body_walking)
					);
				}
				if (mount_target.sprite) {
					NoteAnimatedStep(
						mount_target.sprite->frames,
						rme::ui::animation::CreatureRepaintDelayMs(*mount_target.sprite, mount_walking)
					);
				}
			}
		}
	}
	const uint64_t imageKey = rme::ui::animation::FrameCacheKey(
		rme::ui::UiSpriteFactory::OutfitKey(sprite, outfit, direction, body_walking, mount_walking),
		frame_token
	);

	if (const rme::ui::CachedImageState cached = GetCachedImage(imageKey); cached.Known()) {
		return cached.Drawable();
	}
	return CreateFrameTexture(
		imageKey,
		rme::ui::UiSpriteFactory::OutfitFrame(sprite, outfit, direction, body_frame, mount_frame, body_walking, mount_walking)
	);
}

int NanoVGCanvas::CreateFrameTexture(uint64_t key, const rme::ui::SpriteFrame& frame) {
	ScopedGLContext ctx(this);
	// No context yet (asked before the first paint): try again later.
	if (!m_nvg) {
		return 0;
	}
	if (!frame || !frame.visible) {
		MarkImageMissing(key);
		return 0;
	}
	const int flags = rme::ui::animation::UseSmoothUiSprites() ? 0 : NVG_IMAGE_NEAREST;
	const int tex = nvgCreateImageRGBA(m_nvg.get(), frame.width, frame.height, flags, frame.rgba.get());
	if (tex > 0) {
		AddCachedImage(key, tex);
		return tex;
	}
	MarkImageMissing(key);
	return 0;
}

int NanoVGCanvas::GetOrCreateEditorIconTexture(NVGcontext* vg, int editor_icon_id, SpriteSize size) {
	EditorIcon* icon = EditorIconRegistry::GetIcon(editor_icon_id);
	return GetOrCreateEditorIconTexture(vg, icon, size);
}

int NanoVGCanvas::GetOrCreateEditorIconTexture(NVGcontext* vg, EditorIcon* icon, SpriteSize size) {
	if (!icon) {
		return 0;
	}

	uint64_t iconId = reinterpret_cast<uint64_t>(icon) ^ (static_cast<uint64_t>(size) << 32);
	if (const rme::ui::CachedImageState cached = GetCachedImage(iconId); cached.Known()) {
		return cached.Drawable();
	}

	wxBitmap* bmp = icon->getBitmap(size);
	if (!bmp || !bmp->IsOk()) {
		bmp = icon->getBitmap(SPRITE_SIZE_32x32);
		if (!bmp || !bmp->IsOk()) {
			MarkImageMissing(iconId);
			return 0;
		}
	}

	wxImage img = bmp->ConvertToImage();
	if (!img.IsOk()) {
		MarkImageMissing(iconId);
		return 0;
	}

	int w = img.GetWidth();
	int h = img.GetHeight();
	std::vector<uint8_t> rgba(w * h * 4);
	const uint8_t* data = img.GetData();
	const uint8_t* alpha = img.GetAlpha();
	bool hasAlpha = img.HasAlpha();

	std::span<uint8_t> dest(rgba);
	std::span<const uint8_t> src(data, w * h * 3);

	if (hasAlpha && alpha) {
		for (int i : std::views::iota(0, w * h)) {
			dest[i * 4 + 0] = src[i * 3 + 0];
			dest[i * 4 + 1] = src[i * 3 + 1];
			dest[i * 4 + 2] = src[i * 3 + 2];
			dest[i * 4 + 3] = alpha[i];
		}
	} else {
		for (int i : std::views::iota(0, w * h)) {
			dest[i * 4 + 0] = src[i * 3 + 0];
			dest[i * 4 + 1] = src[i * 3 + 1];
			dest[i * 4 + 2] = src[i * 3 + 2];
			dest[i * 4 + 3] = 255;
		}
	}

	int tex = GetOrCreateImage(iconId, rgba.data(), w, h);
	if (tex <= 0) {
		MarkImageMissing(iconId);
		return 0;
	}
	return tex;
}

int NanoVGCanvas::CreateGenericSpriteTexture(NVGcontext* vg, Sprite* sprite, uint64_t spriteId) {
	ImageDimensions sz = sprite->GetSize();
	int w = sz.width;
	int h = sz.height;

	// Determine best SpriteSize for DrawTo
	SpriteSize drawSize = SPRITE_SIZE_32x32;
	if (w <= 16 && h <= 16) {
		drawSize = SPRITE_SIZE_16x16;
	} else if (w > 32 || h > 32) {
		drawSize = SPRITE_SIZE_64x64;
	}

	wxBitmap bmp(w, h);
	// Need a DC to draw
	{
		wxMemoryDC mdc(bmp);
		// Initialize with transparent background
		mdc.SetBackground(wxBrush(wxColor(0, 0, 0), wxBRUSHSTYLE_TRANSPARENT));
		mdc.Clear();
		// Draw at 0,0 with its size
		SpriteIconService::DrawTo(sprite, &mdc, drawSize, 0, 0, w, h);
	}

	wxImage img = bmp.ConvertToImage();
	if (!img.IsOk()) {
		return 0;
	}

	// Convert to RGBA
	std::vector<uint8_t> rgba(w * h * 4);
	const uint8_t* data = img.GetData();
	const uint8_t* alpha = img.GetAlpha();
	bool hasAlpha = img.HasAlpha();

	std::span<uint8_t> dest(rgba);
	std::span<const uint8_t> src(data, w * h * 3);

	bool hasVisiblePixels = false;
	if (hasAlpha && alpha) {
		for (int i : std::views::iota(0, w * h)) {
			dest[i * 4 + 0] = src[i * 3 + 0];
			dest[i * 4 + 1] = src[i * 3 + 1];
			dest[i * 4 + 2] = src[i * 3 + 2];
			dest[i * 4 + 3] = alpha[i];
			if (alpha[i] > 0) {
				hasVisiblePixels = true;
			}
		}
	} else {
		for (int i : std::views::iota(0, w * h)) {
			dest[i * 4 + 0] = src[i * 3 + 0];
			dest[i * 4 + 1] = src[i * 3 + 1];
			dest[i * 4 + 2] = src[i * 3 + 2];
			dest[i * 4 + 3] = 255;
		}
		hasVisiblePixels = (w > 0 && h > 0);
	}

	if (!hasVisiblePixels) {
		return 0;
	}

	return GetOrCreateImage(spriteId, rgba.data(), w, h);
}

void NanoVGCanvas::UpdateScrollbar(int contentHeight) {
	if (!HasFlag(wxVSCROLL)) {
		m_contentHeight = 0;
		m_scrollPos = 0;
		return;
	}
	const rme::ui::scroll::State before = ScrollState();
	m_contentHeight = contentHeight;
	m_layoutWidth = GetClientSize().x;
	const int h = GetClientSize().y;
	m_scrollPos = rme::ui::scroll::Clamp(m_scrollPos, contentHeight, h);
	SetScrollbar(wxVERTICAL, m_scrollPos, h, contentHeight);
	QueueHoverResync(before);
}

int NanoVGCanvas::GetOrCreateImage(uint64_t id, const uint8_t* data, int width, int height) {
	ScopedGLContext ctx(this);
	if (!m_nvg) {
		return 0;
	}

	if (const rme::ui::CachedImageState cached = m_imageCache.Find(id); cached.Known()) {
		return cached.Drawable();
	}

	const int flags = rme::ui::animation::UseSmoothUiSprites() ? 0 : NVG_IMAGE_NEAREST;
	int tex = nvgCreateImageRGBA(m_nvg.get(), width, height, flags, data);
	if (tex > 0) {
		AddCachedImage(id, tex);
	}
	return tex;
}

void NanoVGCanvas::DeleteCachedImage(uint64_t id) {
	ScopedGLContext ctx(this);
	if (!m_nvg) {
		return;
	}

	m_imageCache.Erase(id); // the handle deletes the image
}

void NanoVGCanvas::AddCachedImage(uint64_t id, int imageHandle) {
	if (imageHandle <= 0) {
		return;
	}
	ScopedGLContext ctx(this);
	// Owned before the cache allocates, so a failed insert deletes the image instead of leaking it.
	m_imageCache.Put(id, NvgImageHandle(m_nvg.get(), imageHandle)); // evictions delete their images
}

void NanoVGCanvas::MarkImageMissing(uint64_t id) {
	ScopedGLContext ctx(this); // an eviction may delete an image
	m_imageCache.PutMissing(id);
}

void NanoVGCanvas::ClearImageCache() {
	ScopedGLContext ctx(this);
	if (!m_nvg) {
		return;
	}

	m_imageCache.Clear(); // each handle deletes its image
}

rme::ui::CachedImageState NanoVGCanvas::GetCachedImage(uint64_t id) const {
	return m_imageCache.Find(id); // no GL call: a lookup only
}

wxSize NanoVGCanvas::DoGetBestClientSize() const {
	return FromDIP(wxSize(200, 200));
}
