---
name: rme-ai-control
description: Inspect and edit the map open in Remere's Map Editor, and drive the editor's windows, through its local AI Control API (http://127.0.0.1:17310). Use when asked to look at, check, paint, clear, fix or screenshot part of the open map, to undo such a change, or to click, fill in or read the editor's windows, dialogs and panels.
---

# RME local AI Control API

The editor runs a small HTTP/JSON server on 127.0.0.1. The map routes read the open map and change it through the
editor's own brushes; every change is a normal undo step. The `/ui` routes see and drive the editor's windows like a
user: menus, dialogs, palettes, buttons and the map view.

## Before you start

1. The user starts the editor and turns the server on: `Editor > Local AI Control API`, or starts the editor with
   `RME_AI_CONTROL_AUTOSTART=1`. The port is 17310 unless `RME_AI_CONTROL_PORT` is set.
2. Check it: `GET /health`. If the connection is refused, ask the user to turn it on. Do not start or restart the
   editor yourself while it may hold unsaved work.
3. Read `GET /capabilities` once per session. It lists every route, its body, the limits and the rules for this build;
   trust it over this file.

## Calling it

- Every POST needs `Content-Type: application/json`. Do not send an `Origin` header. Use `127.0.0.1` or `localhost`.
- Every `/ui` request also needs the header `X-RME-UI: 1`.
- Errors look like `{"ok": false, "error": "<code>", "message": "..."}`. Unknown body fields are a 400, so send only
  documented fields.
- `503 busy` means the editor is loading, a dialog is open, the user is drawing or another request is running. Wait a
  second and retry; if it stays busy, tell the user. `/ui` routes still answer while a dialog is open.
- A Live client is read-only for map changes (403).

PowerShell:

```powershell
Invoke-RestMethod http://127.0.0.1:17310/terrain_grid -Method Post -ContentType 'application/json' -Body '{"x":1000,"y":1000,"z":7,"width":20,"height":15}'
Invoke-RestMethod http://127.0.0.1:17310/ui/windows -Headers @{ 'X-RME-UI' = '1' }
```

curl:

```sh
curl -s http://127.0.0.1:17310/inspect_tile -H 'Content-Type: application/json' -d '{"x":1000,"y":1000,"z":7}'
curl -s http://127.0.0.1:17310/ui/click -H 'Content-Type: application/json' -H 'X-RME-UI: 1' -d '{"text":"OK","kind":"button"}'
```

## Map routes

| Route | Use it for |
|---|---|
| `GET /snapshot` | Open map, selection, tool state and the brush catalog. Start here. |
| `POST /brushes` | Find a brush by name: `{q?, type?, limit?}`. An unknown brush in `/paint` answers with `suggestions`. |
| `POST /inspect_tile` | Every item of one tile: `{x, y, z}`. |
| `POST /inspect_area` | Item histogram and sample tiles, up to 20000 tiles. |
| `POST /terrain_grid` | Ground ids as character rows with a legend, up to 50000 tiles. Best quick look at a layout. |
| `POST /paint` | Draw a brush with auto-borders: `{brush, type?, z, area?: {x, y, width, height}, tiles?: [[x, y], ...], automagic?}`. |
| `POST /clear_area` | Empty an area: `{x, y, z, width, height, keepGround?, keepFlags?, label?}`. |
| `POST /preview_patch` | Before/after of an item-level change and a `previewToken`. |
| `POST /apply_patch` | Apply that patch with the token. No borders are computed. |
| `POST /undo`, `/redo` | `{steps?}`, like the editor's Undo/Redo. |
| `GET /history` | Undo index and the last 100 entries. |
| `POST /batch` | Up to 200 map ops in order: `{ops: [{op: "paint", ...}], rollbackOnError?}`. |
| `POST /export_region` | Render a region to a PNG: `{minX, minY, maxX, maxY, z, path, overwrite?}`. |

## Window routes (`/ui`, header `X-RME-UI: 1`)

| Route | Use it for |
|---|---|
| `GET /ui/windows` | Visible windows and panels with refs. `modal: true` marks an open dialog; `nativeDialog: true` means a system dialog only the user can answer. |
| `POST /ui/tree` | Widgets of a window or widget: `{ref? \| window?, depth?, all?, filter?, limit?}`. Each has a `ref`, `kind`, `text` and state. |
| `POST /ui/find` | One widget by target (below); 409 `ambiguous` lists the candidates. |
| `POST /ui/describe` | One widget with the items of its combo box, list, table or tabs. |
| `POST /ui/click` | `{target, item? \| row?, column?, x?, y? \| tile?: [x, y, z?], button?, double?, modifiers?}`. |
| `POST /ui/set` | Set a value: `{target, value, submit?}` for edits, spin boxes, sliders, combo boxes, lists, check boxes, toggles. |
| `POST /ui/key` | `{target?, keys?: "Ctrl+Z", text?}`. A key that is a menu shortcut runs that menu command, except in a focused text field, which takes its own keys. Type words with `text`. |
| `POST /ui/scroll` | Mouse wheel: `{target, dy?, dx?, x?, y? \| tile?, modifiers?}`; positive `dy` is up. |
| `POST /ui/drag` | `{target, from: [x, y] \| {tile: [x, y]}, to: same, button?, modifiers?, steps?}`. |
| `POST /ui/screenshot` | Save a window, panel or widget as a PNG: `{target? \| window?, path, overwrite?, screen?, scale?}`. |
| `GET /ui/commands` | Menu commands: `id`, `text`, `shortcut`, `enabled`, `checked`. |
| `POST /ui/command` | Run a menu command: `{id}`. |
| `POST /ui/close` | Close a window, dialog (like its close button) or panel. |

A **target** is a `ref`, or a search: `text` (the widget's own text), `label` (the field to the right of a label),
`name`, `tip` (tooltip) or `kind` (`button`, `edit`, `combo`, `list`, `map`, ...), optionally inside `window` (a ref or
a title) and with `exact: true` or `index: n`. Without `window` the search covers the open dialog, or every window.
Refs stay valid while the widget lives. `x, y` are pixels inside the target; `tile` is a tile on the map view's
current floor. `/ui/find {"kind": "map"}` reports the view's `floor`, `zoom` and `visibleTiles`; move the view or
change the floor first when the tile is outside them.

`click`, `set`, `key`, `scroll`, `drag`, `command` and `close` answer `{queued: true}` and run right after the
response, because they may open a dialog. Check what happened with `/ui/tree`, `/ui/windows` or `/ui/screenshot`.

While a modal dialog is open, only that dialog takes input: anything else, menu commands included, answers 409
`modal_open`. Finish or close the dialog first. 409 `native_dialog` is a system dialog (message box, file chooser)
that only the user can answer.

## How to work

1. **Look first.** Use `terrain_grid` for the layout and `inspect_tile` / `inspect_area` for the items. To see the
   result as the user sees it, `export_region` (the map) or `/ui/screenshot` (a window) to an absolute local `.png`
   path, then open the image.
2. **Prefer the map routes for map changes.** Find the brush name with `/brushes`, then `/paint` it. Brushes place
   borders, walls and doodads the way the editor does. Use `preview_patch` + `apply_patch` only for exact item ids.
   Use `/ui` for what the map routes do not cover: dialogs, settings, palettes, menu commands.
3. **Driving a window:** `/ui/windows` or `/ui/tree` to get refs, then `/ui/click` / `/ui/set` by ref. After a
   queued action, read the window again before the next step.
4. **Check the result.** `"changed": false` from `/paint` means the brush placed nothing (for example a doodad on a
   tile without ground). Look again before you say it is done.
5. **Several map steps that belong together** go in one `/batch`. With `rollbackOnError` (the default) a failing op
   undoes what the batch added; read `rolledBack` in the answer.
6. **Mistakes** are undone with `/undo`. Check `/history` first so you undo only your own steps.

## Rules

- Change only what the user asked for. `clear_area` also removes creatures, spawns, houses and zones there.
- Saving the map is the user's call. Do not run save, close or quit commands, and do not answer "save changes?"
  dialogs, unless the user asked for exactly that.
- A right click on the map opens a context menu that `/ui` cannot operate; avoid it.
- `export_region` and `/ui/screenshot` briefly block the editor; keep them as small as the task needs.
- Floors: `z` 7 is ground level, lower numbers are above it, higher numbers are underground.
