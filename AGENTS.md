# CanvasAPI: guide for coding agents

CanvasAPI hands out places on the screen to HUD mods that run on VISE. A mod states a **wish** (key, position, size) every frame and gets back the **place** to draw at. CanvasAPI keeps places from overlapping each other and the game's notices, slides elements between places, and lets the player change order and corner.

It is an optional dependency: the same mod must run with and without it.

- Adding CanvasAPI to a mod: this file is all you need.
- Changing CanvasAPI itself: the code is in `src`, `build.cmd` builds it, and [docs/DETAILS.md](docs/DETAILS.md) says how it works. If `DEVELOPMENT.md` is there, read it first.
- Committing to this repository: stage and push only what is public and meant for users: players and mod authors. Tests, development notes, logs, backups and local tools stay on the computer. Stage files by name, and read the staged list before every push.

## Steps

### 1. List what the mod draws

Find every HUD callback (`register_hud` in C++, `vise.ui.on_hud` in Luau) and everything drawn in it. Sort each into one of these:

| Kind | Examples | Do |
|---|---|---|
| Persistent element | gauge, clock, status panel, minimap extra | One wish, message flag 0 |
| Message, plain text | "Saved", "Garage is full" | [Ready-made message](#ready-made-messages): one call, no drawing. Or as below |
| Message with its own look | toast with a picture or progress bar, pick-up text | One wish per message on screen, message flag 1 |
| Belongs to the whole screen or the world | menu, crosshair, marker over a car, full-screen tint | Leave as it is |

Parts that must stay together, such as a panel with its icon and text, are one element. Panels in different corners are separate elements.

Done when every draw call in the mod belongs to an element or is on the "leave as it is" list.

### 2. Bring each element to one origin

An element needs one top left `x, y`, one `w, h` that covers all of it, and every draw call, clip rectangle and mouse hit test expressed relative to that `x, y`. Refactor first where positions are computed separately. For text that is centred or right-aligned, the wish is still the top left corner of the whole box.

Units are overlay pixels, the same as the draw calls: `d->viewport_width` / `viewport_height` in C++, `vise.ui.viewport_size()` in Luau.

Done when changing that one `x, y` would move the whole element.

### 3. Ask for the place

Between computing the wish and drawing:

**C++** (needs `<windows.h>`; nothing to include or link from this project)

```cpp
static auto canvas = (float(*)(const char*, float*, float*, float, float, int))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_place");
if (canvas) canvas("my_mod_gauge", &x, &y, w, h, 0);
```

`float canvasapi_place(const char *key, float *x, float *y, float w, float h, int message)` replaces `x, y` with the place and returns alpha. Keep the `static` line inside the HUD callback: the lookup runs once, on the first frame, when every plugin is loaded.

**Luau**

```lua
local hasCanvas, Canvas = pcall(require, "canvasapi") -- top of the file

if hasCanvas then x, y = Canvas.place("my_mod_gauge", x, y, w, h) end -- in on_hud
```

`Canvas.place(key, x, y, w, h, options?)` returns `x, y, alpha`. The library comes with the player's CanvasAPI, so ship nothing.

Done when every element from step 1 asks for its place in every frame it is drawn.

### 4. Check it

1. Build or load the mod. Read the diff: with `canvas` null or `hasCanvas` false, every element is drawn at the position it had before.
2. In the game with CanvasAPI: `vise.log` has `CanvasAPI: ready`, and F11 lists each element. A row marked "found" was only recognised from its drawing, so that element is not asking.
3. Put [demo/CanvasAPIDemo.luau](demo/CanvasAPIDemo.luau) in `scripts`: panels and messages top right and bottom right, one changing size. A mod in those corners should move with them.

Tell the user which of these you could not do, usually 2 and 3.

## Rules

- **Wish anew each frame.** Compute `x, y` from the mod's own layout, then ask. Passing back the previous place makes the element drift.
- **Ask only while visible.** Not asking means hidden: the gap closes after about half a second. There is no release call.
- **Keys are permanent.** The player's order and corner are saved under the key. Use one per element, starting with the mod's name, only letters, digits and `_`, at most 90 characters, and the same in every version.
- **Pass the real size,** with border and shadow. It may change every frame. Growth counts at once, shrinking after half a second.
- **CanvasAPI does the moving.** It animates slides and avoids notices, so when it is present skip the mod's own animation, notice avoidance and overlap workarounds. Keep them for when it is absent, and keep the mod's own position setting: it is the wish.
- **All or nothing per file.** Once a plugin or script asks for one element, CanvasAPI stops recognising the others in that file. Let each of them ask.
- **Stay in the HUD callback.** Other threads work in C++, but the answer belongs to the frame being drawn.

## Messages

Each message on screen has its own key while it lives. In C++ take keys from a fixed set, such as `my_mod_msg_0` to `my_mod_msg_7` in rotation. In Luau a running number is fine. All of them wish for the same place; CanvasAPI stacks them, oldest closest to the edge, after the persistent elements or before them: the player chooses.

```cpp
char key[32]; snprintf(key, sizeof key, "my_mod_msg_%d", m.number % 8);
float x = wishX, y = wishY, alpha = m.alpha;
if (canvas) alpha *= canvas(key, &x, &y, w, h, 1);
```

```lua
local MESSAGE = { toast = true, label = "My mod messages" } -- once, outside the callback

local x, y, alpha = wishX, wishY, 1
if hasCanvas then x, y, alpha = Canvas.place("my_mod_msg_" .. m.number, x, y, w, h, MESSAGE) end
```

## Ready-made messages

CanvasAPI 1.2.0 and later draws plain messages itself: mod name, title, text, top right. Use it for new messages, and for existing ones that are only text. Keep the mod's own drawing as the `else`, for players without CanvasAPI.

```cpp
static auto toast = (void(*)(const char*, const char*, const char*, float))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_toast");
if (toast) toast("My Mod", "Car saved", "It is in the garage.", 0);
else showOwnMessage("Car saved"); // what the mod did before, if anything
```

```lua
if hasCanvas and Canvas.toast then Canvas.toast("My Mod", "Car saved", "It is in the garage.")
else showOwnMessage("Car saved") end
```

- **Call it once, when it happens:** from a tick, a key, an event or the HUD callback, on any thread. It needs no key and no place. In C++ the first call must come after all plugins are loaded, so not from `vise_plugin_init`: the `static` line looks only once.
- **Last value:** seconds. 0, or left out in Luau, is long enough to read. `-1` adds it to the message history in F11 and shows nothing: use that next to a message the mod draws itself.
- **Text is UTF-8.** Title or text may be `""`. Bytes at most: name 48, title 120, text 400. `\n` starts a new line.
- **Use the same mod name everywhere,** also for `update`. The player reads it in the history.
- **Say it once.** Report what happened, not a value that changes: that is a panel.

## Alpha

Alpha is 1 except while an element fades because there is no room, and in scripts on the first frame or two of a new element, where it is 0 until the place is known. At 0 the place is far off the screen, so drawing there is harmless. Multiply it into the element's own alpha for a smooth fade.

## Update notices

Add this when the mod has releases on GitHub. CanvasAPI asks once per start and shows name, versions and address for ten seconds when there is a newer release. The mod does no networking and draws nothing for it.

```cpp
// in the HUD callback; calling it every frame is fine
static auto update = (void(*)(const char*, const char*, const char*))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_update");
if (update && checkForUpdates) update("My Mod", MY_VERSION, "https://github.com/you/my-mod");
```

```lua
-- once, at the top of the script
if hasCanvas and Canvas.update and checkForUpdates then Canvas.update("My Mod", VERSION, "https://github.com/you/my-mod") end
```

- **Give the player a switch.** `checkForUpdates` is a saved setting of the mod, on by default, shown in its settings menu as "Check for updates". Off means the call is not made.
- **Use the mod's one version constant,** the same as in its release. Release tags are the version, such as `v1.2.0`. Drafts and pre-releases do not count.
- **Only `https://github.com/owner/project`** is accepted.
- CanvasAPI before 1.1.0 does not have it, which is what the checks for `update` and `Canvas.update` are for.

## Clickable parts

Hit-test against the place, never the wish. When the test runs outside the HUD callback, store the last place there.

## Options

Luau, as the last argument of `place`. Create the table once.

| | |
|---|---|
| `toast` | `true` for a message |
| `label` | Name in the player's menu |
| `priority` | Starting order, higher is closer to the corner. The player can change it |
| `max_w`, `max_h` | Room to reserve from the start, so that growing moves nobody |

`Canvas.active()` says whether CanvasAPI is running. `Canvas.hide(key)` closes the gap sooner.

In C++ the two lines have no options. When `label`, `priority` or `max_w` / `max_h` is needed, copy [client/canvasapi.h](client/canvasapi.h) into the mod's source and use `canvasapi::Spot`; its first lines show how. It is compiled in, so players still get no extra file.

## When it does not work

| Seen | Cause |
|---|---|
| Element drifts or runs away | The place is passed back as the next wish |
| Element is torn apart | A draw call or clip rectangle still uses its own position |
| Listed as "found" in the F11 menu | It is not asking: `canvas` is null or `hasCanvas` is false |
| `canvas` is always null | Looked up before the plugins were loaded, or `CanvasAPI.asi` was renamed |
| Player's order is lost after an update | The key changed |
| Other parts of the mod overlap again | They do not ask, see "All or nothing per file" |
| No update notice | Look for the mod's name in `vise.log`; the project needs a published release |
| No ready-made message | CanvasAPI is older than 1.2.0, `toast` was looked up before the plugins were loaded, or the player switched messages off: F11, "Message history" has it then |
| Never moves, and is not in the F11 list | The player ignores the mod: F11, "Mods" |
| Never moves | It wants a free place, which is right. Test with the demo panel |

How places are chosen, and the limits: [docs/DETAILS.md](docs/DETAILS.md).
