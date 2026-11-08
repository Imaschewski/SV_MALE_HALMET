#include "display_modbus.h"

#include <atomic>

#include "display_modbus_backend.h"
#include "display_modbus_state.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "halmet_const.h"
#include "modbus_config_store.h"
#include "freertos/semphr.h"

// Arduino's word macro conflicts with RegisterImage::word.
#undef word

#ifdef HALMET_MODBUS_ESPIDF
// esp-modbus 1.0.18 uses these before port.h defines them.
#define PR_BEGIN_EXTERN_C extern "C" {
#define PR_END_EXTERN_C }
extern "C" {
#include "mbcontroller.h"
#include "mbc_slave.h"
#include "mbfunc.h"
}

namespace {
halmet::modbus::RuntimeBackend backend;
halmet::modbus::DisplayModbusState state(&backend);
halmet::modbus::RegisterImage published;
SemaphoreHandle_t state_mutex = nullptr;
uint64_t acceptance_generation = 0;
halmet::modbus::Exception write_exception = halmet::modbus::Exception::None;
std::atomic<bool> accepting_requests{false};
const char* const kTag = "Display Modbus";

uint64_t now_ms() { return esp_timer_get_time() / 1000ULL; }

struct StateLock {
  StateLock() { xSemaphoreTake(state_mutex, portMAX_DELAY); }
  ~StateLock() { xSemaphoreGive(state_mutex); }
};

eMBErrorCode read_inputs(UCHAR* buffer, USHORT address, USHORT count) {
  if (!accepting_requests.load(std::memory_order_acquire)) {
    return MB_EIO;
  }
  uint16_t words[125];
  StateLock lock;
  if (count > 125 || !published.read(static_cast<uint16_t>(address - 1), count, words)) {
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
    return MB_EIO;
  }
  uint16_t words[halmet::modbus::kCommandWords];
  if (mode == MB_REG_WRITE) {
    if (count != halmet::modbus::kCommandWords) return MB_EIO;
    for (unsigned i = 0; i < count; ++i) {
      words[i] = (uint16_t{buffer[2 * i]} << 8) | buffer[2 * i + 1];
    }
    StateLock lock;
    const auto old_phase = state.phase();
    write_exception = state.write_command(
        static_cast<uint16_t>(address - 1), count, words, now_ms());
    if (write_exception != halmet::modbus::Exception::None) {
      return write_exception == halmet::modbus::Exception::IllegalAddress ? MB_ENOREG :
             write_exception == halmet::modbus::Exception::Busy ? MB_ETIMEDOUT : MB_EIO;
    }
    if (old_phase != halmet::modbus::Phase::Running &&
        state.phase() == halmet::modbus::Phase::Running) {
      ++acceptance_generation;
      // Immediate coherent RUNNING echo; no backend, sensor or flash in callback.
      published.u32(0x0100, halmet::modbus::join_words(words[4], words[5]));
      published.u32(0x0102, halmet::modbus::join_words(words[6], words[7]));
      published.word(0x0104, words[0]);
      published.word(0x0105, words[1]);
      published.u32(0x0106, halmet::modbus::join_words(words[2], words[3]));
      published.word(0x0108, static_cast<uint16_t>(halmet::modbus::Phase::Running));
      published.word(0x0109, 0);
      published.word(0x010a, 0);
      published.u32(0x010b, 0);
      published.word(0x010d, words[8]);
    }
  } else {
    if (count > halmet::modbus::kCommandWords) return MB_ENOREG;
    StateLock lock;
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

eMBException write_multiple(UCHAR* frame, USHORT* length) {
  // FreeModbus owns FC16 response formation; validate its nine-word V2 envelope
  // before its standard handler (1.0.18 does not check exact payload length).
  if (!frame || !length || *length < 6) return MB_EX_ILLEGAL_DATA_VALUE;
  const uint16_t address = (uint16_t{frame[1]} << 8) | frame[2];
  const uint16_t count = (uint16_t{frame[3]} << 8) | frame[4];
  if (address != halmet::modbus::kCommandStart) return MB_EX_ILLEGAL_DATA_ADDRESS;
  if (count != halmet::modbus::kCommandWords || frame[5] != 2 * count ||
      *length != 6 + 2 * count) return MB_EX_ILLEGAL_DATA_VALUE;
  write_exception = halmet::modbus::Exception::None;
  const auto result = eMBFuncWriteMultipleHoldingRegister(frame, length);
  return write_exception == halmet::modbus::Exception::None
      ? result : static_cast<eMBException>(write_exception);
}

eMBException unsupported(UCHAR*, USHORT*) { return MB_EX_ILLEGAL_FUNCTION; }
}  // namespace

// Espressif's weak receive hook filters broadcasts before any register access.
// CRC, RTU timing, PDU validation and exception encoding remain library-owned.
extern "C" BOOL xMBPortSerialGetRequest(UCHAR** frame, USHORT* length) {
  return *length > 0 && (*frame)[0] == sensesp::kDisplayModbusAddress;
}

namespace halmet {
modbus::RuntimeBackend& display_modbus_backend() { return backend; }

void update_display_modbus() {
  if (!accepting_requests.load(std::memory_order_acquire)) return;
  modbus::DisplayModbusState working(&backend);
  uint64_t generation;
  bool execute;
  {
    StateLock lock;
    working = state;
    generation = acceptance_generation;
    execute = state.phase() == modbus::Phase::Running;
  }
  working.publish(backend.capture(now_ms()));
  if (execute) {
    working.tick(now_ms());
    working.publish(backend.capture(now_ms()));
  }
  modbus::RegisterImage next;
  for (const auto& block : modbus::kInputBlocks) {
    uint16_t words[28];
    working.read_inputs(block.address, block.count, words, now_ms());
    for (unsigned i = 0; i < block.count; ++i)
      next.word(block.address + i, words[i]);
  }
  {
    StateLock lock;
    if (generation != acceptance_generation) return;
    if (execute) state = working;
    published = next;
  }
}

bool start_display_modbus() {
  state_mutex = xSemaphoreCreateMutex();
  if (!state_mutex) {
    ESP_LOGE(kTag, "State mutex allocation failed");
    return false;
  }
  uint32_t boot = 0;
  const bool boot_ready = allocate_modbus_boot(boot);
  state.ready(now_ms(), boot_ready ? boot : 0);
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
    if (eMBRegisterCB(16, write_multiple) != MB_ENOERR) error = ESP_FAIL;
  }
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
                         sensesp::kDisplayRxPin, UART_PIN_NO_CHANGE,
                         UART_PIN_NO_CHANGE);
  }
  if (error == ESP_OK) {
    error = uart_set_word_length(UART_NUM_2, UART_DATA_8_BITS);
  }
  if (error == ESP_OK) {
    error = uart_set_stop_bits(UART_NUM_2, UART_STOP_BITS_1);
  }
  if (error == ESP_OK) {
    error = uart_set_mode(UART_NUM_2, UART_MODE_UART);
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
  accepting_requests.store(true, std::memory_order_release);
  update_display_modbus();
  ESP_LOGI(kTag, "RTU slave 1 ready, UART2 19200 8E1, automatic direction; boot %lu",
           static_cast<unsigned long>(boot));
  if (!boot_ready) ESP_LOGE(kTag, "Persistent boot unavailable: read-only Fault");
  return true;
}
}  // namespace halmet
#else
namespace halmet {
namespace { modbus::RuntimeBackend backend; }
modbus::RuntimeBackend& display_modbus_backend() { return backend; }
void update_display_modbus() {}
bool start_display_modbus() {
  ESP_LOGE("Display Modbus",
           "RTU unavailable in Arduino-only compile-check; use halmet_espidf");
  return false;
}
}  // namespace halmet
#endif
