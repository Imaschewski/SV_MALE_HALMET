#ifndef HALMET_TEST_ESP_LOG_H_
#define HALMET_TEST_ESP_LOG_H_

#include <cstdio>

#define ESP_LOGW(tag, format, ...) \
  std::fprintf(stderr, "[%s] " format "\n", tag, ##__VA_ARGS__)

#endif
