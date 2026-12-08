#pragma once
#include <cstdint>

namespace keyboard_navigation {
template <class Keys>
uint32_t signature(const Keys& keys) {
  uint32_t hash = 2166136261u;
  auto mix = [&hash](uint8_t value) { hash ^= value; hash *= 16777619u; };
  mix(keys.fn); mix(keys.esc); mix(keys.enter); mix(keys.backspace);
  mix(keys.tab); mix(keys.up); mix(keys.down); mix(keys.left); mix(keys.right);
  mix(keys.hid_keys.size());
  for (uint8_t key : keys.hid_keys) mix(key);
  mix(keys.word.size());
  for (char key : keys.word) mix((uint8_t)key);
  return hash;
}
template <class Characters>
int step(bool up, bool down, bool left, bool right, const Characters& word) {
  int delta = (down || right ? 1 : 0) - (up || left ? 1 : 0);
  if (delta) return delta;
  for (char key : word) {
    if (key == ';') return -1;  // ADV Up key without Fn.
    if (key == '.') return 1;   // ADV Down key without Fn.
  }
  return 0;
}
template <class Characters>
bool back(bool escape, bool backspace, const Characters& word) {
  if (escape || backspace) return true;
  for (char key : word) if (key == '`' || key == '~') return true;
  return false;
}
inline int select(int current, int count, int delta) {
  if (count <= 0 || !delta) return current;
  return (current + count + delta) % count;
}
}
