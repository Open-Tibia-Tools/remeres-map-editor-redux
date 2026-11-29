//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_RENDERING_SCREENSHOT_SAVER_H_
#define RME_RENDERING_SCREENSHOT_SAVER_H_

#include <cstdint>
#include <wx/string.h>
#include <wx/filename.h>
#include <wx/image.h>
#include <wx/bitmap.h>

class ScreenshotSaver {
public:
	ScreenshotSaver() :
		buffer(nullptr) { }
	~ScreenshotSaver() {
		Cleanup();
	}

	void PrepareCapture(int width, int height);
	wxString SaveCapture(const wxFileName& path, const wxString& format, int width, int height);

	uint8_t* GetBuffer() const {
		return buffer;
	}
	bool IsCapturing() const {
		return buffer != nullptr;
	}
	// Set by the renderer once it read a frame into the buffer; PrepareCapture clears it.
	void MarkFrameCaptured() {
		frame_captured = buffer != nullptr;
	}
	bool HasCapturedFrame() const {
		return frame_captured;
	}

	void Cleanup();

private:
	uint8_t* buffer;
	bool frame_captured = false;

	static wxString GenerateDateString();
};

#endif
