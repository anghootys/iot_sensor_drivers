#ifndef JSON_PAYLOAD_H
#define JSON_PAYLOAD_H

#include <Arduino.h>

// Builds a JSON object for ThingsBoard telemetry, attributes and RPC
// responses. Normal values are escaped by the builder; addJson() is the
// escape hatch for an already valid nested JSON value.
//
// Example:
//   JsonPayload payload;
//   payload.add("temperature", 24.5f);
//   payload.add("humidity", 60);
//   payload.addBoolean("online", true);
//   platform.sendMqttTelemetry(payload);
//   platform.sendHttpTelemetry(payload);
class JsonPayload {
 public:
  JsonPayload() = default;

  // String values are quoted and escaped automatically.
  JsonPayload& add(const char* key, const char* value);
  JsonPayload& add(const char* key, const String& value);
  JsonPayload& addString(const char* key, const char* value);
  JsonPayload& addString(const char* key, const String& value);

  // Numeric and boolean values are written as JSON primitives.
  JsonPayload& add(const char* key, bool value);
  JsonPayload& addBoolean(const char* key, bool value);
  JsonPayload& add(const char* key, int value);
  JsonPayload& add(const char* key, unsigned int value);
  JsonPayload& add(const char* key, long value);
  JsonPayload& add(const char* key, unsigned long value);
  JsonPayload& add(const char* key, long long value);
  JsonPayload& add(const char* key, unsigned long long value);
  JsonPayload& add(const char* key, float value, uint8_t decimals = 2);
  JsonPayload& add(const char* key, double value, uint8_t decimals = 2);

  // Writes JSON null, or inserts an already valid JSON object, array,
  // string, number, boolean or null without quoting it again.
  JsonPayload& addNull(const char* key);
  JsonPayload& addJson(const char* key, const char* json);
  JsonPayload& addJson(const char* key, const String& json);

  // Converts a flat object to ThingsBoard's timestamped form:
  // {"ts":<milliseconds>,"values":{...}}. Call after adding values.
  JsonPayload& withTimestamp(unsigned long long timestampMs);

  // Returns the complete JSON object, or an empty String after invalid
  // input (for example an empty key or a NaN/infinite number).
  String toString() const;
  bool isValid() const;
  bool isEmpty() const;
  void clear();

 private:
  String fields_;
  bool valid_ = true;

  JsonPayload& addField_(const char* key, const String& value);
  static String escape_(const char* value);
};

#endif
