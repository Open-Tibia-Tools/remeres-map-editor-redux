//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_UI_TILE_PROPERTIES_COUNT_FIELD_EDIT_H_
#define RME_UI_TILE_PROPERTIES_COUNT_FIELD_EDIT_H_

#include <optional>
#include <string_view>

// What the Count field of the item inspector writes, free of wxWidgets so it can be
// unit-tested. The field is a spin control: typing and the arrows are edits, but when
// focus leaves a cleared field the control normalises the empty text to its minimum and
// reports that as a spin change. That report is not an edit: clearing the field keeps
// every place's count, and the field shows the kept value again (Settle).
class CountFieldEdit {
public:
	/// A count was loaded into the field, or written from it: nothing is pending. A value
	/// just committed stays known until Settle, since the reload can come before the
	/// control's own report of it.
	void Load(int shown) noexcept {
		shown_ = shown;
		pending_ = false;
		ignore_spin_ = false;
		restore_ = false;
	}

	/// The user typed in the field (wxEVT_TEXT).
	void Typed() noexcept {
		pending_ = true;
	}

	/// The control reports a new value (wxEVT_SPINCTRL): an arrow click, or its own
	/// normalisation on focus loss of a cleared field or of the value just committed.
	/// Returns whether it is a user change.
	[[nodiscard]] bool Spun(int value) noexcept {
		if (ignore_spin_) {
			ignore_spin_ = false;
			return false;
		}
		if (committed_ == value) {
			committed_.reset();
			return false;
		}
		pending_ = true;
		return true;
	}

	/// Enter or focus loss with the field's text and value. Returns the value to write:
	/// none when nothing was edited or the field was cleared.
	[[nodiscard]] std::optional<int> Commit(std::string_view text, int value) noexcept {
		if (!pending_) {
			return std::nullopt;
		}
		pending_ = false;
		if (IsBlank(text)) {
			ignore_spin_ = true;
			restore_ = true;
			return std::nullopt;
		}
		committed_ = value;
		return value;
	}

	/// After a commit and anything the control did on focus loss: the value the field
	/// shows again when it was cleared, so the field matches the unchanged places.
	[[nodiscard]] std::optional<int> Settle() noexcept {
		ignore_spin_ = false; // focus loss is over: the next spin change is the user's
		committed_.reset();
		if (!restore_) {
			return std::nullopt;
		}
		restore_ = false;
		return shown_;
	}

	[[nodiscard]] bool Pending() const noexcept {
		return pending_;
	}

private:
	[[nodiscard]] static constexpr bool IsBlank(std::string_view text) noexcept {
		return text.find_first_not_of(" \t\r\n") == std::string_view::npos;
	}

	int shown_ = 0;
	bool pending_ = false; // typed or spun since the last load or commit
	bool ignore_spin_ = false; // the control may still fill the cleared field
	bool restore_ = false; // the last commit found an empty field
	std::optional<int> committed_; // the value just written, until focus loss is over
};

#endif
