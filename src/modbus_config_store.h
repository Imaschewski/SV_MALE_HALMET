#ifndef HALMET_MODBUS_CONFIG_STORE_H_
#define HALMET_MODBUS_CONFIG_STORE_H_

#include <ArduinoJson.h>
#include <string>
#ifdef ARDUINO
#include <Arduino.h>
#else
class String;
#endif

namespace halmet {
constexpr size_t kMaxModbusConfigBytes = 4096;
inline size_t encode_modbus_config(const JsonDocument& document, std::string& bytes) {
  bytes.clear();
  if (document.overflowed() || measureMsgPack(document) > kMaxModbusConfigBytes)
    return 0;
  return serializeMsgPack(document, bytes);
}
inline DeserializationError decode_modbus_config(
    JsonDocument& document, const void* bytes, size_t size) {
  return deserializeMsgPack(document, bytes, size);
}
enum class ConfigLoad { Loaded, Missing, Error };
ConfigLoad load_modbus_config(const String& path, JsonDocument& document);
bool save_modbus_config(const String& path, JsonDocument& document);
bool allocate_modbus_boot(uint32_t& boot);
}
#endif
