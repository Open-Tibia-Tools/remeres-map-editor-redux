#include "app/main.h"
#include "util/grid_cell_renderer.h"
#include "item_definitions/core/item_definition_types.h"
#include "util/nvg_utils.h"
#include "ui/theme.h"

namespace rme::ui::grid {

	namespace {
		// Hover reaction: the card grows by up to two pixels a side and its
		// shadow deepens as the animation runs.
		constexpr float kHoverGrow = 2.0f;
		constexpr float kHoverShadowAlphaBase = 20.0f;
		constexpr float kHoverShadowAlphaFactor = 64.0f;
		constexpr float kHoverShadowBlurBase = 6.0f;
		constexpr float kHoverShadowBlurFactor = 4.0f;

		std::string ToUtf8(const wxString& text) {
			return std::string(text.ToUTF8());
		}

		// Width of a string in the current NanoVG font.
		float TextWidth(NVGcontext* vg, const std::string& text) {
			float bounds[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			nvgTextBounds(vg, 0.0f, 0.0f, text.c_str(), nullptr, bounds);
			return bounds[2] - bounds[0];
		}
	} // namespace

	void LabelCache::Clear() {
		m_entries.clear();
	}

	const CellLabel& LabelCache::Get(NVGcontext* vg, const wxString& text, float maxWidth) {
		const std::string utf8 = ToUtf8(text);
		const std::string key = utf8 + '\x1f' + std::to_string(static_cast<int>(maxWidth));

		if (const auto cached = m_entries.find(key); cached != m_entries.end()) {
			return cached->second;
		}

		CellLabel label;
		if (!text.IsEmpty() && TextWidth(vg, utf8) > maxWidth) {
			wxString line1;
			wxString line2;

			// Prefer breaking at the "id - name" delimiter when the prefix fits.
			const int dashPos = text.Find(" - ");
			if (dashPos != wxNOT_FOUND && dashPos > 0) {
				const wxString prefix = text.substr(0, dashPos);
				if (TextWidth(vg, ToUtf8(prefix)) <= maxWidth) {
					line1 = prefix;
					line2 = text.substr(dashPos + 3);
				}
			}

			if (line1.empty()) {
				// Otherwise break on the last word boundary that still fits.
				int bestSplit = -1;
				const int length = static_cast<int>(text.length());
				for (int index = 1; index < length; ++index) {
					const wxChar character = text[index];
					if (character != ' ' && character != '-') {
						continue;
					}
					const wxString candidate = text.substr(0, character == '-' ? index + 1 : index);
					if (TextWidth(vg, ToUtf8(candidate)) <= maxWidth) {
						bestSplit = index;
					} else {
						break;
					}
				}

				if (bestSplit != -1) {
					if (text[bestSplit] == '-') {
						line1 = text.substr(0, bestSplit + 1);
						line2 = text.substr(bestSplit + 1);
					} else {
						line1 = text.substr(0, bestSplit);
						line2 = text.substr(bestSplit + 1);
					}
				} else {
					// No boundary fits: drop characters until it does.
					wxString candidate = text;
					while (candidate.length() > 1) {
						candidate.RemoveLast();
						if (TextWidth(vg, ToUtf8(candidate)) <= maxWidth) {
							line1 = candidate;
							line2 = text.substr(candidate.length());
							break;
						}
					}
					if (line1.empty()) {
						line1 = text.substr(0, 1);
						line2 = text.substr(1);
					}
				}
			}

			// Trim the separator we broke on.
			while (!line1.empty() && (line1.Last() == ' ' || line1.Last() == '-' || line1.Last() == '\t')) {
				line1.RemoveLast();
			}
			while (!line2.empty() && (line2[0] == ' ' || line2[0] == '-' || line2[0] == '\t')) {
				line2.Remove(0, 1);
			}

			label.line1 = ToUtf8(line1);
			if (!line2.empty()) {
				if (const std::string utf8Line2 = ToUtf8(line2); TextWidth(vg, utf8Line2) <= maxWidth) {
					label.line2 = utf8Line2;
				} else {
					label.line2 = "...";
					wxString truncated = line2;
					while (truncated.length() > 1) {
						truncated.RemoveLast();
						const wxString candidate = truncated + "...";
						if (TextWidth(vg, ToUtf8(candidate)) <= maxWidth) {
							label.line2 = ToUtf8(candidate);
							break;
						}
					}
				}
			}
		} else {
			label.line1 = utf8;
		}

		return m_entries.emplace(key, std::move(label)).first->second;
	}

	NVGcolor GetStandardCategoryColor(Theme::Role role) {
		return NvgColor(role);
	}

	NVGcolor GetStandardCategoryColor(const Brush* brush) {
		return GetStandardCategoryColor(Theme::GetBrushCategoryRole(brush));
	}

	void DrawDogEarBadge(NVGcontext* vg, const wxRect& iconRect, NVGcolor categoryColor) {
		const float sizeDelta = static_cast<float>(std::max(0, iconRect.width - 32));
		const float triSize = std::round(6.0f + sizeDelta * (4.0f / 64.0f));
		const float bx = static_cast<float>(iconRect.x + 1);
		const float by = static_cast<float>(iconRect.y + iconRect.height - 1);

		nvgBeginPath(vg);
		nvgMoveTo(vg, bx, by);
		nvgLineTo(vg, bx, by - triSize);
		nvgLineTo(vg, bx + triSize, by);
		nvgClosePath(vg);
		nvgFillColor(vg, categoryColor);
		nvgFill(vg);
	}

	void DrawDecayBadge(NVGcontext* vg, const wxRect& iconRect, ItemDecayState state) {
		if (state == ItemDecayState::Permanent) {
			return;
		}
		const bool severe = state == ItemDecayState::Vanishes || state == ItemDecayState::Invalid;
		const float sizeDelta = static_cast<float>(std::max(0, iconRect.width - 32));
		const float size = std::round(11.0f + sizeDelta * (5.0f / 96.0f));
		const float x = static_cast<float>(iconRect.x + 1);
		const float y = static_cast<float>(iconRect.y + 1);
		const float cx = x + size / 2.0f;
		const float cy = y + size / 2.0f;
		const float r = size / 2.0f;

		nvgSave(vg);
		nvgBeginPath(vg);
		nvgCircle(vg, cx, cy, r);
		nvgFillColor(vg, NvgColor(severe ? Theme::Role::Error : Theme::Role::Warning));
		nvgFill(vg);
		nvgStrokeColor(vg, NvgColor(Theme::Role::Border, 200));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		const NVGcolor glyph = NvgColor(Theme::Role::TextOnAccent);
		const float g = r * 0.5f;
		nvgStrokeColor(vg, glyph);
		nvgFillColor(vg, glyph);
		nvgStrokeWidth(vg, std::max(1.4f, size / 8.0f));
		nvgLineCap(vg, NVG_ROUND);
		nvgLineJoin(vg, NVG_ROUND);
		switch (state) {
			case ItemDecayState::Transforms:
				nvgBeginPath(vg);
				nvgMoveTo(vg, cx - g, cy);
				nvgLineTo(vg, cx + g, cy);
				nvgMoveTo(vg, cx + g * 0.1f, cy - g * 0.8f);
				nvgLineTo(vg, cx + g, cy);
				nvgLineTo(vg, cx + g * 0.1f, cy + g * 0.8f);
				nvgStroke(vg);
				break;
			case ItemDecayState::Vanishes:
				nvgBeginPath(vg);
				nvgMoveTo(vg, cx - g * 0.8f, cy - g * 0.8f);
				nvgLineTo(vg, cx + g * 0.8f, cy + g * 0.8f);
				nvgMoveTo(vg, cx + g * 0.8f, cy - g * 0.8f);
				nvgLineTo(vg, cx - g * 0.8f, cy + g * 0.8f);
				nvgStroke(vg);
				break;
			case ItemDecayState::Loop: {
				const float ar = g * 1.05f;
				nvgBeginPath(vg);
				nvgArc(vg, cx, cy, ar, -NVG_PI * 0.15f, NVG_PI * 1.45f, NVG_CW);
				nvgStroke(vg);
				// Arrow head at the start of the arc, pointing along it.
				const float hx = cx + ar * std::cos(-NVG_PI * 0.15f);
				const float hy = cy + ar * std::sin(-NVG_PI * 0.15f);
				nvgBeginPath(vg);
				nvgMoveTo(vg, hx - g * 0.75f, hy - g * 0.15f);
				nvgLineTo(vg, hx, hy);
				nvgLineTo(vg, hx + g * 0.1f, hy - g * 0.8f);
				nvgStroke(vg);
				break;
			}
			case ItemDecayState::Invalid:
				nvgFontSize(vg, size * 0.95f);
				nvgFontFace(vg, "sans");
				nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
				nvgText(vg, cx, cy + 0.5f, "?", nullptr);
				break;
			case ItemDecayState::Permanent:
				break;
		}
		nvgRestore(vg);
	}

	wxRect DrawCardChrome(
		NVGcontext* vg,
		const wxRect& cell,
		bool selected,
		bool hovered,
		float /*hoverAnim*/,
		bool showLabels
	) {
		const float x = static_cast<float>(cell.x);
		const float y = static_cast<float>(cell.y);
		const float w = static_cast<float>(cell.width);
		const float h = static_cast<float>(cell.height);
		const float iconH = showLabels ? w : h;

		const bool isLightTheme = (Theme::Get(Theme::Role::Surface).Red() > 128);

		NVGcolor shadowColor;
		NVGcolor lipColor;
		NVGcolor wellBg;
		NVGcolor divShadow;
		NVGcolor divLip;

		if (isLightTheme) {
			shadowColor = nvgRGBA(180, 184, 192, 255);
			lipColor = nvgRGBA(255, 255, 255, 255);
			wellBg = hovered ? nvgRGBA(255, 255, 255, 255) : nvgRGBA(242, 244, 248, 255);
			divShadow = nvgRGBA(205, 210, 218, 255);
			divLip = nvgRGBA(255, 255, 255, 255);
		} else {
			shadowColor = nvgRGBA(14, 15, 17, 255);
			lipColor = nvgRGBA(52, 56, 64, 255);
			wellBg = hovered ? nvgRGBA(34, 37, 43, 255) : nvgRGBA(22, 24, 27, 255);
			divShadow = nvgRGBA(14, 15, 17, 255);
			divLip = nvgRGBA(46, 50, 58, 255);
		}

		// 1. Classic Inset 1px Outer Sunken Groove
		nvgBeginPath(vg);
		nvgMoveTo(vg, x, y + h);
		nvgLineTo(vg, x, y);
		nvgLineTo(vg, x + w, y);
		nvgStrokeColor(vg, shadowColor);
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		nvgBeginPath(vg);
		nvgMoveTo(vg, x + w - 0.5f, y);
		nvgLineTo(vg, x + w - 0.5f, y + h - 0.5f);
		nvgLineTo(vg, x, y + h - 0.5f);
		nvgStrokeColor(vg, lipColor);
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		// 2. Well Background filling entire card
		nvgBeginPath(vg);
		nvgRect(vg, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f);
		nvgFillColor(vg, wellBg);
		nvgFill(vg);

		// 3. Label Row Divider (if labels are shown)
		if (showLabels) {
			const float divY = y + iconH;
			nvgBeginPath(vg);
			nvgMoveTo(vg, x + 1.0f, divY - 0.5f);
			nvgLineTo(vg, x + w - 1.0f, divY - 0.5f);
			nvgStrokeColor(vg, divShadow);
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			nvgBeginPath(vg);
			nvgMoveTo(vg, x + 1.0f, divY + 0.5f);
			nvgLineTo(vg, x + w - 1.0f, divY + 0.5f);
			nvgStrokeColor(vg, divLip);
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);
		}

		// 4. Selection: 2px Blue Frame around entire card
		if (selected) {
			nvgBeginPath(vg);
			nvgRect(vg, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f);
			nvgStrokeColor(vg, NvgUtils::ToNvColor(Theme::Get(Theme::Role::Accent)));
			nvgStrokeWidth(vg, 2.0f);
			nvgStroke(vg);
		}

		return cell;
	}

	void DrawCellIcon(NVGcontext* vg, const wxRect& iconRect, int texture, rme::rendering::TileIndicatorType badge) {
		if (badge != rme::rendering::TileIndicatorType::None) {
			rme::rendering::DrawNanoVGIndicatorBadge(vg, badge, static_cast<float>(iconRect.x), static_cast<float>(iconRect.y), static_cast<float>(iconRect.width));
			return;
		}

		const wxColour textColour = Theme::Get(Theme::Role::Text);

		if (texture <= 0) {
			// Placeholder for entries without a sprite.
			nvgBeginPath(vg);
			nvgRect(vg, static_cast<float>(iconRect.x), static_cast<float>(iconRect.y), static_cast<float>(iconRect.width), static_cast<float>(iconRect.height));
			nvgFillColor(vg, nvgRGBA(textColour.Red(), textColour.Green(), textColour.Blue(), 12));
			nvgFill(vg);
			nvgStrokeColor(vg, nvgRGBA(textColour.Red(), textColour.Green(), textColour.Blue(), 40));
			nvgStrokeWidth(vg, 1.0f);
			nvgStroke(vg);

			nvgFontSize(vg, static_cast<float>(iconRect.width) * 0.45f);
			nvgFontFace(vg, "sans");
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgFillColor(vg, nvgRGBA(textColour.Red(), textColour.Green(), textColour.Blue(), 120));
			nvgText(vg, iconRect.x + iconRect.width / 2.0f, iconRect.y + iconRect.height / 2.0f, "?", nullptr);
			return;
		}

		// The sprite always fills the icon box: the icon size setting is the
		// zoom factor, so a 32px tile is drawn at 64 or 128 when asked for.
		const float drawX = static_cast<float>(iconRect.x);
		const float drawY = static_cast<float>(iconRect.y);
		const float drawWidth = static_cast<float>(iconRect.width);
		const float drawHeight = static_cast<float>(iconRect.height);

		nvgBeginPath(vg);
		nvgRect(vg, drawX, drawY, drawWidth, drawHeight);
		nvgFillPaint(vg, nvgImagePattern(vg, drawX, drawY, drawWidth, drawHeight, 0.0f, texture, 1.0f));
		nvgFill(vg);
	}

	void DrawCellLabel(NVGcontext* vg, const wxRect& cell, const wxString& text, bool selected, LabelCache& cache) {
		if (text.IsEmpty()) {
			return;
		}

		nvgFontSize(vg, static_cast<float>(kLabelFontSize));
		nvgFontFace(vg, "sans");

		const CellLabel& label = cache.Get(vg, text, static_cast<float>(cell.width - 4));

		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, NvgUtils::ToNvColor(Theme::Get(Theme::Role::Text)));

		const float centreX = cell.x + cell.width / 2.0f;
		const float labelTop = static_cast<float>(cell.y + cell.height - kLabelHeight);

		if (label.line2.empty()) {
			nvgText(vg, centreX, labelTop + kLabelHeight / 2.0f, label.line1.c_str(), nullptr);
		} else {
			nvgText(vg, centreX, labelTop + 9.0f, label.line1.c_str(), nullptr);
			nvgText(vg, centreX, labelTop + 23.0f, label.line2.c_str(), nullptr);
		}
	}

	void DrawRemoveBadge(NVGcontext* vg, const wxRect& cell, bool hovered) {
		const float size = static_cast<float>(kBadgeSize);
		const float x = static_cast<float>(cell.GetRight()) - size - 2.0f;
		const float y = static_cast<float>(cell.y) + 2.0f;

		nvgBeginPath(vg);
		nvgRect(vg, x, y, size, size);
		nvgFillColor(vg, hovered ? NvgColor(Theme::Role::Error) : NvgColor(Theme::Role::RaisedSurface));
		nvgFill(vg);
		nvgStrokeColor(vg, hovered ? NvgColor(Theme::Role::Error) : NvgColor(Theme::Role::Border, 200));
		nvgStrokeWidth(vg, 1.0f);
		nvgStroke(vg);

		const float arm = size * 0.22f;
		const float cx = x + size / 2.0f;
		const float cy = y + size / 2.0f;
		nvgBeginPath(vg);
		nvgMoveTo(vg, cx - arm, cy - arm);
		nvgLineTo(vg, cx + arm, cy + arm);
		nvgMoveTo(vg, cx + arm, cy - arm);
		nvgLineTo(vg, cx - arm, cy + arm);
		nvgStrokeColor(vg, hovered ? NvgColor(Theme::Role::TextOnAccent) : NvgColor(Theme::Role::Text, 220));
		nvgStrokeWidth(vg, 1.5f);
		nvgStroke(vg);
	}

	void DrawListLabel(NVGcontext* vg, const wxRect& row, const wxString& text) {
		nvgFontSize(vg, static_cast<float>(kListLabelFontSize));
		nvgFontFace(vg, "sans");
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
		nvgFillColor(vg, NvgUtils::ToNvColor(Theme::Get(Theme::Role::Text)));
		nvgText(vg, row.x + 40.0f, row.y + row.height / 2.0f, ToUtf8(text).c_str(), nullptr);
	}

} // namespace rme::ui::grid
