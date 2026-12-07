#include <Arduino.h>
#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_system.h>

namespace {
constexpr int kSdSck = 40;
constexpr int kSdMiso = 39;
constexpr int kSdMosi = 14;
constexpr int kSdCs = 12;
constexpr uint32_t kRefreshMs = 500;

uint8_t page = 0;
bool sdPresent = false;
bool scanning = false;
int16_t networkCount = -1;
char lastKey = '-';
uint32_t lastDraw = 0;
bool dirty = true;

void draw() {
  auto &lcd = M5Cardputer.Display;
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextColor(TFT_GREEN, TFT_BLACK);
  lcd.setTextSize(1);
  lcd.setCursor(4, 3);
  lcd.printf("Cardputer ADV  %u/5", page + 1);
  lcd.drawFastHLine(0, 17, lcd.width(), TFT_DARKGREY);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setCursor(4, 23);
  switch (page) {
    case 0:
      lcd.printf("Board: %s\n", M5.getBoard() == m5::board_t::board_M5CardputerADV ? "ADV detected" : "UNKNOWN / WRONG");
      lcd.printf("Chip: %s\n", ESP.getChipModel());
      lcd.printf("Flash: %u MB\n", ESP.getFlashChipSize() / (1024 * 1024));
      lcd.printf("Heap: %u free\n", ESP.getFreeHeap());
      lcd.printf("Uptime: %lu s", millis() / 1000);
      break;
    case 1:
      lcd.printf("Last key: %c\n", lastKey);
      lcd.print("Press any key to verify.\n");
      lcd.print("Enter: next page\n");
      lcd.print("A: brief audio tone\n");
      lcd.print("W: Wi-Fi scan");
      break;
    case 2: {
      const int mv = M5Cardputer.Power.getBatteryVoltage();
      const int level = M5Cardputer.Power.getBatteryLevel();
      lcd.printf("Battery: %s", mv > 0 ? "available" : "unavailable");
      if (mv > 0) lcd.printf(" %d mV", mv);
      lcd.println();
      if (level >= 0 && level <= 100) lcd.printf("Level: %d%%\n", level);
      lcd.printf("microSD: %s\n", sdPresent ? "mounted" : "absent/error");
      if (sdPresent) lcd.printf("Capacity: %llu MB", (unsigned long long)(SD.cardSize() / (1024 * 1024)));
      break;
    }
    case 3:
      lcd.printf("Wi-Fi: %s\n", scanning ? "scanning" : "idle");
      if (!scanning && networkCount >= 0) lcd.printf("Networks: %d\n", networkCount);
      lcd.print("Press W to scan.\n");
      lcd.print("No connection or credentials.");
      break;
    case 4: {
      float x = 0, y = 0, z = 0;
      const bool ok = M5.Imu.getAccel(&x, &y, &z);
      lcd.printf("BMI270: %s\n", ok ? "reading" : "unavailable");
      if (ok) lcd.printf("Accel: %.2f %.2f %.2f g\n", x, y, z);
      lcd.print("Audio: press A for tone");
      break;
    }
  }
  lcd.drawFastHLine(0, 119, lcd.width(), TFT_DARKGREY);
  lcd.setCursor(4, 124);
  lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
  lcd.print("Enter next  A tone  W scan");
}

void handleKeys() {
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
  const auto &keys = M5Cardputer.Keyboard.keysState();
  if (keys.enter) page = (page + 1) % 5;
  for (char key : keys.word) {
    lastKey = key;
    if (key == 'a' || key == 'A') M5Cardputer.Speaker.tone(1000, 150);
    if ((key == 'w' || key == 'W') && !scanning) {
      WiFi.mode(WIFI_STA);
      WiFi.scanNetworks(true);
      scanning = true;
      networkCount = -1;
    }
  }
  dirty = true;
}
}  // namespace

void setup() {
  Serial.begin(115200);
  auto config = M5.config();
  config.internal_imu = true;
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(1);
  SPI.begin(kSdSck, kSdMiso, kSdMosi, kSdCs);
  sdPresent = SD.begin(kSdCs, SPI, 10000000) && SD.cardType() != CARD_NONE;
  Serial.printf("ADV diagnostics; board=%d sd=%d\n", (int)M5.getBoard(), sdPresent);
  draw();
}

void loop() {
  M5Cardputer.update();
  handleKeys();
  if (scanning) {
    const int result = WiFi.scanComplete();
    if (result >= 0 || result == WIFI_SCAN_FAILED) {
      scanning = false;
      networkCount = result;
      WiFi.scanDelete();
      dirty = true;
    }
  }
  if (dirty || ((page == 0 || page == 4) && millis() - lastDraw >= kRefreshMs)) {
    draw();
    lastDraw = millis();
    dirty = false;
  }
  delay(5);
}
