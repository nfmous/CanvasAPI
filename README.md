# CanvasAPI 1.2.0

**The shared layout framework for VISE HUD mods.** Every mod says what it wants to show and where. CanvasAPI gives each one its own place, so mods do not cover each other, do not fight over a corner, and get out of the way when the game has something important to show.

Two lines add it to a mod. It is optional: without CanvasAPI installed, the mod draws exactly where it always did.

*For [VISE](https://github.com/letilav0/VISE) 0.9.8 plugins and scripts, game build 1.0.2.1.*

![The same spot in the game: without CanvasAPI the mods lie on top of each other, with it each has its own place](docs/images/before-after.jpg)

*Captured in the game, from one spot. The colored panels are samples; the speedometer and the small dark panel are real mods.*

## Features

- **No overlap.** Mods that want the same corner are stacked, each with its own space.
- **The game comes first.** Notices and button prompts push mods aside. They slide back when it is over.
- **Open menus stay readable.** When a mod opens its settings panel, everything under it moves aside until it closes.
- **One owner for every area.** Mods no longer guess, compete or hard-code around each other. One layout decides for all of them.
- **Panels and messages.** Elements that stay and messages that come and go are kept in their own groups. Messages queue up by themselves.
- **Follows changing sizes.** When a panel grows, the others move along. When it goes away, the gap closes.
- **Smooth.** Everything slides or fades in 0.2 seconds. Something new first appears in its final place, without a flash.
- **The player decides.** F11 opens one menu for all mods: order, corner, spacing, panels or messages first, leave alone or hide. Choices are remembered.
- **Move anything.** F11, "Move things": pick whatever a mod draws through VISE, push it around with the arrow keys, and it stays there. Also things that are not arranged by themselves, such as a gauge with a moving needle. Other mods make way for it.
- **Ignore any mod.** F11 lists every mod that is loaded, also those of other loaders. An ignored one stays where it draws, and everything else is still arranged.
- **Works with mods that never heard of it.** Small, steady HUD parts are recognised and arranged too.
- **Ready-made messages.** A mod gives a title and a text, [in one call](#ready-made-messages); CanvasAPI draws the message, places it and takes it away.
- **Message history.** Missed one? F11 lists the last hundred, with the time and the mod.
- **Says when there is an update.** A short notice at the start, for CanvasAPI and for every mod that adds [one call](#update-notices). Can be switched off.
- **C++ and Luau.** The same two lines, the same rules, one screen.

## See it

*The pictures below are mock-ups. Their places come from CanvasAPI's own layout code.*

![Mods without and with CanvasAPI, a panel that grows, a game notice and an open settings panel](docs/images/canvasapi.gif)

**The game comes first**

![Mods cover a game notice, and make way for it with CanvasAPI](docs/images/game-notice.png)

**Open settings stay readable**

![Mods lie on an open settings panel, and step aside with CanvasAPI](docs/images/open-menu.png)

**One menu for all of them, on F11**

![The CanvasAPI menu with its options and the list of elements](docs/images/menu.png)

## Lightweight

| | Measured |
|---|---|
| A C++ mod asking for its place | about 0.05 us |
| CanvasAPI, each frame | about 1.5 us in the game |
| CanvasAPI, each script tick | 73 to 106 us on average in the game, about 0.3% of a frame at 33 fps |

- A new layout is worked out only when something changed.
- The game's interface is looked at once for all mods, 20 times a second at most, so no mod needs its own check.
- Three small files. No game files are changed. It goes online only to ask GitHub for the latest version, [once per start](docs/DETAILS.md#update-check). What it hooks into in VISE is [written down](docs/DETAILS.md#vise).

How this was measured: [docs/DETAILS.md](docs/DETAILS.md#cost).

## Copy, paste, done

Right before you draw. Put in your own name, and your variables if they are not called `x, y, w, h`.

**C++** (with `#include <windows.h>`)

```cpp
static auto canvas = (float(*)(const char*, float*, float*, float, float, int))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_place");
if (canvas) canvas("my_mod", &x, &y, w, h, 0);
```

**Luau**, the first line at the top of the file

```lua
local hasCanvas, Canvas = pcall(require, "canvasapi")
if hasCanvas then x, y = Canvas.place("my_mod", x, y, w, h) end
```

More than one thing on the screen: repeat only the second line, each with its own name.

### What goes into your mod

| | |
|---|---|
| The two lines above | All that most mods need. Nothing to link, and no file to add |
| [client/canvasapi.h](client/canvasapi.h) | Optional, C++ only: copy it into your source for a menu label, a starting order or reserved room. It is compiled in, so players get no extra file |
| CanvasAPI itself | Leave it out of your download and link to this page instead, so players do not end up with an old copy over a newer one |

Your mod does not depend on CanvasAPI. A line for your own page: *"Works with CanvasAPI, which keeps HUD mods from overlapping. Optional."*

## Why add it

| You used to | With CanvasAPI |
|---|---|
| Pick a corner and hope no other mod uses it | Ask for the corner; it finds the free place nearest to it |
| Answer "your mod overlaps with X" | Mods stack, and the player can reorder them |
| Write position settings and a menu for them | The player presses F11 and picks corner and order for every mod in one place |
| Get covered by notices and button prompts | Your element slides away in 0.2 s, and back afterwards |
| Build your own pop-up messages, with a queue | [One call](#ready-made-messages) with title and text. Or draw them yourself and pass one flag; they stack and wait when it is full |
| Hard-code around your own changing size | Pass the size you have now; the others move |

## Before and after

### C++

Before:

```cpp
void VISE_CALL onHud(void *, const vise_draw_api_v1 *d) {
  const float w = 300, h = 60;
  float x = d->viewport_width - w - 24, y = 24; // top right, and hope nobody else is there

  d->draw_rect(d->ctx, x, y, w, h, .1f, .1f, .1f, .85f, 10);
  d->draw_text(d->ctx, x + 14, y + 20, view("Fuel 80%"), 1, 1, 1, 1, 1, VISE_TEXT_ALIGN_LEFT);
}
```

After:

```cpp
void VISE_CALL onHud(void *, const vise_draw_api_v1 *d) {
  const float w = 300, h = 60;
  float x = d->viewport_width - w - 24, y = 24; // top right: now a wish, and still the place without CanvasAPI

  static auto canvas = (float(*)(const char*, float*, float*, float, float, int))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_place");
  if (canvas) canvas("my_fuel_mod", &x, &y, w, h, 0);

  d->draw_rect(d->ctx, x, y, w, h, .1f, .1f, .1f, .85f, 10);
  d->draw_text(d->ctx, x + 14, y + 20, view("Fuel 80%"), 1, 1, 1, 1, 1, VISE_TEXT_ALIGN_LEFT);
}
```

### Luau

Before:

```lua
vise.ui.on_hud(function()
    local w, h = 300, 60
    local x, y = vise.ui.viewport_size() - w - 24, 24

    vise.ui.draw_rect(x, y, w, h, 0.1, 0.1, 0.1, 0.85, 10)
    vise.ui.draw_text(x + 14, y + 20, "Fuel 80%", 1, 1, 1, 1)
end)
```

After:

```lua
local hasCanvas, Canvas = pcall(require, "canvasapi")

vise.ui.on_hud(function()
    local w, h = 300, 60
    local x, y = vise.ui.viewport_size() - w - 24, 24
    if hasCanvas then x, y = Canvas.place("my_fuel_mod", x, y, w, h) end

    vise.ui.draw_rect(x, y, w, h, 0.1, 0.1, 0.1, 0.85, 10)
    vise.ui.draw_text(x + 14, y + 20, "Fuel 80%", 1, 1, 1, 1)
end)
```

The drawing code did not change. You say where you would like to be and how large you are; you get back where to draw.

## Add it to your mod

**With a coding agent:** give it the link to this project and say:

> Add CanvasAPI support to my mod. Follow AGENTS.md in that project.

[AGENTS.md](AGENTS.md) tells it what CanvasAPI is for, which parts of your mod should use it, how to write it, and how to check the result.

**By hand:** paste the two lines as above. The same guide has the rules, messages, fading and clickable parts. Complete examples are in [demo](demo): [simple.cpp](demo/simple.cpp) and [simple.luau](demo/simple.luau).

Small, still panels are often arranged even if you add nothing, because CanvasAPI recognises them. The two lines make it exact, right from the first frame, and independent of guessing.

## Ready-made messages

Tell the player something without drawing anything. Give your mod's name, a title and a text:

```
My Mod
Car saved
It is in the garage at the beach.
```

C++, when it happens:

```cpp
static auto toast = (void(*)(const char*, const char*, const char*, float))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_toast");
if (toast) toast("My Mod", "Car saved", "It is in the garage at the beach.", 0);
```

Luau, when it happens:

```lua
if hasCanvas and Canvas.toast then Canvas.toast("My Mod", "Car saved", "It is in the garage at the beach.") end
```

- **Call it once for each message,** from anywhere in your mod, not only the HUD callback. It appears top right, after the panels, and makes way for the game like everything else.
- **The last value is the time in seconds.** 0, or nothing in Luau, means as long as it takes to read: 5 to 12 seconds. `-1` shows nothing and only adds it to the history, for mods that draw their own messages.
- **Title or text may be empty.** Long texts are wrapped, `\n` starts a new line. The limits are 48 bytes for the name, 120 for the title and 400 for the text; the rest is cut off.
- **Five are shown at once,** the others wait their turn. The same message again while it is showing keeps it there longer instead of adding a second one.
- **Players find it later** in F11, "Message history", which keeps the last hundred until the game is closed. They can switch the messages off there; the history still gets them.
- **Without CanvasAPI 1.2.0 nothing is shown.** For something the player must see, add an `else` with your own drawing.

## Update notices

Let your players know about a new version. CanvasAPI looks up your latest GitHub release once per start and, when it is newer, shows this on the right for ten seconds:

```
My Mod
1.0.0 -> 1.1.0
Get updates @ github.com/you/my-mod
```

C++, in your HUD callback:

```cpp
static auto update = (void(*)(const char*, const char*, const char*))GetProcAddress(GetModuleHandleA("CanvasAPI.asi"), "canvasapi_update");
if (update && checkForUpdates) update("My Mod", "1.0.0", "https://github.com/you/my-mod");
```

Luau, once, at the top of the script:

```lua
if hasCanvas and Canvas.update and checkForUpdates then Canvas.update("My Mod", "1.0.0", "https://github.com/you/my-mod") end
```

`checkForUpdates` is a setting of your mod, on by default, so that players can switch it off in its menu. Name your releases after the version, such as `v1.1.0`.

## Install it to play

1. Close the game.
2. Download [CanvasAPI-1.2.0.zip](release/CanvasAPI-1.2.0.zip), and copy its `plugins` and `scripts` folders into the `bin` folder that has `vise_core.dll`.
3. In the game, press F11.

Keep the file names as they are. Settings, controller and removing it: [docs/DETAILS.md](docs/DETAILS.md).

## Good to know

- A mod looks wrong or cannot be clicked? F11, "Mods", and set it to Ignore.
- Making way for the game works on build 1.0.2.1 only. On another build that part switches itself off, and the rest keeps working.
- To see notices, CanvasAPI reads the game's interface from memory. It never writes to it.
- A mod without the two lines has to be recognised first, so it can overlap for about a second when it appears.
- Not confirmed yet: a controller in the menu, and screens that are not 16:9. Reports are welcome.

More: [what changed](CHANGELOG.md), [how it works, limits and troubleshooting](docs/DETAILS.md), [third-party notices](THIRD-PARTY.md).

## Licence

[MIT](LICENSE). Use it in any mod, free or paid, and change it as you like; keep the licence text with copies of our files.
