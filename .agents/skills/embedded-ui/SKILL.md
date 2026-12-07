---
name: embedded-ui
description: Design and implement responsive keyboard-driven interfaces for the Cardputer ADV 240x135 display.
---

# ADV embedded UI

1. Read `docs/display.md` and `docs/keyboard.md`; confirm 240 × 135 dimensions and ADV board detection in the pinned M5GFX/M5Cardputer source. Sketch text bounds for each state before drawing.
2. Initialize with `M5Cardputer.begin`, set rotation, then use M5GFX text and primitives. Keep rendering behind a dirty flag or bounded refresh. Allocate sprites only after measuring heap and checking `createSprite()` success.
3. Call `M5Cardputer.update()` in each loop pass. Handle `Keyboard.isChange()`, `isPressed()` and `keysState()`; test Enter, character input and missing-peripheral states. Network operations must preserve keyboard polling and redraws.
4. Run `scripts/build.sh` and `scripts/test.sh`; verify text fit, contrast, rotation and key behavior on a physical ADV before marking the UI hardware-tested.
