#pragma once

#include <ArduinoJson.h>
#include <stddef.h>
#include <stdint.h>

namespace watch {

inline bool is_json_whitespace(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

struct BoundedSliceReader {
  const char* data = nullptr;
  size_t len = 0;
  size_t pos = 0;

  int read() {
    if (data == nullptr || pos >= len) return -1;
    return static_cast<unsigned char>(data[pos++]);
  }

  size_t readBytes(char* buffer, size_t length) {
    if (data == nullptr || buffer == nullptr || pos >= len || length == 0) {
      return 0;
    }
    const size_t avail = len - pos;
    const size_t n = (length < avail) ? length : avail;
    for (size_t i = 0; i < n; ++i) {
      buffer[i] = data[pos + i];
    }
    pos += n;
    return n;
  }
};

// Deserializes a strict single JSON object spanning the entire [data, data + len)
// frame (allowing only standard JSON whitespace before '{' and after '}').
inline bool deserialize_json_object_exact(const char* data, size_t len,
                                          JsonDocument* doc) {
  if (data == nullptr || len == 0 || doc == nullptr) {
    return false;
  }
  size_t start = 0;
  while (start < len && is_json_whitespace(data[start])) {
    ++start;
  }
  if (start >= len || data[start] != '{') {
    return false;
  }
  BoundedSliceReader reader{data, len, start};
  const DeserializationError err = deserializeJson(*doc, reader);
  if (err || !doc->is<JsonObject>()) {
    return false;
  }
  for (size_t i = reader.pos; i < len; ++i) {
    if (!is_json_whitespace(data[i])) {
      return false;
    }
  }
  return true;
}

}  // namespace watch
