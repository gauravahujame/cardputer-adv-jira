# ADV hardware

Target: Cardputer ADV SKU K132-Adv only. The official [product page](https://docs.m5stack.com/en/core/Cardputer-Adv) and [schematic](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1178/Sch_M5CardputerAdv_v1.0_2025_06_20_17_19_58.pdf) specify Stamp-S3A with ESP32-S3FN8, 8 MB flash, 240 MHz dual core, 240 × 135 ST7789V2 LCD, 56-key TCA8418 keyboard, ES8311 codec, NS4150B amplifier, BMI270 IMU, microSD and 1500 mAh battery. External PSRAM is not specified; code must work without it.

The product comparison distinguishes ADV from v1 and v1.1: ADV has a TCA8418 keyboard, codec, audio jack, IMU and expansion bus. The older boards use a 74HC138 keyboard interface, NS4168 audio and lack the IMU and jack. The official ADV demo uses the `CardputerADV` branch. A library detecting a generic Cardputer is insufficient evidence of ADV support.

See [pinout](pinout.md) and subsystem notes before using a peripheral. Read [`M5Cardputer` source](../reference/upstream/M5Cardputer/src/M5Cardputer.cpp) for keyboard initialization and [`M5Unified` source](../reference/upstream/M5Unified/src/M5Unified.inl) for ADV audio and IMU initialization.
