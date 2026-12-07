# Storage

microSD uses SPI SCK40, MISO39, MOSI14 and CS12. The diagnostics app calls `SPI.begin(...)` and `SD.begin(...)` once, then reads card type and capacity only. An absent or unmountable card is nonfatal. The SD bus is shared with EXT SPI signals. No flash filesystem partition is required by this starter.
