#ifndef RME_UI_THEME_FONT_H_
#define RME_UI_THEME_FONT_H_

#include <cstdint>
#include <string_view>

enum class StandardFontAction : uint8_t {
	KeepExisting = 0,
	UseDefaultThemeFont,
	ReplaceFacePreservingStyle,
};

[[nodiscard]] constexpr char AsciiToLower(char ch) noexcept {
	if (ch >= 'A' && ch <= 'Z') {
		return static_cast<char>(ch - 'A' + 'a');
	}
	return ch;
}

[[nodiscard]] constexpr bool AsciiEqualsIgnoreCase(std::string_view a, std::string_view b) noexcept {
	if (a.size() != b.size()) {
		return false;
	}
	for (std::size_t i = 0; i < a.size(); ++i) {
		if (AsciiToLower(a[i]) != AsciiToLower(b[i])) {
			return false;
		}
	}
	return true;
}

[[nodiscard]] constexpr StandardFontAction DecideStandardFontAction(
	bool font_ok,
	bool is_teletype,
	std::string_view current_face,
	std::string_view standard_face
) noexcept {
	if (standard_face.empty()) {
		return StandardFontAction::KeepExisting;
	}
	if (!font_ok) {
		return StandardFontAction::UseDefaultThemeFont;
	}
	if (is_teletype || AsciiEqualsIgnoreCase(current_face, standard_face)) {
		return StandardFontAction::KeepExisting;
	}
	return StandardFontAction::ReplaceFacePreservingStyle;
}

#endif // RME_UI_THEME_FONT_H_
