# Power

The official ADV page lists a 1500 mAh battery and GPIO10 ADC measurement. Pinned M5Unified selects ADC1 GPIO10 with a 2× divider for ADV and exposes `getBatteryVoltage()` in millivolts and `getBatteryLevel()` with negative error sentinels. Display unavailable when readings fail; percentage is an estimate, not a fuel-gauge measurement. The official page says charging requires the side switch ON.
