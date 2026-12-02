# Local AI Control API

## 1. Pattern & Key Files

- `source/ai/ai_control_contract.{h,cpp}`: pure Decide layer. HTTP framing (`ParseHttpRequest`), request policy, route table (`Routes`, `LookupRoute`, `CapabilitiesJson`), busy gate (`CheckBusyGate`) and every request parser (`ParsePaintRequest`, `ParsePatchRequest`, `ParseBatchRequest`, ...). No wx, map or GUI access.
- `source/ai/ai_control_http_server.{h,cpp}`: `HttpServer`, a wxSocket server on 127.0.0.1. Socket events run on the UI thread; `Respond` applies policy, route, gate and dispatch inside one try/catch.
- `source/ai/ai_control_service.{h,cpp}`: `Dispatch` runs a gated route. Handlers take `Editor&` explicitly; mutations use `BrushFillOperations` (DrawOperations) or one `ActionQueue` batch.
- `source/editor/operations/brush_fill_operations.{h,cpp}`: draws an explicit brush on explicit positions like the editor's fills, through `DrawOperations::drawWithBrush` / `drawDoodadsWithBrush`; `borderTargets` is the pure patch + ring set.
- `source/ai/ai_control_controller.{h,cpp}`: owner held by `MainFrame` (`GetAiControl()`); menu item `Editor > Local AI Control API` and `RME_AI_CONTROL_AUTOSTART=1` start it.
- `source/ai/ai_ui_control.{h,cpp}`: `HandleUiRoute` runs the `/ui/*` routes (`RouteKind::Ui`): windows, AUI panels and widgets with refs, and synthetic clicks, keys, wheel, drags, values, menu commands, closing and screenshots. The contract checks their bodies first (`ValidateUiRequest`, `ParseUiModifiers`, `ParseUiButton`). `MainMenuBar::ActionEntries()` names the menu commands after `menubar.xml`.
- `ScreenshotController::ExportRegion`: tiled 100% zoom capture into one PNG. Tests: `tests/test_ai_control_contract.cpp`.

## 2. When to Use It (Do's & Don'ts)

- Do add a route as one `RouteTable` entry plus one `DispatchForEditor` case; capabilities are generated from the table.
- Do parse and validate the body in the contract (reject unknown fields) and unit-test it there.
- Do wrap every mutation in `HistoryIsolation` so it never merges with a user action.
- Do pass the brush and automagic explicitly (`DrawOperations::drawWithBrush`); never select a brush or change tool settings to make a change.
- Don't touch tiles directly in a handler: stage copies and commit them through `Change`/`ActionQueue`, or draw through `DrawOperations`.
- Don't block or yield in a handler (no progress dialogs, no `wxYield`); the server answers 503 to re-entrant requests.
- Don't add options that are silently ignored: an unknown field is a 400.

## 3. Minimal C++ Usage Snippet

```cpp
const RouteMatch match = LookupRoute(request.method, request.path);
if (!match.route) return ErrorResponse(*match.error);       // 404, or 405 with an Allow header
if (auto error = CheckBusyGate(*match.route, activity)) {
	return ErrorResponse(*error); // 503 while loading, modal dialog, request in flight, user gesture
}
const JsonBodyResult body = ParseJsonBody(request.body);
if (body.error) return ErrorResponse(*body.error);           // never dispatch an empty body
return Dispatch(*match.route, body.body); // handlers get Editor& from g_gui.GetCurrentEditor()
```

## 4. Invariants & Pitfalls

- Binds 127.0.0.1 only. Rejects any `Origin` header, a `Host` other than `127.0.0.1:<port>`/`localhost:<port>`, POST without `Content-Type: application/json`, headers over 64 KiB, bodies over 1 MiB, JSON nested deeper than 64, methods other than GET/POST. Always `Connection: close`.
- Sockets use `wxSOCKET_NOWAIT`: reads and writes never block or yield. A response that does not fit the socket buffer continues on `wxSOCKET_OUTPUT`; after the last byte the server half-closes with a plain `shutdown(SD_SEND/SHUT_WR)` (wx's `ShutdownOutput()` closes the whole socket) and drains the client's leftover input until it closes, so the response is not lost to a reset. Deadlines (`PhaseTimeoutSeconds`, each counted from the start of its phase): 10 s to read the request, 5 s to write, 2 s to drain; a client that half-closes after its request still gets the whole response (`ClosesOnPeerLost`); draining connections do not count toward the 16-connection limit.
- Mutations and `export_region` answer 503 while the user draws, drags, box-selects, pans, holds a paste or any window has mouse capture (`IsUserInteracting`).
- `paint` never touches the user's brush, brush size, automagic, editor mode or selection: the brush and automagic go straight to DrawOperations, and one paint is one undo step (doodads included, one composite per tile, using the doodad brush's own variation unless doodads are randomized). Doors still follow the editor's locked-door toggle, reported as `tools.doorsLocked` in `/snapshot`. The response's `changed` is false when the brush placed nothing (a doodad needs ground under it, as in the editor).
- `/undo` and `/redo` behave like the editor's Undo/Redo, including switching to selection mode when they leave a selection.
- A Live client is read-only (403); undo/redo require the batch's editor to still be the current one.
- `batch` runs `PrevalidateBatch` first: the fields of every paint, clear_area, apply_patch, undo, redo and export_region op are checked before anything runs. Brush names, preview tokens and read ops are only checked when the op runs.
- `batch` rollback undoes exactly the entries the batch pushed, counted with `ActionQueue::getPushedCount()` (indexes shift when full history drops old entries). `rolledBack` is false if an entry merged or was dropped, if the batch pushed over the user's redo steps, or if an `undo`/`redo` op ran in the batch, in which case nothing is undone. An op that throws fails the batch like any error, and op results over `BatchResultByteLimit` (16 MiB) fail it with 413 `batch_result_too_large`.
- `export_region` needs a visible view; it changes floor, zoom and scroll during the capture and restores them together with the minimap viewport. It blocks the UI thread for one redraw per viewport-sized tile, so a 16 Mpx region takes seconds. Only local absolute paths (no UNC or `\\?\` device paths); an existing file is replaced only with `overwrite: true` (else 409 `file_exists`).
- `RME_AI_CONTROL_AUTOSTART=1` never opens a dialog: a bad port or a busy port is logged and shown in the status bar.
- `/ui/*` routes need an `X-RME-UI` header (403 `ui_header_required`): a web page cannot add one without a CORS preflight, which the server never answers. They need no open map, pass the busy gate while a dialog is open or the user interacts (503 only for a request in flight) and are not batchable.
- `/ui` actions that run the editor's handlers (`click`, `set`, `key`, `scroll`, `drag`, `command`, `close`) run in `CallAfter` after the response and answer `{queued: true}`, since a handler may open a dialog; a dialog's own event loop keeps serving requests. Each queued action holds a `wxWeakRef` and does nothing once its widget is gone.
- `/ui` input reaches only what a user could (`InputBlocked`): while a modal dialog is open, input outside it and menu commands answer 409 `modal_open`, a system dialog answers 409 `native_dialog`, and a disabled widget answers 400 `disabled`. A focused `wxTextEntry` takes its keys (`EditKey`: characters, Backspace, Delete, arrows, Home/End, Ctrl+A/C/V/X/Z/Y, and Enter as `wxEVT_TEXT_ENTER`, a new line in a multi-line edit or the dialog's default button) before menu accelerators, as a native edit does. With Shift, arrows and Home/End extend the selection from its other end; no anchor is kept. Queued actions check the modal dialog again when they run (`ReachableNow`).
- `/ui` input is synthetic: wx events sent to the widget's handler, never OS input, so the user's mouse and keyboard stay untouched. Native controls ignore synthetic characters, so `/ui/key` `text` goes to `wxTextEntry::WriteText`; native message boxes and file dialogs have no wx widgets (`/ui/windows` reports `nativeDialog: true`) and a popup menu cannot be driven.
- While a `/ui` request inspects widgets, `AssertCapture` replaces the wx assert handler: a failed check is logged and returned as `wxAssertions` instead of opening a blocking Debug Alert (a list box's `GetSelection()` asserts on multiple selection, for example). Queued actions run the editor's handlers with the normal handler.
- `/ui/screenshot` uses `PrintWindow(PW_RENDERFULLCONTENT)` into a screen-compatible bitmap on Windows (into a `wxMemoryDC` bitmap it stays black), which includes the OpenGL map view and works under other windows; elsewhere it copies the window's DC, or the screen with `screen: true`.
- Routes, bodies and limits come from `GET /capabilities` (generated from `RouteTable`); every route also answers under `/ai/<route>`. Errors are `{"ok": false, "error": "<code>", "message": "..."}`. The port is 17310 unless `RME_AI_CONTROL_PORT` (1024 to 65535) is set.
