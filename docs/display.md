# Display

ADV: ST7789V2, 240 × 135, SPI pins in [pinout](pinout.md). M5GFX at the pinned commit has a distinct `board_M5CardputerADV` detector and panel description. Initialize through `M5Cardputer.begin`, then `Display.setRotation(1)` and verify physical orientation. Redraw on changes or a bounded timer; avoid full-frame sprites unless heap headroom is measured.
