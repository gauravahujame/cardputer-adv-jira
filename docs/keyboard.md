# Keyboard

ADV uses a TCA8418RTWR over internal I²C with GPIO11 interrupt. Pinned M5Cardputer selects `TCA8418KeyboardReader` only when `M5.getBoard()` identifies `board_M5CardputerADV`. Call `M5Cardputer.update()` every loop; consume `Keyboard.isChange()`, `isPressed()` and `keysState()`. The vector `word` contains character events; `enter` is separate. Older Cardputer matrix-scanning examples are not a pinout reference for ADV.
