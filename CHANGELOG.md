# Changelog

## 1.2.0 (28 December 2026)

**New**

- Ready-made messages: a mod gives a title and a text in one call, and CanvasAPI draws, places and removes the message. How: [README](README.md#ready-made-messages).
- Move anything by hand: "Move things" in the F11 menu lists all that mods draw through VISE. Pick one, move it with the arrow keys or the D-pad, and it stays there, also after a restart.
- Ignore single mods: "Mods" in the F11 menu lists everything that is loaded, also plugins of other loaders. An ignored mod is not moved, and nothing makes way for it.
- Message history in the F11 menu: the last hundred messages since the start, with time and mod. Update notices are in it too.
- "Messages through CanvasAPI" in the F11 menu switches the messages off and keeps the history.

**Updating:** close the game and replace the three files. Settings are kept, and mods need no changes.

## 1.1.1 (25 December 2026)

**Fixed**

- When several notices of the game appeared and pushed each other along, elements jumped far past them. They now stay right beside the notice, also while it moves.
- An element left a little too far from a notice moves back after one second instead of three.

**Changed**

- The update notice shows a shorter address, without `https://`.

## 1.1.0 (25 December 2026)

**New**

- When there is a newer version of CanvasAPI, a notice on the right says so for ten seconds at the start. It is looked up on GitHub, once per start.
- Other mods can use the same notice with one call.
- "Check for updates" in the F11 menu switches it off, for all of them.

## 1.0.1 (24 December 2026)

**Fixed**

- HUD elements in the bottom corner could be pushed far up the screen during a phone call, and stay there until it ended. They now sit just above the call card.
- The same happened with other notices: when several showed at once and only some went away, an element stayed at its highest point. It now moves back as far as it can, at once if it is far away and otherwise after three seconds, so it still does not bounce with every button prompt.

**Updating:** close the game and replace the three files. Settings are kept, and mods need no changes.

## 1.0.0 (24 December 2026)

First public version.
