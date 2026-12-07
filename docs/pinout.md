# ADV pinout

From the official [ADV product PinMap](https://docs.m5stack.com/en/core/Cardputer-Adv) and [schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1178/Sch_M5CardputerAdv_v1.0_2025_06_20_17_19_58.pdf). Pins may be shared; do not repurpose them without checking the schematic.

| Function | GPIO |
|---|---|
| LCD backlight, reset, DC, MOSI, SCK, CS | 38, 33, 34, 35, 36, 37 |
| Internal I²C SDA, SCL | 8, 9 |
| Keyboard TCA8418 interrupt | 11 |
| Battery ADC | 10 |
| SD CS, MOSI, SCK, MISO | 12, 14, 40, 39 |
| ES8311 BCLK, ADC data out, LRCK, DAC data in | 41, 46, 43, 42 |
| Infrared transmitter | 44 |
| HY2.0-4P signals | 2, 1 |
| EXT SPI SCK/MOSI/MISO, CS | 40, 14, 39, 5 |
| EXT UART TX/RX | 13, 15 |

The EXT SPI signals share the SD bus. Internal I²C is shared by audio codec, keyboard and IMU. GPIO38 also enables the RGB LED power rail according to the product page.
