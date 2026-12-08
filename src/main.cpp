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
constexpr uint32_t kConnectTimeoutMs = 15000;
constexpr uint32_t kScanChannelMs = 500;
constexpr uint32_t kScanRetryDelayMs = 300;
constexpr int kMaxNetworks = 32;
constexpr int kVisibleNetworks = 6;

uint8_t page = 0;
bool sdPresent = false;
bool scanning = false;
bool scanRetryPending = false;
uint8_t scanAttempts = 0;
uint32_t scanStarted = 0;
uint32_t scanRetryAt = 0;
int16_t networkCount = -1;
String ssids[kMaxNetworks];
bool secured[kMaxNetworks];
int selectedNetwork = 0;
bool enteringPassword = false;
bool connecting = false;
String password;
String wifiMessage;
uint32_t connectStarted = 0;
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
      if (enteringPassword) {
        lcd.printf("Password for %.25s\n", ssids[selectedNetwork].c_str());
        for (size_t i = 0; i < password.length(); ++i) lcd.print('*');
        lcd.println();
        lcd.print("Enter connect  Esc cancel");
      } else {
        lcd.printf("Wi-Fi: %s\n", connecting ? "connecting" : scanning ? "scanning" : WiFi.status() == WL_CONNECTED ? "connected" : "idle");
        if (WiFi.status() == WL_CONNECTED) lcd.printf("%.32s\n", WiFi.SSID().c_str());
        if (networkCount > 0) {
          const int start = selectedNetwork >= kVisibleNetworks ? selectedNetwork - kVisibleNetworks + 1 : 0;
          for (int i = start; i < networkCount && i < start + kVisibleNetworks; ++i) {
            lcd.printf("%c %.27s%s\n", i == selectedNetwork ? '>' : ' ', ssids[i].c_str(), secured[i] ? " *" : "");
          }
        } else if (!scanning) lcd.print("W: scan networks\n");
        if (!wifiMessage.isEmpty()) lcd.printf("%.35s", wifiMessage.c_str());
      }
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
  lcd.drawFastHLine(0, lcd.height() - 16, lcd.width(), TFT_DARKGREY);
  lcd.setCursor(4, lcd.height() - 12);
  lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
  lcd.print(page == 3 ? "W scan  Arrows select  Enter join" : "Enter next  A tone  W scan");
}

void connectSelected() {
  if (selectedNetwork < 0 || selectedNetwork >= networkCount) return;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.begin(ssids[selectedNetwork].c_str(), password.c_str());
  password = "";
  enteringPassword = false;
  connecting = true;
  connectStarted = millis();
  wifiMessage = "Connecting...";
}

void startScan() {
  ++scanAttempts;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA)) {
    scanning = false;
    scanRetryPending = false;
    wifiMessage = "Wi-Fi init failed";
    Serial.println("Wi-Fi scan: STA initialization failed");
    dirty = true;
    return;
  }

  const int16_t result = WiFi.scanNetworks(true, false, false, kScanChannelMs);
  Serial.printf("Wi-Fi scan attempt %u: start=%d mode=%d\n", scanAttempts, result, (int)WiFi.getMode());
  if (result == WIFI_SCAN_RUNNING) {
    scanning = true;
    scanRetryPending = false;
    scanStarted = millis();
    wifiMessage = "";
  } else if (result == WIFI_SCAN_FAILED && scanAttempts < 2) {
    scanning = false;
    scanRetryPending = true;
    scanRetryAt = millis() + kScanRetryDelayMs;
    wifiMessage = "Retrying scan...";
  } else {
    scanning = false;
    scanRetryPending = false;
    wifiMessage = "Scan start failed";
  }
  dirty = true;
}

void handleKeys() {
  if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) return;
  const auto &keys = M5Cardputer.Keyboard.keysState();
  if (page == 3 && enteringPassword) {
    if (keys.esc) { password = ""; enteringPassword = false; }
    if (keys.backspace && !password.isEmpty()) password.remove(password.length() - 1);
    for (char key : keys.word) if (password.length() < 63 && key >= 32 && key <= 126) password += key;
    if (keys.space && password.length() < 63) password += ' ';
    if (keys.enter) connectSelected();
    dirty = true;
    return;
  }
  if (page == 3 && !scanning && !connecting && networkCount > 0) {
    if (keys.up) selectedNetwork = (selectedNetwork + networkCount - 1) % networkCount;
    if (keys.down) selectedNetwork = (selectedNetwork + 1) % networkCount;
    if (keys.enter) {
      password = "";
      if (secured[selectedNetwork]) enteringPassword = true;
      else connectSelected();
    }
  } else if (keys.enter) page = (page + 1) % 5;
  if (page == 3 && keys.esc) page = 4;
  for (char key : keys.word) {
    lastKey = key;
    if (key == 'a' || key == 'A') M5Cardputer.Speaker.tone(1000, 150);
    if ((key == 'w' || key == 'W') && !scanning && !scanRetryPending && !connecting) {
      networkCount = -1;
      selectedNetwork = 0;
      page = 3;
      scanAttempts = 0;
      startScan();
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
  M5Cardputer.Display.setRotation(0);
  SPI.begin(kSdSck, kSdMiso, kSdMosi, kSdCs);
  sdPresent = SD.begin(kSdCs, SPI, 10000000) && SD.cardType() != CARD_NONE;
  Serial.printf("ADV diagnostics; board=%d sd=%d\n", (int)M5.getBoard(), sdPresent);
  draw();
}

void loop() {
  M5Cardputer.update();
  handleKeys();
  if (scanRetryPending && (int32_t)(millis() - scanRetryAt) >= 0) startScan();
  if (scanning) {
    const int result = WiFi.scanComplete();
    if (result >= 0 || result == WIFI_SCAN_FAILED) {
      Serial.printf("Wi-Fi scan attempt %u: complete=%d elapsed=%lu ms\n",
                    scanAttempts, result, millis() - scanStarted);
      scanning = false;
      if (result == WIFI_SCAN_FAILED && scanAttempts < 2) {
        WiFi.scanDelete();
        scanRetryPending = true;
        scanRetryAt = millis() + kScanRetryDelayMs;
        wifiMessage = "Retrying scan...";
      } else {
        networkCount = result < 0 ? 0 : min(result, kMaxNetworks);
        for (int i = 0; i < networkCount; ++i) {
          ssids[i] = WiFi.SSID(i);
          secured[i] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        }
        wifiMessage = result == WIFI_SCAN_FAILED ? "Scan timed out" : result == 0 ? "No networks found" : "";
        WiFi.scanDelete();
      }
      dirty = true;
    }
  }
  if (connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      connecting = false;
      wifiMessage = "Connected";
      dirty = true;
    } else if (millis() - connectStarted >= kConnectTimeoutMs) {
      WiFi.disconnect();
      connecting = false;
      wifiMessage = "Connection timed out";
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
