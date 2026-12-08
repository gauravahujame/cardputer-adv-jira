# Storage

microSD uses SPI SCK40, MISO39, MOSI14 and CS12. The Jira firmware calls `SPI.begin(...)` and `SD.begin(...)` once at boot, then reads `/config/jira.json`. An absent or unmountable card is nonfatal; the dashboard shows a configuration error after Wi-Fi connects. The SD bus is shared with EXT SPI signals. No flash filesystem partition is required.
