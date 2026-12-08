# Display

ADV: ST7789V2, 240 × 135, SPI pins in [pinout](pinout.md). M5GFX at the pinned commit has a distinct `board_M5CardputerADV` detector and panel description. This firmware initializes through `M5Cardputer.begin` and uses `Display.setRotation(0)` for the 240 × 135 landscape UI. The user's photo of the previous Jira build confirms the landscape orientation and readable text on a physical ADV; the revised blue layout still needs device inspection. Redraw on changes or a bounded timer; avoid full-frame sprites unless heap headroom is measured.
