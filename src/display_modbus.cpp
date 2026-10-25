#include "display_modbus.h"

#include <atomic>

#include "display_modbus_state.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "halmet_const.h"

#ifdef HALMET_MODBUS_ESPIDF
extern "C" {
#include "mbcontroller.h"
#include "mbc_slave.h"
}

namespace {
halmet::modbus::DisplayModbusState state;
std::atomic<bool> accepting_requests{false};
const char* const kTag = "Display Modbus";

uint64_t now_seconds() { return esp_timer_get_time() / 1000000ULL; }

eMBErrorCode read_inputs(UCHAR* buffer, USHORT address, USHORT count) {
  if (!accepting_requests.load(std::memory_order_acquire)) {
    return MB_EILLSTATE;
  }
  uint16_t words[125];
  if (count > 125 || !state.read_inputs(address - 1, count, words, now_seconds())) {
    return MB_ENOREG;
  }
  for (unsigned i = 0; i < count; ++i) {
    buffer[2 * i] = words[i] >> 8;
    buffer[2 * i + 1] = words[i] & 0xff;
  }
  return MB_ENOERR;
}

eMBErrorCode holding(UCHAR* buffer, USHORT address, USHORT count,
                    eMBRegisterMode mode) {
  if (!accepting_requests.load(std::memory_order_acquire)) {
    return MB_EILLSTATE;
  }
  uint16_t words[halmet::modbus::kCommandWords];
  if (count > halmet::modbus::kCommandWords) {
    return MB_ENOREG;
  }
  if (mode == MB_REG_WRITE) {
    for (unsigned i = 0; i < count; ++i) {
      words[i] = (uint16_t{buffer[2 * i]} << 8) | buffer[2 * i + 1];
    }
    if (!state.write_command(address - 1, count, words)) {
      return MB_ENOREG;
    }
    ESP_LOGI(kTag, "Command sequence %u processed (HALMET alarm backend absent)",
             words[0]);
  } else {
    if (!state.read_holding(address - 1, count, words)) {
      return MB_ENOREG;
    }
    for (unsigned i = 0; i < count; ++i) {
      buffer[2 * i] = words[i] >> 8;
      buffer[2 * i + 1] = words[i] & 0xff;
    }
  }
  return MB_ENOERR;
}

eMBException unsupported(UCHAR*, USHORT*) { return MB_EX_ILLEGAL_FUNCTION; }
}  // namespace

// Espressif's weak receive hook filters broadcasts before any register access.
// CRC, RTU timing, PDU validation and exception encoding remain library-owned.
extern "C" BOOL xMBPortSerialGetRequest(UCHAR** frame, USHORT* length) {
  return *length > 0 && (*frame)[0] == sensesp::kDisplayModbusAddress;
}

namespace halmet {
bool start_display_modbus() {
  void* controller = nullptr;
  esp_err_t error = mbc_slave_init(MB_PORT_SERIAL_SLAVE, &controller);
  if (error != ESP_OK) {
    ESP_LOGE(kTag, "Slave init failed: %s", esp_err_to_name(error));
    state.fault();
    return false;
  }
  // Pinned esp-modbus 1.0.18 controller callback extension: synchronous access
  // avoids the lossy notification queue and makes each FC16 command atomic.
  auto* interface = static_cast<mb_slave_interface_t*>(controller);
  interface->slave_reg_cb_input = read_inputs;
  interface->slave_reg_cb_holding = holding;
  mb_communication_info_t config{};
  config.mode = MB_MODE_RTU;
  config.slave_addr = sensesp::kDisplayModbusAddress;
  config.port = UART_NUM_2;
  config.baudrate = sensesp::kDisplayModbusBaud;
  config.parity = UART_PARITY_EVEN;
  error = mbc_slave_setup(&config);
  if (error == ESP_OK) {
    // Register handlers before the library task starts accepting requests.
    for (UCHAR function : {UCHAR{1}, UCHAR{2}, UCHAR{5}, UCHAR{6},
                           UCHAR{15}, UCHAR{17}, UCHAR{23}}) {
      if (eMBRegisterCB(function, unsupported) != MB_ENOERR) {
        error = ESP_FAIL;
        break;
      }
    }
  }
  if (error == ESP_OK) {
    error = mbc_slave_start();
  }
  if (error == ESP_OK) {
    error = uart_set_pin(UART_NUM_2, sensesp::kDisplayTxPin,
                         sensesp::kDisplayRxPin, sensesp::kDisplayDeRePin,
                         UART_PIN_NO_CHANGE);
  }
  if (error == ESP_OK) {
    error = uart_set_word_length(UART_NUM_2, UART_DATA_8_BITS);
  }
  if (error == ESP_OK) {
    error = uart_set_stop_bits(UART_NUM_2, UART_STOP_BITS_1);
  }
  if (error == ESP_OK) {
    error = uart_set_mode(UART_NUM_2, UART_MODE_RS485_HALF_DUPLEX);
  }
  if (error != ESP_OK) {
    ESP_LOGE(kTag, "Slave startup failed: %s", esp_err_to_name(error));
    state.fault();
    const auto cleanup = mbc_slave_destroy();
    if (cleanup != ESP_OK) {
      ESP_LOGE(kTag, "Slave cleanup failed: %s", esp_err_to_name(cleanup));
    }
    return false;
  }
  state.ready(now_seconds());
  accepting_requests.store(true, std::memory_order_release);
  ESP_LOGW(kTag, "RTU slave 1 ready, 19200 8E1; no alarm backend; boot counter 0");
  return true;
}
}  // namespace halmet
#else
namespace halmet {
bool start_display_modbus() {
  ESP_LOGE("Display Modbus",
           "RTU unavailable in Arduino-only compile-check; use halmet_espidf");
  return false;
}
}  // namespace halmet
#endif
