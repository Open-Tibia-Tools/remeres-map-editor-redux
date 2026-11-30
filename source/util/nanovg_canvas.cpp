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
	if (m_glContext) {
		if (MakeContextCurrent()) {
			ClearImageCache();
		}
	}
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

	SetCurrent(*m_glContext);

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
	m_maxCacheSize = rme::ui::animation::TextureCacheLimit(m_paintAnimatedFrames);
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
	const int delay = rme::ui::animation::RepaintDelayMs(sprite);
	if (delay > 0 && (m_animationDelayMs == 0 || delay < m_animationDelayMs)) {
		m_animationDelayMs = delay;
	}
	if (sprite.isAnimated()) {
		m_paintAnimatedFrames += sprite.frames;
	}
}

void NanoVGCanvas::OnSize(wxSizeEvent& evt) {
	UpdateScrollbar(m_contentHeight);
	Refresh();
	evt.Skip();
}

void NanoVGCanvas::OnMouseWheel(wxMouseEvent& evt) {
	int rotation = evt.GetWheelRotation();
	m_scrollPos -= (rotation / 120) * m_scrollStep;

	int maxScroll = std::max(0, m_contentHeight - GetClientSize().y);
	m_scrollPos = std::clamp(m_scrollPos, 0, maxScroll);

	UpdateScrollbar(m_contentHeight);
	Refresh();
}

void NanoVGCanvas::OnEraseBackground(wxEraseEvent&) {
	// No-op to prevent flicker
}

void NanoVGCanvas::OnScroll(wxScrollWinEvent& evt) {
	int h = GetClientSize().y;
	int maxScroll = std::max(0, m_contentHeight - h);

	wxEventType type = evt.GetEventType();

	if (type == wxEVT_SCROLLWIN_TOP) {
		m_scrollPos = 0;
	} else if (type == wxEVT_SCROLLWIN_BOTTOM) {
		m_scrollPos = maxScroll;
	} else if (type == wxEVT_SCROLLWIN_LINEUP) {
		m_scrollPos = std::max(0, m_scrollPos - m_scrollStep);
	} else if (type == wxEVT_SCROLLWIN_LINEDOWN) {
		m_scrollPos = std::min(maxScroll, m_scrollPos + m_scrollStep);
	} else if (type == wxEVT_SCROLLWIN_PAGEUP) {
		m_scrollPos = std::max(0, m_scrollPos - h);
	} else if (type == wxEVT_SCROLLWIN_PAGEDOWN) {
		m_scrollPos = std::min(maxScroll, m_scrollPos + h);
	} else if (type == wxEVT_SCROLLWIN_THUMBTRACK || type == wxEVT_SCROLLWIN_THUMBRELEASE) {
		m_scrollPos = evt.GetPosition();
	}

	m_scrollPos = std::clamp(m_scrollPos, 0, maxScroll);
	UpdateScrollbar(m_contentHeight);
	Refresh();
}

void NanoVGCanvas::SetScrollPosition(int pos) {
	int maxScroll = std::max(0, m_contentHeight - GetClientSize().y);
	m_scrollPos = std::clamp(pos, 0, maxScroll);
	UpdateScrollbar(m_contentHeight);
	Refresh();
}

int NanoVGCanvas::GetOrCreateItemImage(uint16_t itemId, std::optional<uint16_t> subtype) {
	const auto slot = NvgUtils::GetCompositeSlot(itemId, subtype);
	int frame = 0;
	if (const auto definition = g_item_definitions.get(itemId)) {
		if (const auto* gs = dynamic_cast<GameSprite*>(g_gui.gfx.getSprite(definition.clientId()))) {
			frame = AnimationFrameFor(*gs);
		}
	}
	// m_imageCache is shared with outfit (bit 63), icon and sprite pointer keys.
	// Tag item keys so their 26-bit range cannot overlap those spaces.
	constexpr uint64_t kItemImageKeyTag = 1ULL << 62;
	const uint64_t imageKey = rme::ui::animation::FrameCacheKey(kItemImageKeyTag | slot.CacheKey(itemId), frame);
	int tex = GetCachedImage(imageKey);
	if (tex != 0) {
		return (tex > 0) ? tex : 0;
	}

	NVGcontext* vg = GetNVGContext();
	if (!vg) {
		return 0;
	}

	tex = NvgUtils::CreateItemTexture(vg, itemId, subtype, frame);
	if (tex > 0) {
		AddCachedImage(imageKey, tex);
	} else {
		AddCachedImage(imageKey, -1);
	}
	return (tex > 0) ? tex : 0;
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
	const uint64_t spriteId = rme::ui::animation::FrameCacheKey(reinterpret_cast<uint64_t>(sprite), frame);

	// Check cache first
	int existingTex = GetCachedImage(spriteId);
	if (existingTex != 0) {
		return (existingTex > 0) ? existingTex : 0;
	}

	int tex = 0;
	// GameSprite: RGBA access (Fast Path)
	if (gs && !gs->spriteList.empty()) {
		tex = CreateGameSpriteTexture(vg, gs, spriteId, std::nullopt, frame);
	} else {
		// Generic Fallback (Slow Path via wxDC)
		tex = CreateGenericSpriteTexture(vg, sprite, spriteId);
	}

	if (tex <= 0) {
		AddCachedImage(spriteId, -1);
		return 0;
	}

	return tex;
}

int NanoVGCanvas::GetOrCreateCreatureTexture(CreatureSprite& creature) {
	if (!creature.parent) {
		return 0;
	}
	return GetOrCreateOutfitTexture(reinterpret_cast<uint64_t>(&creature), *creature.parent, creature.outfit);
}

int NanoVGCanvas::GetOrCreateOutfitTexture(uint64_t key, GameSprite& sprite, const Outfit& outfit) {
	// Body and mount frames share the frame bits of the key; an outfit whose
	// frames do not fit is shown still and asks for no repaint.
	GameSprite* mount = rme::ui::OutfitMountSprite(outfit);
	int body_frame = 0;
	int mount_frame = 0;
	int frame_token = 0;
	if (CellAnimates()) {
		const int body_now = rme::ui::animation::CurrentFrame(sprite);
		const int mount_now = mount ? rme::ui::animation::CurrentFrame(*mount) : 0;
		if (const auto token = rme::ui::animation::OutfitFrameToken(body_now, mount_now)) {
			body_frame = body_now;
			mount_frame = mount_now;
			frame_token = *token;
			NoteAnimatedSprite(sprite);
			if (mount) {
				NoteAnimatedSprite(*mount);
			}
		}
	}
	const uint64_t imageKey = rme::ui::animation::FrameCacheKey(key, frame_token);

	const int cached = GetCachedImage(imageKey);
	if (cached != 0) {
		return (cached > 0) ? cached : 0;
	}

	const auto composite = rme::ui::ComposeOutfit(sprite, outfit, SOUTH, body_frame, mount_frame);
	const int tex = (composite && composite.visible) ? GetOrCreateImage(imageKey, composite.rgba.get(), composite.width, composite.height) : 0;
	if (tex <= 0) {
		AddCachedImage(imageKey, -1);
		return 0;
	}
	return tex;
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
	int existingTex = GetCachedImage(iconId);
	if (existingTex != 0) {
		return (existingTex > 0) ? existingTex : 0;
	}

	wxBitmap* bmp = icon->getBitmap(size);
	if (!bmp || !bmp->IsOk()) {
		bmp = icon->getBitmap(SPRITE_SIZE_32x32);
		if (!bmp || !bmp->IsOk()) {
			AddCachedImage(iconId, -1);
			return 0;
		}
	}

	wxImage img = bmp->ConvertToImage();
	if (!img.IsOk()) {
		AddCachedImage(iconId, -1);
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
		AddCachedImage(iconId, -1);
		return 0;
	}
	return tex;
}

int NanoVGCanvas::CreateGameSpriteTexture(NVGcontext* vg, GameSprite* gs, uint64_t spriteId, std::optional<bool> is_stackable_opt, int frame) {
	if (!gs) {
		return 0;
	}
	// One composition for every UI view (NvgUtils::CreateCompositeRGBA): the
	// same pattern choice (stack pile, hangable side) as the item textures.
	int w = 0;
	int h = 0;
	const auto composite = NvgUtils::CreateCompositeRGBA(*gs, w, h, is_stackable_opt, std::nullopt, std::nullopt, frame);
	if (!composite) {
		return 0;
	}
	return GetOrCreateImage(spriteId, composite.get(), w, h);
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
	m_contentHeight = contentHeight;
	int h = GetClientSize().y;
	int maxScroll = std::max(0, contentHeight - h);
	m_scrollPos = std::clamp(m_scrollPos, 0, maxScroll);
	SetScrollbar(wxVERTICAL, m_scrollPos, h, contentHeight);
}

int NanoVGCanvas::GetOrCreateImage(uint64_t id, const uint8_t* data, int width, int height) {
	ScopedGLContext ctx(this);
	if (!m_nvg) {
		return 0;
	}

	auto it = m_imageCache.find(id);
	if (it != m_imageCache.end()) {
		m_lruList.splice(m_lruList.begin(), m_lruList, it->second.lru);
		return it->second.handle;
	}

	int tex = nvgCreateImageRGBA(m_nvg.get(), width, height, NVG_IMAGE_NEAREST, data);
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

	auto it = m_imageCache.find(id);
	if (it != m_imageCache.end()) {
		if (it->second.handle > 0) {
			nvgDeleteImage(m_nvg.get(), it->second.handle);
		}
		m_lruList.erase(it->second.lru);
		m_imageCache.erase(it);
	}
}

void NanoVGCanvas::AddCachedImage(uint64_t id, int imageHandle) {
	if (imageHandle != 0) {
		ScopedGLContext ctx(this);
		auto it = m_imageCache.find(id);
		if (it != m_imageCache.end()) {
			if (it->second.handle > 0 && m_nvg) {
				nvgDeleteImage(m_nvg.get(), it->second.handle);
			}
			m_lruList.erase(it->second.lru);
			m_imageCache.erase(it);
		}

		// Evict while over the limit (it shrinks again once fewer frames animate)
		while (m_imageCache.size() >= m_maxCacheSize && !m_lruList.empty()) {
			uint64_t last = m_lruList.back();
			auto lastIt = m_imageCache.find(last);
			if (lastIt != m_imageCache.end()) {
				if (lastIt->second.handle > 0 && m_nvg) {
					nvgDeleteImage(m_nvg.get(), lastIt->second.handle);
				}
				m_imageCache.erase(lastIt);
			}
			m_lruList.pop_back();
		}

		m_lruList.push_front(id);
		m_imageCache[id] = CachedImage { imageHandle, m_lruList.begin() };
	}
}

void NanoVGCanvas::ClearImageCache() {
	ScopedGLContext ctx(this);
	if (!m_nvg) {
		return;
	}

	for (const auto& [id, entry] : m_imageCache) {
		if (entry.handle > 0) {
			nvgDeleteImage(m_nvg.get(), entry.handle);
		}
	}
	m_imageCache.clear();
	m_lruList.clear();
}

int NanoVGCanvas::GetCachedImage(uint64_t id) const {
	// Const-cast to call MakeContextCurrent if needed, or just assume it's for lookup
	// Actually GetCachedImage doesn't call GL, it just looks in the map.
	// So it's fine.
	auto it = m_imageCache.find(id);
	if (it != m_imageCache.end()) {
		m_lruList.splice(m_lruList.begin(), m_lruList, it->second.lru);
		return it->second.handle;
	}
	return 0;
}

wxSize NanoVGCanvas::DoGetBestClientSize() const {
	return FromDIP(wxSize(200, 200));
}
