#pragma once
#include <cstdint>
#include <string>
#include <cstddef>
namespace esphome {
inline uint32_t test_millis = 0;
inline uint32_t millis() { return test_millis; }
constexpr size_t format_hex_pretty_size(size_t byte_count) { return byte_count * 3; }
template<size_t N> inline char *format_hex_pretty_to(char (&buffer)[N], const uint8_t *, size_t) {
  buffer[0] = '\0';
  return buffer;
}
}  // namespace esphome
