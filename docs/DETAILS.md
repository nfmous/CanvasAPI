# CanvasAPI in detail

CanvasAPI lets HUD mods share one screen. It loads before the other VISE plugins, keeps track of who draws where, and decides where each thing goes, so that mods stack instead of covering each other and make way for the game's own notices and prompts.

For VISE 0.9.8 with game build 1.0.2.1. Start with the [README](../README.md); this is the rest.

- [What it does](#what-it-does)
- [For players](#for-players)
- [For mod authors](#for-mod-authors)
- [How it interacts with other things](#how-it-interacts-with-other-things)
- [How places are decided](#how-places-are-decided)
- [Limits](#limits)
- [Cost](#cost)
- [When something looks wrong](#when-something-looks-wrong)

## What it does

- **Stacks.** Two mods that want the same corner are placed one below the other. In the bottom corners, one above the other.
- **Follows size changes.** When a panel grows, the ones after it move along. When it shrinks or disappears, the gap closes.
- **Handles short messages.** They line up after the panels that stay, or before them if the player prefers, oldest closest to the edge, and wait when there is no room.
- **Makes way for the game.** A notice or button prompt pushes mods aside. They slide back afterwards.
- **Makes way for open menus.** While a mod shows its settings panel, elements that would be under it move aside.
- **Includes mods that never heard of it.** Small, steady HUD parts of other mods are recognised and arranged too. Authors who want full control add two lines.
- **Leaves the player in charge.** A menu sets the order, the corner, and whether something is arranged, left alone or hidden. Choices are remembered.

It draws nothing itself except its menu, and the messages that mods hand to it. It does not change game files, or patch game or VISE code. It goes online only for the [update check](#update-check).

## For players

### Install

1. Close the game.
2. From `CanvasAPI-<version>.zip`, copy the `plugins` and `scripts` folders into the `bin` folder that has `vise_core.dll`.

| File | What it is |
|---|---|
| `plugins\!!!CanvasAPI.asi` | The mod itself. Keep this exact name, see [load order](#load-order) |
| `plugins\CanvasAPI.asi` | The menu, and where C++ mods ask for places. Keep this name too |
| `plugins\CanvasAPI.ini` | Settings, made on first start |
| `scripts\lib\canvasapi.luau` | Used by scripts that ask for places |

To remove it, delete those files. A script that uses `canvasapi.luau` without the `hasCanvas` check needs that file to stay. Mods with the two lines then draw at their own places again.

### Menu

F11 opens it. A menu hub that lists other mods' menus finds it by itself. While it is open, everything CanvasAPI knows about is outlined, so you can see which row is which.

| Key | Does |
|---|---|
| Up / Down | Choose a row |
| Left / Right | Change a setting, or pick a corner for an element |
| Enter | Switch an element between Arrange, Leave alone and Hide, or open the page of a row |
| Shift + Up / Down | Change the order. First is closest to the corner |
| Esc | Close |

### Moving things by hand

The row "Move things" in the menu lists all that mods are drawing right now and CanvasAPI can move: also large things, things in the middle, and things that never rest. Everything in the list is outlined on the screen, the chosen one in yellow.

| Key | Does |
|---|---|
| Up / Down | Choose |
| Enter | Start moving. The list makes room |
| Arrows | Move: a tap is one pixel at 1080 lines, holding goes on, with Shift faster |
| Enter or Esc | Done |
| Left or Delete, in the list | Put it back |
| Esc, in the list | Back to the menu |

What you moved stays exactly there, also after a restart. Other mods make way for it, but it no longer makes way for notices of the game or for open menus. In the first list it is marked "Moved"; Enter there puts it back too.

- A mod with the two lines is moved by its elements. Of any other mod, the part of the screen that you picked is moved, with all that the mod draws in it. If the mod later draws in a different place, move it again.
- While a mod has a large menu open over that part, nothing of it is moved, so that its menu can be used.
- Mouse clicks of a mod without the two lines still count at the old place.
- What does not draw through VISE is not in the list, nor is what covers most of the screen.
- After a change to a screen of another shape, look whether it is still where you want it.

### Ignoring mods

The row "Mods" in the menu lists every mod that is loaded: VISE plugins, scripts, and plugins of other loaders. Enter switches the chosen one between Arrange and Ignore, at once and for good. Up / Down choose, Page Up / Page Down go faster, Esc goes back.

An ignored mod is as if it were not there: nothing of it is moved, nothing makes way for its elements or its open menu, and its elements are not in the list on the first page. This also counts for mods with the two lines. To keep an element where it is and have others make way for it, use Leave alone instead.

| Beside the name | Means |
|---|---|
| asks for its place | It has the two lines |
| found on the screen | Recognised from its drawing. Parts of it may be arranged |
| nothing seen yet | It has drawn nothing that CanvasAPI could see since the game started |
| draws its own way | A menu hub, or a plugin that does not draw through VISE. It is never moved, ignored or not |
| not loaded | Ignored earlier, and not there now |

Scripts in `scripts` and in the `scripts` folder of VISE mod packages are listed, also when they draw nothing. If the menu has a row "Lua scripts", CanvasAPI could not tell which script was drawing: see [VISE](#vise).

### Message history

The row "Message history" in the menu opens a list of the last hundred messages since the game was started, newest first, with the time and the mod. The chosen one is shown in full below it. Up / Down choose, Page Up / Page Down go faster, Esc goes back.

In it are ready-made messages, update notices, and what mods add to it on purpose. A message that a mod draws itself is not, because CanvasAPI knows only its place and size. Nothing of it is saved.

### Controller

With a controller: D-pad, A, B, and LB or RB held to change the order. This needs a mod that reports the buttons as the event `onebind.v1.pad`. There is no mouse support.

### Settings

The menu writes `plugins\CanvasAPI.ini`, about half a second after a change. Edit it by hand only with the game closed.

| Menu | In the file | Starts as | |
|---|---|---|---|
| Stack | `LineUp` | 0 | 0 moves things only when they would overlap. 1 always lines them up in neat columns |
| Persistent on top | `PersistentFirst` | 1 | 1: what stays keeps the edge, at the top in the top corners and at the bottom in the bottom corners, and messages come after it. 0: messages have the edge |
| Make way for the game | `Popups` | 1 | Notices and prompts push mods aside |
| Arrange other mods too | `Capture` | 1 | Also arranges mods without the two lines, and makes way for open menus |
| Check for updates | `Updates` | 1 | Asks GitHub once per start whether there are new versions. 0: nobody is asked, also not for other mods |
| Messages through CanvasAPI | `Toasts` | 1 | Shows [ready-made messages](../README.md#ready-made-messages) of mods. 0: they are only kept in the history. Messages that mods draw themselves are not affected |
| Space between | `Gap` | 8 | Pixels on a 1080 line screen; grows with the resolution |
| Distance from the edge | `Margin` | 24 | Used when always lining up |
| | `MenuKey` | 122 | Windows key code, 122 is F11 |

`[Ignored]` holds the file names of ignored mods, one on each line. `[Elements]` holds one line per remembered element: key, name, order, corner, and arrange / leave alone / hide / moved. For a moved one the distance follows, and for a recognised mod also the part of the screen.

### Update check

Once per start, CanvasAPI asks GitHub for the name of the latest release: its own, and that of each mod that uses this through it. When it is newer, a notice on the right shows the mod's name, both versions and the address, for ten seconds. It appears towards the end of loading. Nothing is downloaded or installed.

The question is an ordinary request to `https://github.com/<owner>/<project>/releases/latest`. As with any visit to a site, GitHub sees your internet address. Nothing about you, the game or your mods is added, except which project is asked about. Without a connection nothing is shown, and the game never waits for an answer.

Switch it off for everything in the F11 menu, or for one mod in that mod's own settings if it has the switch.

## For mod authors

### Do I need this?

A small panel that sits still near an edge is usually arranged without any work from you. Add the two lines when:

- you show messages that come and go
- part of it can be clicked: you need to know where it really is
- its size changes, or it is large, or it moves
- several pieces must count as exactly one element, or as separate ones
- it should be in the right place from its first frame. Recognising it takes about a second
- you draw in a way CanvasAPI cannot see: another plugin's drawing functions, ImGui windows, your own overlay, game sprites
- you want to know when there is no room

The two lines also depend on a fixed interface. Recognising other mods depends on how VISE works inside, which a VISE update can change.

How to add them, with the rules, messages and all options: [AGENTS.md](../AGENTS.md). It is written for coding agents and reads just as well for people.

### Optional: the C++ header

Only for the extra options below, or if you prefer a class. `canvasapi.h` is used while building; players never get it.

```cpp
#include "canvasapi.h"
static canvasapi::Spot spot{"my_mod", "My mod"}; // key, name in the menu
auto p = spot.place(x, y, w, h);                 // every frame, then draw at p.x, p.y and fade with p.alpha
```

For a message use `static auto note = canvasapi::toast("my_mod_msg");`. Options are in `spot.options`. `canvasapi::active()` says whether CanvasAPI is there.

The header is [client/canvasapi.h](../client/canvasapi.h); small examples of each way are in [demo](../demo).

## How it interacts with other things

```
 mods with the two lines ---- ask for a place ----+
 other mods' drawing -------- seen on the way ----+--> CanvasAPI --> a place for each,
 game notices and prompts --- read, never changed-+    (layout)      worked out together
```

### Load order

VISE loads the files directly in `plugins` sorted by name, and calls their HUD functions in the order they registered. `!` sorts before letters and digits, so `!!!CanvasAPI.asi` comes before every ordinary name, also those with one or two `!`.

This is not a guarantee against every name: `!!!Alpha.asi`, a fourth `!` or a name starting with a space would come earlier. A plugin that loads earlier still works, and can still use the two lines, but its own drawing cannot be recognised and moved. `vise.log` then names it. Plugins inside VISE mod packages load after the `plugins` folder.

Mods never look for that name. The two C++ lines ask `CanvasAPI.asi`, the menu plugin, which passes the call on, so keep that file and its name too. The header finds the host by the function it offers, and scripts use events.

### VISE

CanvasAPI is an ordinary VISE plugin. It registers a HUD function (once per frame), a tick function, and events.

- **Other plugins' drawing.** Each frame VISE passes every plugin the same table of drawing functions. CanvasAPI is called first and puts its own functions in it, which note what is drawn, shift it if needed, and pass it on to VISE's. On frames with nothing to look at or move it leaves the table alone.
- **Scripts' drawing.** VISE hands its script runtime a similar table once. CanvasAPI passes on a copy with its own functions. To be there at that moment it redirects one entry in the list of Windows functions that `vise_core.dll` uses (`GetProcAddress`).
- **Which script is drawing.** VISE does not say. The name is read from VISE's own loop on the stack and checked on each read. If that fails, for instance on another VISE version, all scripts count as one mod called "Lua scripts".

### Mods with the two lines

- **C++** mods call the host directly and get an answer in the same call. Until it is found, `canvasapi.h` looks through the loaded plugins for it once a second, and after 20 tries every 30 seconds.
- **Scripts** use VISE events, `canvasapi.v1.in` and `canvasapi.v1.out`, which come with the script ticks. While VISE pauses those, everything stays where it is. The library sends one message when something changes and a sign of life once a second, and works out the slide itself. A script that is reloaded keeps its place. One that vanishes is dropped after 3 seconds.
- A mod that asks for places is left out of recognition, so nothing is moved twice. This counts for the whole file: if one part uses the two lines, its other parts are not arranged.

### Mods without them

About 15 times a second at 60 frames, CanvasAPI looks at one frame's drawing. Pieces of one mod that are close together count as one element. It is arranged only when it:

- is near an edge of the screen
- is under 30% of the screen in width and in height
- has stayed in the same place for a second
- belongs to a mod that is not also drawing something larger, such as its menu

Anything else is left where it is, and can be [moved by hand](#moving-things-by-hand). Each found element is in the menu, marked "found", and can be left alone or hidden.

### Open menus of mods

A large, solid background drawn by a mod, such as that of a settings panel, is kept clear like a notice from the game. Elements move aside, also those of the same mod, and return half a second after it closes. This counts from 5% of the screen. The background of an element itself does not count, also when it is larger than what the mod asked for. A tint over most of the screen, bars across its full width and CanvasAPI's own menu do not count. A menu made only of text or pictures is not noticed.

### The game

The game's interface is read from memory, never written: which elements are visible, where, and how large. The known build number and the code that uses this data are checked first; on another build this part switches itself off, and mods simply do not make way.

It is looked at 20 times a second at most, once for all mods, and only while a mod has something on the screen. Anything the game shows for over a minute, such as the minimap, no longer counts as a notice.

### Menu hubs and overlay libraries

A menu hub can list the CanvasAPI menu like any other and pass the controller on. If it also passes on text that other plugins draw, CanvasAPI looks one step further to find the plugin it belongs to.

Drawing through another plugin's own functions is not seen, only drawing through VISE.

## How places are decided

1. What the game shows, open menus of mods, and everything set to Leave alone or moved by hand, is fixed. Nothing is placed over it.
2. Persistent elements follow in the player's order. Without one: higher `priority` first, then whichever was there first. Recognised mods come after those that asked.
3. Messages come last, oldest first. With "Persistent on top" off they come before the persistent elements. The two kinds never mix in a corner.
4. Each gets the place it wants if that is free. Otherwise the nearest free place above or below, then a column further in. The middle of the screen is kept free.
5. When nothing fits, a persistent element may go out of order. If even that fails it fades out, and returns when there is room. Messages wait.

Slides and fades take 0.2 seconds. A gap closes half a second after an element is hidden. Something pushed away by the game returns half a second after its own place is free, so that prompts coming and going do not make it bounce. If something else of the game stays there, such as the card of a phone call, it moves down to just beside that: at once when it is far away, otherwise after a second. A notice that moves is followed.

A new layout is worked out only when something changed.

## Limits

- **Clickable parts of mods without the two lines.** The picture moves, but the mod still expects clicks at the old place. Set it to Leave alone, or [ignore the mod](#ignoring-mods).
- **Not seen:** drawing through another plugin, a mod's own overlay, ImGui windows, game sprites.
- **A new element of a mod without the two lines** may overlap for about a second, until it is recognised.
- **Very low frame rates.** Below about 4 frames a second, elements may flicker around an open menu.
- **A mod's own slide-in animation** can pass over other elements for about a tenth of a second.
- **Game build.** Making way for notices works on 1.0.2.1 only.
- **VISE version.** Recognising other mods is made for 0.9.8.
- **Not confirmed in the game yet:** the pause menu, the controller in the menu, and screens that are not 16:9.

## Cost

Measured outside the game (microseconds; a frame at 60 fps is 16,667):

| | |
|---|---|
| Unchanged `place()` from C++ | 0.04 us |
| Host per frame, 50 elements | 0.2 us |
| Host per tick, 50 elements | 0.5 us |
| New layout, only on a change: 10 / 50 elements | 1.8 / 40 us |
| 200 drawing calls of a recognised mod | about 1 us extra |

In the game, on average over one minute each: 1.5 us per frame, and 73 to 106 us per script tick, which is about 0.3% of a frame at 33 fps. Most of it is the look at the game's interface. The slowest single tick was 0.9 ms.

## When something looks wrong

`vise.log` has lines starting with `CanvasAPI:`.

| Line | Means |
|---|---|
| `ready 1.2.0` | Loaded |
| `<mod> 1.0.0 -> 1.1.0` | There is a newer version |
| `no answer about updates for <mod>` | No connection, or the project has no release |
| `cannot check <mod> for updates` | The mod gave no usable version or address |
| `sees the game's interface` | Mods make way for notices |
| `this game build is not known, so pop-ups are not seen` | They do not; the rest works |
| `loaded after <plugins>, so what they draw cannot be captured` | Those plugins load earlier: the file was renamed, or their names sort first |
| `scripts cannot be captured on this VISE version` | Scripts need the two lines |

- **A mod is moved and should not be:** set the element to Leave alone, or [ignore the whole mod](#ignoring-mods).
- **Several mods look wrong:** switch off Arrange other mods too. Elements then no longer make way for open menus either.
- **Mods jump about during play:** switch off Make way for the game.
