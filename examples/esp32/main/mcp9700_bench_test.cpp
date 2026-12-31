// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file mcp9700_bench_test.cpp
 * @brief The bench test of docs/bench-rig.md on an ESP32-C6. The steps are in bench_test.hpp; this
 * file is the board: the pins, the ADC and the operator's keyboard.
 *
 * Not yet run on hardware.
 */
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "bench_test.hpp"
#include "esp32_mcp9700_port.hpp"
#include "mcp9700.hpp"
#include "mcp9700_kconfig.hpp"

namespace {

/// The rig of docs/bench-rig.md. GPIO0 to GPIO3 are no strapping pins.
class EspBoard {
public:
  static constexpr uint8_t kSensorChannel = 0; ///< GPIO0: VOUT, or a fault.
  static constexpr uint8_t kSupplyChannel = 2; ///< GPIO2: the sensor's VDD pin.
  static constexpr int kSupplyPin = 3;         ///< GPIO3: powers the sensor through 200 ohm.
  static constexpr int kDividerPin = 1;        ///< GPIO1: the top of the 10 k / 20 k divider.
  static constexpr uint32_t kAdcFullScaleMv = Esp32Mcp9700Core::kAdcFullScaleMv;
  /// ESP32-C6 datasheet v1.6, Table 5-6: total error after calibration at 12 dB.
  static constexpr uint32_t kAdcErrorMv = 40;

  bool AdcUp() noexcept {
    if (ready_) {
      return true;
    }
    gpio_config_t io{};
    io.pin_bit_mask = 1ULL << static_cast<unsigned>(kDividerPin);
    io.mode = GPIO_MODE_OUTPUT;
    ready_ = gpio_set_level(static_cast<gpio_num_t>(kDividerPin), 0) == ESP_OK &&
             gpio_config(&io) == ESP_OK && core_.Init(true);
    return ready_;
  }
  bool Convert(uint8_t channel, uint32_t& mv) noexcept {
    return core_.Read(channel, mv);
  }
  bool Supply(bool on) noexcept {
    return core_.SetPower(on);
  }
  void DividerLevel(bool high) noexcept {
    (void)gpio_set_level(static_cast<gpio_num_t>(kDividerPin), high ? 1U : 0U);
  }
  void DelayUs(uint32_t us) noexcept {
    if (us < 20'000U) {
      esp_rom_delay_us(us);
    } else {
      vTaskDelay(pdMS_TO_TICKS(us / 1000U) + 1U); // long waits leave the CPU to the idle task
    }
  }
  int64_t NowUs() noexcept {
    return esp_timer_get_time();
  }
  std::size_t FreeHeap() noexcept {
    return heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
  }
  void Print(const char* line) noexcept {
    (void)std::printf("%s\n", line);
    (void)std::fflush(stdout);
  }

  bool Wire(BenchWiring wiring) noexcept {
    const char* to = "";
    switch (wiring) {
    case BenchWiring::Sensor:
      to = "the sensor's VOUT";
      break;
    case BenchWiring::Ground:
      to = "GND (take it off VOUT first: never short VOUT)";
      break;
    case BenchWiring::Supply:
      to = "3V3 (not to VOUT)";
      break;
    case BenchWiring::Divider:
      to = "the middle of the divider";
      break;
    }
    (void)std::printf("\n>> Wire GPIO0 to %s, then press Enter (s = skip): ", to);
    std::array<char, 16> line{};
    return ReadLine(line);
  }

  bool Ask(BenchQuestion question, int32_t& answer) noexcept {
    const bool meter = question == BenchQuestion::MeterMilliVolts;
    const char* what = "";
    switch (question) {
    case BenchQuestion::MeterMilliVolts:
      what = "Measure VOUT against GND with the multimeter; type the millivolts";
      break;
    case BenchQuestion::RoomTemperature:
      what = "Sensor and reference side by side for 5 minutes; type the reference in C";
      break;
    case BenchQuestion::IceBath:
      what = "Both in the stirred ice bath for 5 minutes; type the reference in C";
      break;
    case BenchQuestion::WarmWater:
      what = "Both in the stirred warm water for 5 minutes; type the reference in C";
      break;
    }
    while (true) {
      (void)std::printf("\n>> %s (s = skip): ", what);
      std::array<char, 16> line{};
      if (!ReadLine(line)) {
        return false;
      }
      char* end = nullptr;
      const float value = std::strtof(line.data(), &end);
      if (end != line.data() && *end == '\0' && value > -100.0F && value < 5000.0F) {
        answer = static_cast<int32_t>(std::lround(meter ? value : value * 1000.0F));
        return true;
      }
    }
  }

private:
  /// One line from the console; false when it is "s".
  static bool ReadLine(std::array<char, 16>& line) noexcept {
    (void)std::fflush(stdout);
    std::size_t length = 0;
    while (true) {
      const int c = std::getchar();
      if (c == EOF) {
        std::clearerr(stdin);
        vTaskDelay(pdMS_TO_TICKS(20)); // the console does not block
      } else if (c == '\n' || c == '\r') {
        (void)std::printf("\n");
        return std::strcmp(line.data(), "s") != 0;
      } else if (length + 1U < line.size()) {
        line.at(length++) = static_cast<char>(c);
        (void)std::putchar(c);
        (void)std::fflush(stdout);
      }
    }
  }

  Esp32Mcp9700Core core_{Esp32Mcp9700Pins{.enable = kSupplyPin}};
  bool ready_ = false;
};

} // namespace

extern "C" void app_main(void) {
  static constexpr std::array<const char*, 6> kParts = {"MCP9700", "MCP9700A", "MCP9700B",
                                                        "MCP9701", "MCP9701A", "Custom"};
  static EspBoard board;
  const mcp9700::Config config = mcp9700::KconfigDefaults(); // the part, from menuconfig
  static BenchTest<EspBoard> bench(board, config);
  (void)std::printf("\nBENCH START driver=%s commit=%s part=%s target=%s idf=%s\n",
                    mcp9700::GetDriverVersion(), esp_app_get_description()->version,
                    kParts.at(static_cast<std::size_t>(config.variant)), CONFIG_IDF_TARGET,
                    esp_get_idf_version());
  (void)bench.Run();
}
