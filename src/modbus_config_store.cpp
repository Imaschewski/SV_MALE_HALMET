#include "modbus_config_store.h"

#include <vector>
#include <string>
#include "esp_log.h"
#include "nvs.h"

namespace halmet {
namespace {
constexpr const char* kTag = "Modbus config";
void key_for(const String& path, char (&key)[16]) {
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < path.length(); ++i)
    hash = (hash ^ static_cast<uint8_t>(path[i])) * 1099511628211ULL;
  snprintf(key, sizeof(key), "c%014llx",
           static_cast<unsigned long long>(hash & 0x00ffffffffffffffULL));
}
ConfigLoad read(nvs_handle_t handle, const char* key, const String& path,
                JsonDocument& document) {
  size_t size = 0;
  auto error = nvs_get_blob(handle, key, nullptr, &size);
  if (error == ESP_ERR_NVS_NOT_FOUND) return ConfigLoad::Missing;
  if (error != ESP_OK || size == 0 || size > kMaxModbusConfigBytes) {
    ESP_LOGE(kTag, "Invalid config size for %s: %s", path.c_str(), esp_err_to_name(error));
    return ConfigLoad::Error;
  }
  std::vector<char> bytes(size);
  error = nvs_get_blob(handle, key, bytes.data(), &size);
  if (error != ESP_OK || decode_modbus_config(document, bytes.data(), size) ||
      document["_config_path"].as<String>() != path) {
    ESP_LOGE(kTag, "Config read/identity failure for %s", path.c_str());
    return ConfigLoad::Error;
  }
  return ConfigLoad::Loaded;
}
}
ConfigLoad load_modbus_config(const String& path, JsonDocument& document) {
  nvs_handle_t handle;
  const auto error = nvs_open("halmet-modbus", NVS_READONLY, &handle);
  if (error == ESP_ERR_NVS_NOT_FOUND) return ConfigLoad::Missing;
  if (error != ESP_OK) {
    ESP_LOGE(kTag, "NVS open failed: %s", esp_err_to_name(error));
    return ConfigLoad::Error;
  }
  char key[16];
  key_for(path, key);
  const auto result = read(handle, key, path, document);
  nvs_close(handle);
  return result;
}
bool save_modbus_config(const String& path, JsonDocument& document) {
  nvs_handle_t handle;
  auto error = nvs_open("halmet-modbus", NVS_READWRITE, &handle);
  if (error != ESP_OK) {
    ESP_LOGE(kTag, "NVS write open failed: %s", esp_err_to_name(error));
    return false;
  }
  char key[16];
  key_for(path, key);
  JsonDocument previous;
  if (read(handle, key, path, previous) == ConfigLoad::Error) {
    nvs_close(handle);
    return false;
  }
  document["_config_path"] = path;
  std::string serialized;
  const size_t size = encode_modbus_config(document, serialized);
  if (size == 0) {
    ESP_LOGE(kTag, "Incomplete/oversized config for %s", path.c_str());
    nvs_close(handle);
    return false;
  }
  error = nvs_set_blob(handle, key, serialized.data(), size);
  if (error == ESP_OK) error = nvs_commit(handle);
  JsonDocument verified;
  bool matches = false;
  if (error == ESP_OK && read(handle, key, path, verified) == ConfigLoad::Loaded) {
    std::string roundtrip;
    encode_modbus_config(verified, roundtrip);
    matches = serialized == roundtrip;
  }
  nvs_close(handle);
  if (error != ESP_OK || !matches)
    ESP_LOGE(kTag, "NVS transaction/readback failed for %s: %s",
             path.c_str(), esp_err_to_name(error));
  return error == ESP_OK && matches;
}
bool allocate_modbus_boot(uint32_t& boot) {
  boot = 0;
  nvs_handle_t handle;
  auto error = nvs_open("halmet-modbus", NVS_READWRITE, &handle);
  if (error != ESP_OK) {
    ESP_LOGE(kTag, "Boot store open failed: %s", esp_err_to_name(error));
    return false;
  }
  uint32_t previous = 0;
  error = nvs_get_u32(handle, "boot", &previous);
  if (error == ESP_ERR_NVS_NOT_FOUND) error = ESP_OK;
  if (error == ESP_OK && previous == UINT32_MAX) error = ESP_ERR_INVALID_STATE;
  const uint32_t next = previous == UINT32_MAX ? 0 : previous + 1;
  if (error == ESP_OK) error = nvs_set_u32(handle, "boot", next);
  if (error == ESP_OK) error = nvs_commit(handle);
  uint32_t verified = 0;
  if (error == ESP_OK) error = nvs_get_u32(handle, "boot", &verified);
  nvs_close(handle);
  if (error != ESP_OK || verified != next || !next) {
    ESP_LOGE(kTag, "Boot allocation failed/exhausted: %s", esp_err_to_name(error));
    return false;
  }
  boot = next;
  return true;
}
}
