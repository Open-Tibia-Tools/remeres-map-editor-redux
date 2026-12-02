//////////////////////////////////////////////////////////////////////
// This file is part of Remere's Map Editor
//////////////////////////////////////////////////////////////////////

#ifndef RME_AI_UI_CONTROL_H
#define RME_AI_UI_CONTROL_H

#include "ai/ai_control_service.h"

namespace AiControl {

	// Runs one /ui route (RouteKind::Ui) on the UI thread: lists, finds and reads the editor's
	// windows and widgets and drives them like a user. The body must already have passed
	// ValidateUiRequest. Actions that may open a modal dialog or a menu run after the response
	// (CallAfter), so the server keeps answering while the dialog is open.
	[[nodiscard]] Response HandleUiRoute(RouteId route, const nlohmann::json& body);

} // namespace AiControl

#endif
