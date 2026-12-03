#include "rendering/core/text_renderer.h"

// GLAD must be included before NanoVG
#include <glad/glad.h>

#include <nanovg.h>
#include <nanovg_gl.h>

#include <array>
#include <fstream>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <spdlog/spdlog.h>

namespace {

	// Buffers to hold font data in memory; NanoVG references them for the lifetime of the app.
	std::vector<uint8_t> g_sans_font_data;
	std::vector<uint8_t> g_bold_font_data;
	std::once_flag g_sans_load_flag;
	std::once_flag g_bold_load_flag;

	void loadFirstAvailableFont(std::span<const std::string_view> paths, std::vector<uint8_t>& out_data, std::string_view label) {
		for (const std::string_view path : paths) {
			std::ifstream file(std::string(path), std::ios::binary | std::ios::ate);
			if (!file.is_open()) {
				continue;
			}
			const std::streamsize size = file.tellg();
			if (size <= 0) {
				continue;
			}
			file.seekg(0, std::ios::beg);
			out_data.resize(static_cast<size_t>(size));
			if (file.read(reinterpret_cast<char*>(out_data.data()), size)) {
				return;
			}
			out_data.clear();
		}
		spdlog::error("TextRenderer: Failed to load any font for '{}'.", label);
	}

	[[nodiscard]] std::optional<int> ensureFontRegistered(NVGcontext* vg, const char* face_name, std::vector<uint8_t>& data) {
		const int existing = nvgFindFont(vg, face_name);
		if (existing >= 0) {
			return existing;
		}
		if (data.empty()) {
			return std::nullopt;
		}
		// nvgCreateFontMem does NOT copy the data, so the backing buffer must persist.
		const int handle = nvgCreateFontMem(vg, face_name, data.data(), static_cast<int>(data.size()), 0);
		if (handle < 0) {
			spdlog::error("TextRenderer: Could not create font '{}' from memory.", face_name);
			return std::nullopt;
		}
		return handle;
	}

} // namespace

void TextRenderer::LoadFont(NVGcontext* vg) {
	if (!vg) {
		return;
	}

	std::call_once(g_sans_load_flag, []() {
		constexpr std::array<std::string_view, 8> kSansPaths = {
			"C:\\Windows\\Fonts\\verdana.ttf",
			"C:\\Windows\\Fonts\\arial.ttf",
			"/usr/share/fonts/truetype/msttcorefonts/Verdana.ttf",
			"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
			"/usr/share/fonts/TTF/DejaVuSans.ttf",
			"/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
			"/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
			"/System/Library/Fonts/Supplemental/Verdana.ttf"
		};
		loadFirstAvailableFont(kSansPaths, g_sans_font_data, "sans");
	});

	std::call_once(g_bold_load_flag, []() {
		constexpr std::array<std::string_view, 8> kBoldPaths = {
			"C:\\Windows\\Fonts\\verdanab.ttf",
			"C:\\Windows\\Fonts\\arialbd.ttf",
			"/usr/share/fonts/truetype/msttcorefonts/Verdana_Bold.ttf",
			"/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
			"/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
			"/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
			"/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
			"/System/Library/Fonts/Supplemental/Verdana Bold.ttf"
		};
		loadFirstAvailableFont(kBoldPaths, g_bold_font_data, "creature");
	});

	const std::optional<int> sans_font = ensureFontRegistered(vg, "sans", g_sans_font_data);

	std::vector<uint8_t>& bold_or_fallback = g_bold_font_data.empty() ? g_sans_font_data : g_bold_font_data;
	const std::optional<int> creature_font = ensureFontRegistered(vg, "creature", bold_or_fallback);
	const std::optional<int> sans_bold_font = ensureFontRegistered(vg, "sans-bold", bold_or_fallback);

	if (sans_font.has_value()) {
		if (creature_font.has_value() && *creature_font != *sans_font) {
			nvgAddFallbackFontId(vg, *creature_font, *sans_font);
		}
		if (sans_bold_font.has_value() && *sans_bold_font != *sans_font) {
			nvgAddFallbackFontId(vg, *sans_bold_font, *sans_font);
		}
	}
}

void TextRenderer::BeginFrame(NVGcontext* vg, int width, int height, float pixelRatio) {
	if (!vg) {
		return;
	}
	nvgBeginFrame(vg, static_cast<float>(width), static_cast<float>(height), pixelRatio);
}

void TextRenderer::EndFrame(NVGcontext* vg) {
	if (!vg) {
		return;
	}
	nvgEndFrame(vg);
}

void TextRenderer::DrawText(NVGcontext* vg, int x, int y, const std::string& text, const glm::vec4& color, float fontSize) {
	if (!vg) {
		return;
	}

	nvgFontSize(vg, fontSize);
	nvgFontFace(vg, "sans");
	nvgFillColor(vg, nvgRGBAf(color.r, color.g, color.b, color.a));
	nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
	nvgText(vg, static_cast<float>(x), static_cast<float>(y), text.c_str(), nullptr);
}

void TextRenderer::DrawTextBox(NVGcontext* vg, int x, int y, int width, const std::string& text, const glm::vec4& color, float fontSize) {
	if (!vg) {
		return;
	}

	nvgFontSize(vg, fontSize);
	nvgFontFace(vg, "sans");
	nvgFillColor(vg, nvgRGBAf(color.r, color.g, color.b, color.a));
	nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
	nvgTextBox(vg, static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), text.c_str(), nullptr);
}

void TextRenderer::DrawRect(NVGcontext* vg, int x, int y, int w, int h, const glm::vec4& color) {
	if (!vg) {
		return;
	}

	nvgBeginPath(vg);
	nvgRect(vg, static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h));
	nvgFillColor(vg, nvgRGBAf(color.r, color.g, color.b, color.a));
	nvgFill(vg);
}
