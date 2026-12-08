#include <Arduino.h>
#include <M5Cardputer.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_system.h>
#include <time.h>
#include "jira.h"
#include "jira_logic.h"
#include "keyboard_navigation.h"

namespace {
constexpr int kSdSck = 40, kSdMiso = 39, kSdMosi = 14, kSdCs = 12;
constexpr uint32_t kConnectTimeoutMs = 15000, kScanChannelMs = 500;
constexpr uint32_t kScanRetryDelayMs = 300;
constexpr int kMaxNetworks = 32, kVisibleNetworks = 5;
constexpr uint16_t kBg = 0x00C5, kHeader = 0x094A, kRow = 0x0907;
constexpr uint16_t kSelected = 0x120E, kFooter = 0x0949, kAccent = 0x355F;
constexpr uint16_t kText = 0xEFBF, kMuted = 0xA61B, kCyan = 0x76BE;
constexpr uint16_t kLine = 0x1A6F;

struct SavedNetwork {
  uint8_t version;
  char ssid[33];
  char password[65];
};

bool sdPresent = false, wifiPicker = false, enteringPassword = false;
bool connecting = false, scanning = false, scanRetryPending = false;
bool wifiSaveFailed = false, dirty = true, jiraDetail = false, jiraKeySort = false;
uint8_t scanAttempts = 0, jiraBoard = 0, jiraFilter = 0;
uint32_t scanStarted = 0, scanRetryAt = 0, connectStarted = 0;
uint32_t lastKeyboardSignature = 0, jiraSeenRevision = 0;
int16_t networkCount = -1;
int selectedNetwork = 0, jiraSelected = 0, jiraScroll = 0, jiraDetailScroll = 0;
int jiraVisibleCount = 0;
String ssids[kMaxNetworks], password, pendingSsid, pendingPassword, savedSsid, wifiMessage;
bool secured[kMaxNetworks];
jira::Snapshot jiraView;
uint8_t jiraVisible[jira::kIssues];

bool hasCharacter(const std::vector<char>& word, char key) {
  for (char current : word) if (current == key) return true;
  return false;
}

String shortText(const String& value, size_t limit) {
  String result;
  result.reserve(limit + 1);
  for (size_t i = 0; i < value.length() && result.length() < limit; ++i) {
    char c = value[i];
    result += c == '\n' || c == '\r' ? ' ' : c;
  }
  if (value.length() > limit && limit >= 2) {
    result.remove(limit - 2);
    result += "..";
  }
  return result;
}

bool readSavedNetwork(String& ssid, String& pass) {
  Preferences prefs;
  if (!prefs.begin("cardjira", true)) return false;
  SavedNetwork saved = {};
  bool valid = prefs.getBytesLength("lastnet") == sizeof(saved) &&
               prefs.getBytes("lastnet", &saved, sizeof(saved)) == sizeof(saved) &&
               saved.version == 1 && saved.ssid[32] == 0 && saved.password[64] == 0;
  prefs.end();
  if (!valid) return false;
  ssid = saved.ssid;
  pass = saved.password;
  memset(&saved, 0, sizeof(saved));
  return ssid.length() > 0 && ssid.length() <= 32 && pass.length() <= 64;
}

bool saveNetwork(const String& ssid, const String& pass) {
  SavedNetwork saved = {};
  saved.version = 1;
  ssid.toCharArray(saved.ssid, sizeof(saved.ssid));
  pass.toCharArray(saved.password, sizeof(saved.password));
  Preferences prefs;
  if (!prefs.begin("cardjira", false)) return false;
  bool ok = prefs.putBytes("lastnet", &saved, sizeof(saved)) == sizeof(saved);
  prefs.end();
  memset(&saved, 0, sizeof(saved));
  return ok;
}

void prepareJiraView() {
  jira::copy(jiraView);
  jiraVisibleCount = 0;
  for (uint8_t i = 0; i < jiraView.count; ++i) {
    const auto& issue = jiraView.issues[i];
    if (jiraBoard && !(issue.boards & (1u << (jiraBoard - 1)))) continue;
    if (!jira_logic::matchesCategory(issue.category.c_str(), jiraFilter)) continue;
    jiraVisible[jiraVisibleCount++] = i;
  }
  if (jiraKeySort) {
    for (int i = 1; i < jiraVisibleCount; ++i) {
      uint8_t value = jiraVisible[i];
      int j = i - 1;
      while (j >= 0 && (jira::defaultNewestFirst() ?
             jiraView.issues[jiraVisible[j]].key > jiraView.issues[value].key :
             jiraView.issues[jiraVisible[j]].updated < jiraView.issues[value].updated)) {
        jiraVisible[j + 1] = jiraVisible[j];
        --j;
      }
      jiraVisible[j + 1] = value;
    }
  }
  jiraSelected = constrain(jiraSelected, 0, max(0, jiraVisibleCount - 1));
  if (jiraScroll > jiraSelected) jiraScroll = jiraSelected;
  if (jiraSelected >= jiraScroll + 4) jiraScroll = jiraSelected - 3;
}

void drawFooter(const char* first, const char* second) {
  auto& lcd = M5Cardputer.Display;
  lcd.fillRect(0, 112, lcd.width(), 23, kFooter);
  lcd.drawFastHLine(0, 112, lcd.width(), kLine);
  lcd.setTextColor(kText, kFooter);
  lcd.setCursor(6, 115);
  lcd.print(first);
  lcd.setTextColor(kMuted, kFooter);
  lcd.setCursor(6, 125);
  lcd.print(second);
}

void drawWifiPicker() {
  auto& lcd = M5Cardputer.Display;
  if (enteringPassword) {
    lcd.setTextColor(kText, kBg);
    lcd.setCursor(8, 41);
    lcd.print("Password for");
    lcd.setCursor(8, 55);
    lcd.print(shortText(ssids[selectedNetwork], 34));
    lcd.setCursor(8, 73);
    for (size_t i = 0; i < password.length(); ++i) lcd.print('*');
    drawFooter("Enter connect  Backspace edit", "Esc cancel");
    return;
  }
  if (scanning || scanRetryPending) {
    lcd.setTextColor(kText, kBg);
    lcd.setCursor(8, 50);
    lcd.print("Scanning for Wi-Fi...");
  } else if (networkCount <= 0) {
    lcd.setTextColor(kText, kBg);
    lcd.setCursor(8, 48);
    lcd.print("No networks found");
    lcd.setTextColor(kMuted, kBg);
    lcd.setCursor(8, 64);
    lcd.print(shortText(wifiMessage, 36));
  } else {
    int start = selectedNetwork >= kVisibleNetworks ?
                selectedNetwork - kVisibleNetworks + 1 : 0;
    for (int row = 0; row < kVisibleNetworks && row + start < networkCount; ++row) {
      int index = row + start, y = 27 + row * 16;
      bool selected = index == selectedNetwork;
      uint16_t bg = selected ? kSelected : kRow;
      lcd.fillRect(0, y, lcd.width(), 16, bg);
      if (selected) lcd.fillRect(0, y, 3, 16, kAccent);
      lcd.setTextColor(selected ? kText : kCyan, bg);
      lcd.setCursor(7, y + 4);
      lcd.print(shortText(ssids[index], 32));
      lcd.setTextColor(kMuted, bg);
      lcd.setCursor(220, y + 4);
      lcd.print(secured[index] ? "*" : " ");
    }
  }
  drawFooter(";/. move  Enter join  Esc close", "P password  W rescan");
}

void drawDashboard() {
  auto& lcd = M5Cardputer.Display;
  prepareJiraView();
  lcd.fillScreen(kBg);
  lcd.setTextSize(1);
  lcd.fillRect(0, 0, lcd.width(), 25, kHeader);
  lcd.setTextColor(kText, kHeader);
  lcd.setCursor(6, 3);
  String board = jiraBoard && jiraBoard <= jira::boardCount() ?
                 jira::boardName(jiraBoard - 1) : "All boards";
  String title = wifiPicker ? "Wi-Fi" : jiraDetail && jiraVisibleCount ?
                 jiraView.issues[jiraVisible[jiraSelected]].key : board;
  lcd.printf("JIRA / %.16s", title.c_str());
  lcd.setTextColor(kCyan, kHeader);
  lcd.setCursor(166, 3);
  if (wifiPicker) lcd.print(scanning ? "SCAN" : "WIFI");
  else if (connecting) lcd.print("JOIN");
  else if (WiFi.status() != WL_CONNECTED) lcd.print("OFF");
  else if (jiraView.busy) lcd.print("SYNC");
  else if (jiraView.state == jira::State::AuthError) lcd.print("AUTH");
  else if (jiraView.state == jira::State::Error) lcd.print("ERR");
  else if (wifiSaveFailed) lcd.print("WIFI!");
  if (!wifiPicker) {
    lcd.setCursor(211, 3);
    lcd.printf("F:%c", "ATID"[jiraFilter]);
  }
  lcd.setTextColor(kMuted, kHeader);
  lcd.setCursor(6, 15);
  if (wifiPicker) lcd.print("Select a network");
  else if (connecting) lcd.print(shortText("Joining " + pendingSsid, 37));
  else if (WiFi.status() != WL_CONNECTED) lcd.print("Wi-Fi disconnected");
  else {
    lcd.printf("%d shown / %u loaded", jiraVisibleCount, jiraView.count);
    if (jiraView.lastSync > 1700000000) {
      time_t stamp = jiraView.lastSync;
      tm t;
      gmtime_r(&stamp, &t);
      lcd.setCursor(171, 15);
      lcd.printf("%02d:%02d UTC", t.tm_hour, t.tm_min);
    }
  }
  lcd.drawFastHLine(0, 24, lcd.width(), kLine);

  if (wifiPicker) {
    drawWifiPicker();
    return;
  }
  if (connecting || WiFi.status() != WL_CONNECTED) {
    lcd.setTextColor(kText, kBg);
    lcd.setCursor(8, 48);
    lcd.print(connecting ? "Connecting to Wi-Fi..." : "Wi-Fi unavailable");
    lcd.setTextColor(kMuted, kBg);
    lcd.setCursor(8, 64);
    lcd.print(shortText(connecting ? pendingSsid : wifiMessage, 36));
    if (!connecting) {
      lcd.setCursor(8, 80);
      lcd.print("Press W to choose a network");
    }
    drawFooter("Jira waits for Wi-Fi", "W choose network");
    return;
  }
  if (jiraDetail && jiraVisibleCount) {
    const auto& issue = jiraView.issues[jiraVisible[jiraSelected]];
    lcd.setTextColor(kText, kBg);
    String summary = shortText(issue.summary, 70);
    lcd.setCursor(6, 29);
    lcd.print(summary.substring(0, min((size_t)37, summary.length())));
    if (summary.length() > 37) {
      lcd.setCursor(6, 40);
      lcd.print(summary.substring(37));
    }
    lcd.setTextColor(kCyan, kBg);
    lcd.setCursor(6, 54);
    lcd.printf("%.11s  %.10s  %.10s",
               issue.status.c_str(), issue.priority.c_str(), issue.type.c_str());
    lcd.drawFastHLine(6, 66, lcd.width() - 12, kLine);
    String description = issue.description.isEmpty() ?
                         "Loading description..." : issue.description;
    int line = 0, shown = 0;
    for (size_t pos = 0; pos < description.length() && shown < 4;) {
      size_t end = min(pos + 37, description.length());
      size_t newline = description.indexOf('\n', pos);
      if (newline != (size_t)-1 && newline < end) end = newline;
      if (line++ >= jiraDetailScroll) {
        lcd.setTextColor(kMuted, kBg);
        lcd.setCursor(6, 70 + shown * 10);
        lcd.print(description.substring(pos, end));
        ++shown;
      }
      pos = end + (end < description.length() && description[end] == '\n' ? 1 : 0);
    }
    drawFooter("Esc/back: list   ;/. scroll", "Fn+Esc or backtick also works");
    return;
  }
  if (!jiraVisibleCount) {
    lcd.setTextColor(kText, kBg);
    lcd.setCursor(8, 48);
    const char* state = jiraView.state == jira::State::ConfigError ? "Configuration error" :
      jiraView.state == jira::State::Disabled ? "Jira disabled" :
      jiraView.state == jira::State::AuthError ? "Authentication failed" :
      jiraView.state == jira::State::Loading ? "Loading issues..." :
      jiraBoard && jiraView.count ? "No loaded issues on board" :
      jiraView.state == jira::State::Error ? "Request error" :
      jiraView.state == jira::State::Empty ? "No matching issues" : "No issues";
    lcd.print(state);
    lcd.setTextColor(kMuted, kBg);
    lcd.setCursor(8, 64);
    lcd.print(shortText(jiraBoard && jiraView.count ?
                        "Try All boards or refresh" : jiraView.message, 36));
  } else {
    for (int row = 0; row < 4 && row + jiraScroll < jiraVisibleCount; ++row) {
      int index = row + jiraScroll, y = 26 + row * 21;
      const auto& issue = jiraView.issues[jiraVisible[index]];
      bool selected = index == jiraSelected;
      uint16_t bg = selected ? kSelected : kRow;
      lcd.fillRect(0, y, lcd.width(), 21, bg);
      if (selected) lcd.fillRect(0, y, 3, 21, kAccent);
      lcd.setTextColor(selected ? kText : kCyan, bg);
      lcd.setCursor(6, y + 1);
      lcd.print(shortText(issue.key, 17));
      lcd.setTextColor(selected ? kCyan : kMuted, bg);
      lcd.setCursor(169, y + 1);
      lcd.print(shortText(issue.status, 10));
      lcd.setTextColor(selected ? kText : kMuted, bg);
      lcd.setCursor(6, y + 11);
      lcd.print(shortText(issue.summary, 37));
      lcd.drawFastHLine(6, y + 20, lcd.width() - 12, kLine);
    }
  }
  drawFooter(";/. move  Enter open  Tab board", "F filter  S sort  R sync  W WiFi");
}

void startScan() {
  wifiPicker = true;
  enteringPassword = false;
  networkCount = -1;
  selectedNetwork = 0;
  scanAttempts = 1;
  scanRetryPending = false;
  jira::setActive(false);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA)) {
    scanning = false;
    wifiMessage = "Wi-Fi initialization failed";
  } else {
    int result = WiFi.scanNetworks(true, false, false, kScanChannelMs);
    scanning = result == WIFI_SCAN_RUNNING;
    scanRetryPending = result == WIFI_SCAN_FAILED;
    scanStarted = millis();
    scanRetryAt = millis() + kScanRetryDelayMs;
    wifiMessage = scanning ? "" : "Scan start failed";
  }
  dirty = true;
}

void retryScan() {
  ++scanAttempts;
  int result = WiFi.scanNetworks(true, false, false, kScanChannelMs);
  scanning = result == WIFI_SCAN_RUNNING;
  scanRetryPending = false;
  scanStarted = millis();
  wifiMessage = scanning ? "" : "Scan failed";
  dirty = true;
}

void closePicker() {
  wifiPicker = false;
  enteringPassword = false;
  password = "";
  if (WiFi.status() == WL_CONNECTED) WiFi.setAutoReconnect(true);
  jira::setActive(true);
  dirty = true;
}

void connectNetwork(const String& ssid, const String& pass) {
  pendingSsid = ssid;
  pendingPassword = pass;
  wifiPicker = false;
  enteringPassword = false;
  password = "";
  jira::setActive(false);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  wl_status_t result = WiFi.begin(pendingSsid.c_str(), pendingPassword.c_str());
  connecting = result != WL_CONNECT_FAILED;
  connectStarted = millis();
  wifiMessage = connecting ? "" : "Connection start failed";
  if (!connecting) {
    pendingSsid = "";
    pendingPassword = "";
    jira::setActive(true);
  }
  dirty = true;
}

void connectSelected() {
  if (selectedNetwork < 0 || selectedNetwork >= networkCount) return;
  const String& ssid = ssids[selectedNetwork];
  if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) {
    closePicker();
    return;
  }
  String storedSsid, storedPass;
  if (ssid == savedSsid && readSavedNetwork(storedSsid, storedPass) && storedSsid == ssid) {
    connectNetwork(ssid, storedPass);
    storedPass = "";
  } else if (secured[selectedNetwork]) {
    password = "";
    enteringPassword = true;
  } else connectNetwork(ssid, "");
  dirty = true;
}

void handleKeys() {
  const auto& keys = M5Cardputer.Keyboard.keysState();
  uint32_t signature = keyboard_navigation::signature(keys);
  if (signature == lastKeyboardSignature) return;
  lastKeyboardSignature = signature;
  if (!M5Cardputer.Keyboard.isPressed()) return;
  bool back = keyboard_navigation::back(keys.esc, keys.backspace, keys.word);
  if (wifiPicker && enteringPassword) {
    if (keys.esc || hasCharacter(keys.word, 0x60)) {
      enteringPassword = false;
      password = "";
    } else {
      if (keys.backspace && !password.isEmpty()) password.remove(password.length() - 1);
      for (char key : keys.word)
        if (password.length() < 63 && key >= 32 && key <= 126) password += key;
      if (keys.space && password.length() < 63) password += ' ';
      if (keys.enter && selectedNetwork >= 0 && selectedNetwork < networkCount)
        connectNetwork(ssids[selectedNetwork], password);
    }
    dirty = true;
    return;
  }
  if (wifiPicker) {
    if (back) closePicker();
    else {
      int step = keyboard_navigation::step(keys.up, keys.down, keys.left, keys.right, keys.word);
      selectedNetwork = keyboard_navigation::select(selectedNetwork, networkCount, step);
      if (keys.enter && !scanning && networkCount > 0) connectSelected();
      for (char key : keys.word) {
        if ((key == 'p' || key == 'P') && networkCount > 0 && secured[selectedNetwork]) {
          password = "";
          enteringPassword = true;
        }
        if ((key == 'w' || key == 'W') && !scanning) startScan();
      }
    }
    dirty = true;
    return;
  }
  if (back) {
    if (jiraDetail) jiraDetail = false;
    dirty = true;
    return;
  }
  int step = keyboard_navigation::step(keys.up, keys.down, false, false, keys.word);
  if (jiraDetail) jiraDetailScroll = constrain(jiraDetailScroll + step, 0, 80);
  else {
    prepareJiraView();
    jiraSelected = constrain(jiraSelected + step, 0, max(0, jiraVisibleCount - 1));
    if (keys.tab || keys.left || keys.right ||
        hasCharacter(keys.word, ',') || hasCharacter(keys.word, '/')) {
      do { jiraBoard = (jiraBoard + 1) % (jira::boardCount() + 1); }
      while (jiraBoard && !jira::boardEnabled(jiraBoard - 1));
      jiraSelected = jiraScroll = 0;
    }
    if (keys.enter && jiraVisibleCount && WiFi.status() == WL_CONNECTED) {
      jiraDetail = true;
      jiraDetailScroll = 0;
      jira::requestDetail(jiraView.issues[jiraVisible[jiraSelected]].key);
    }
  }
  for (char key : keys.word) {
    if (key == 'w' || key == 'W') startScan();
    if (!jiraDetail) {
      if (key == 'f' || key == 'F') { jiraFilter = (jiraFilter + 1) % 4; jiraSelected = jiraScroll = 0; }
      if (key == 's' || key == 'S') jiraKeySort = !jiraKeySort;
      if (key == 'r' || key == 'R') jira::refresh();
    }
  }
  dirty = true;
}

void pollWifi() {
  if (scanRetryPending && (int32_t)(millis() - scanRetryAt) >= 0) retryScan();
  if (scanning) {
    int result = WiFi.scanComplete();
    if (result >= 0 || result == WIFI_SCAN_FAILED) {
      scanning = false;
      if (result == WIFI_SCAN_FAILED && scanAttempts < 2) {
        WiFi.scanDelete();
        scanRetryPending = true;
        scanRetryAt = millis() + kScanRetryDelayMs;
      } else {
        networkCount = result < 0 ? 0 : min(result, kMaxNetworks);
        for (int i = 0; i < networkCount; ++i) {
          ssids[i] = WiFi.SSID(i);
          secured[i] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        }
        wifiMessage = result == WIFI_SCAN_FAILED ? "Scan timed out" :
                      result == 0 ? "No networks found" : "";
        WiFi.scanDelete();
        if (WiFi.status() == WL_CONNECTED) WiFi.setAutoReconnect(true);
      }
      dirty = true;
    }
  }
  if (!connecting) return;
  if (WiFi.status() == WL_CONNECTED) {
    connecting = false;
    WiFi.setAutoReconnect(true);
    String storedSsid, storedPass;
    bool alreadySaved = readSavedNetwork(storedSsid, storedPass) &&
                        storedSsid == pendingSsid && storedPass == pendingPassword;
    storedPass = "";
    wifiSaveFailed = !alreadySaved && !saveNetwork(pendingSsid, pendingPassword);
    if (!wifiSaveFailed) savedSsid = pendingSsid;
    pendingSsid = "";
    pendingPassword = "";
    wifiMessage = "";
    jira::setActive(true);
    dirty = true;
  } else if (millis() - connectStarted >= kConnectTimeoutMs) {
    WiFi.disconnect();
    connecting = false;
    bool tryingSaved = pendingSsid == savedSsid;
    pendingSsid = "";
    pendingPassword = "";
    wifiMessage = tryingSaved ? "Saved network unavailable" : "Connection timed out";
    jira::setActive(true);
    dirty = true;
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  auto config = M5.config();
  M5Cardputer.begin(config, true);
  M5Cardputer.Display.setRotation(0);
  SPI.begin(kSdSck, kSdMiso, kSdMosi, kSdCs);
  sdPresent = SD.begin(kSdCs, SPI, 10000000) && SD.cardType() != CARD_NONE;
  Serial.printf("ADV boot: reset_reason=%d board=%d sd=%d heap=%u\n",
                (int)esp_reset_reason(), (int)M5.getBoard(), sdPresent,
                (unsigned)ESP.getFreeHeap());
  jira::begin(sdPresent);
  String storedSsid, storedPass;
  if (readSavedNetwork(storedSsid, storedPass)) {
    savedSsid = storedSsid;
    connectNetwork(storedSsid, storedPass);
    storedPass = "";
  } else {
    wifiMessage = "No saved Wi-Fi";
    jira::setActive(true);
  }
  drawDashboard();
  jiraSeenRevision = jira::revision();
  dirty = false;
}

void loop() {
  M5Cardputer.update();
  handleKeys();
  pollWifi();
  if (jira::revision() != jiraSeenRevision) dirty = true;
  if (dirty) {
    drawDashboard();
    jiraSeenRevision = jira::revision();
    dirty = false;
  }
  delay(5);
}
