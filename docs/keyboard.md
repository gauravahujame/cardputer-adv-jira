# Keyboard

ADV uses a TCA8418RTWR over internal I²C with GPIO11 interrupt. Pinned M5Cardputer selects `TCA8418KeyboardReader` only when `M5.getBoard()` identifies `board_M5CardputerADV`. Call `M5Cardputer.update()` every loop and consume `Keyboard.keysState()`. The vector `word` contains character events; `enter` is separate.

The pinned keymap makes Up, Down, Left, Right and Escape Fn-layer keys. The bare keys produce `;`, `.`, `,`, `/` and a backtick. The Jira and Wi-Fi lists also accept bare punctuation for movement; Jira accepts Fn+Escape, the bare backtick and Backspace for leaving a ticket. `Keyboard.isChange()` reports only changes in the number of held keys, so the firmware compares full key-state signatures to detect same-count key transitions. Physical ADV testing of the revised mappings is still needed. Older Cardputer matrix-scanning examples are not a pinout reference for ADV.
