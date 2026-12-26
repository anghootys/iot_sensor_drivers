#include "JsonPayload.h"
#include <math.h>
#include <stdio.h>

namespace {

String quoted(const String& value) {
  String result = "\"";
  result += value;
  result += "\"";
  return result;
}

}  // namespace

String JsonPayload::escape_(const char* value) {
  static const char kHexDigits[] = "0123456789ABCDEF";
  String escaped;
  if (value == nullptr) return escaped;

  const unsigned char* p = reinterpret_cast<const unsigned char*>(value);
  while (*p != '\0') {
    switch (*p) {
      case '"': escaped += "\\\""; break;
      case '\\': escaped += "\\\\"; break;
      case '\b': escaped += "\\b"; break;
      case '\f': escaped += "\\f"; break;
      case '\n': escaped += "\\n"; break;
      case '\r': escaped += "\\r"; break;
      case '\t': escaped += "\\t"; break;
      default:
        if (*p < 0x20) {
          escaped += "\\u00";
          escaped += kHexDigits[(*p >> 4) & 0x0F];
          escaped += kHexDigits[*p & 0x0F];
        } else {
          escaped += static_cast<char>(*p);
        }
        break;
    }
    ++p;
  }
  return escaped;
}

JsonPayload& JsonPayload::addField_(const char* key, const String& value) {
  if (!valid_) return *this;
  if (key == nullptr || key[0] == '\0') {
    valid_ = false;
    return *this;
  }

  if (!fields_.isEmpty()) fields_ += ",";
  fields_ += "\"";
  fields_ += escape_(key);
  fields_ += "\":";
  fields_ += value;
  return *this;
}

JsonPayload& JsonPayload::add(const char* key, const char* value) {
  if (value == nullptr) return addNull(key);
  return addField_(key, quoted(escape_(value)));
}

JsonPayload& JsonPayload::add(const char* key, const String& value) {
  return add(key, value.c_str());
}

JsonPayload& JsonPayload::addString(const char* key, const char* value) {
  return add(key, value);
}

JsonPayload& JsonPayload::addString(const char* key, const String& value) {
  return add(key, value);
}

JsonPayload& JsonPayload::addNull(const char* key) {
  return addField_(key, "null");
}

JsonPayload& JsonPayload::addBoolean(const char* key, bool value) {
  return addField_(key, value ? "true" : "false");
}

JsonPayload& JsonPayload::add(const char* key, bool value) {
  return addBoolean(key, value);
}

JsonPayload& JsonPayload::add(const char* key, int value) {
  return addField_(key, String(value));
}

JsonPayload& JsonPayload::add(const char* key, unsigned int value) {
  return addField_(key, String(value));
}

JsonPayload& JsonPayload::add(const char* key, long value) {
  return addField_(key, String(value));
}

JsonPayload& JsonPayload::add(const char* key, unsigned long value) {
  return addField_(key, String(value));
}

JsonPayload& JsonPayload::add(const char* key, long long value) {
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "%lld", value);
  return addField_(key, String(buffer));
}

JsonPayload& JsonPayload::add(const char* key, unsigned long long value) {
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "%llu", value);
  return addField_(key, String(buffer));
}

JsonPayload& JsonPayload::add(const char* key, float value, uint8_t decimals) {
  if (!isfinite(static_cast<double>(value))) {
    valid_ = false;
    return *this;
  }
  if (decimals > 9) decimals = 9;
  return addField_(key, String(value, static_cast<unsigned int>(decimals)));
}

JsonPayload& JsonPayload::add(const char* key, double value, uint8_t decimals) {
  if (!isfinite(value)) {
    valid_ = false;
    return *this;
  }
  if (decimals > 9) decimals = 9;
  return addField_(key, String(value, static_cast<unsigned int>(decimals)));
}

JsonPayload& JsonPayload::addJson(const char* key, const char* json) {
  if (json == nullptr || json[0] == '\0') {
    valid_ = false;
    return *this;
  }
  return addField_(key, String(json));
}

JsonPayload& JsonPayload::addJson(const char* key, const String& json) {
  if (json.isEmpty()) {
    valid_ = false;
    return *this;
  }
  return addField_(key, json);
}

JsonPayload& JsonPayload::withTimestamp(unsigned long long timestampMs) {
  if (!valid_ || fields_.isEmpty()) {
    valid_ = false;
    return *this;
  }

  const String values = toString();
  clear();
  add("ts", timestampMs);
  addJson("values", values);
  return *this;
}

String JsonPayload::toString() const {
  if (!valid_) return String();
  String result = "{";
  result += fields_;
  result += "}";
  return result;
}

bool JsonPayload::isValid() const { return valid_; }

bool JsonPayload::isEmpty() const { return fields_.isEmpty(); }

void JsonPayload::clear() {
  fields_ = "";
  valid_ = true;
}
