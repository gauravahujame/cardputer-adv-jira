# Networking

ESP32-S3 supplies 2.4 GHz Wi-Fi and BLE. The diagnostics app performs an asynchronous `WiFi.scanNetworks(true)` and polls `scanComplete()`; it stores no credentials and makes no connection. Start a scan only on an explicit key event. Do not block the input loop on connection or DNS operations in future projects.
