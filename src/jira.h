#pragma once
#include <Arduino.h>
#include <SD.h>

namespace jira {
constexpr uint8_t kBoards = 8;
constexpr uint8_t kIssues = 40;
struct Board { uint32_t id = 0; String name; String jql; bool enabled = true; };
struct Config {
  bool enabled = false, scoped = false, cache = false;
  String site, email, token, cloudId, jql;
  Board boards[kBoards];
  uint8_t boardCount = 0, pageSize = 10;
  uint16_t refreshMinutes = 15, timeoutSeconds = 10;
  bool newestFirst = true;
};
struct Issue {
  String key, summary, status, category, priority, type, updated, description;
  uint8_t boards = 0;
};
enum class State : uint8_t { Disabled, ConfigError, Offline, Loading, Ready, Empty, AuthError, Error };
struct Snapshot {
  State state = State::Disabled;
  String message;
  Issue issues[kIssues];
  uint8_t count = 0;
  uint32_t lastSync = 0;
  bool busy = false;
};
void begin(bool sdPresent);
void setActive(bool active);
void refresh();
void copy(Snapshot& out);
uint8_t boardCount();
String boardName(uint8_t index);
bool boardEnabled(uint8_t index);
bool defaultNewestFirst();
uint32_t revision();
void requestDetail(const String& key);
}
