# Changelog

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
