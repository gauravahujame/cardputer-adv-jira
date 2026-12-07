# Audio

ADV has ES8311 codec, NS4150B amplifier, 1 W speaker, MEMS microphone and 3.5 mm jack. The headphone jack disables the speaker amplifier. Use `M5Cardputer.Speaker.tone(frequency, duration)` for a short output check. Codec control shares I²C GPIO8/9; I²S is GPIO41/46/43/42. Audio output needs physical listening tests; a successful API return does not verify the amplifier or jack.
