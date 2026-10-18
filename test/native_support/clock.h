#ifndef HALMET_TEST_NATIVE_CLOCK_H_
#define HALMET_TEST_NATIVE_CLOCK_H_

#include <chrono>
#include <cstdint>

extern "C" uint32_t millis() {
  return static_cast<uint32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now().time_since_epoch()).count());
}

#endif
