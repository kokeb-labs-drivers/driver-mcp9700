// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file bench_test_check.cpp
 * @brief The bench test of the ESP32 example, run on the host against the sensor model: a good
 * sensor on a good rig gives no FAIL, and each thing that can be wrong with the sensor or the rig
 * fails the requirements it should.
 *
 * This checks the bench, not the driver: a bench that passes whatever is on it proves nothing.
 */
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

#include "bench_test.hpp"
#include "mock_mcp9700.hpp"
#include "test_harness.hpp"

namespace {

/// The rig in software: the sensor model behind the wire that the operator moves.
class ModelBoard {
public:
  static constexpr uint8_t kSensorChannel = 0;
  static constexpr uint8_t kSupplyChannel = 2;
  static constexpr uint32_t kAdcFullScaleMv = 3100;
  static constexpr uint32_t kAdcErrorMv = 40;

  mcp9700_test::MockBusState chip;
  bool supply_stuck_on = false;   ///< The supply pin cannot switch the sensor off.
  bool ground_wire_open = false;  ///< The operator's ground wire makes no contact.
  int32_t reference_error_mc = 0; ///< What the reference thermometer adds.
  int32_t meter_error_mv = 0;     ///< What the multimeter adds.
  bool skip_everything = false;   ///< The operator skips each optional step.
  std::set<std::string> passed;   ///< Requirements with a PASS line.
  std::set<std::string> failed;   ///< Requirements with a FAIL line.
  std::set<std::string> skipped;  ///< Requirements with a SKIP line.
  std::string end;                ///< The last line.
  bool lines_ok = true;           ///< Every line is short plain text.

  ModelBoard() {
    chip.powered = false;
    chip.full_scale_mv = 3300;
    chip.noise_mv = 3.0;
    chip.offset_error_mv = 10.0;
    chip.conversion_us = 40;
  }

  bool AdcUp() {
    return true;
  }
  bool Convert(uint8_t channel, uint32_t& mv) {
    double pin = chip.SensorMv();
    if (channel == kSupplyChannel) {
      pin = chip.powered ? 3290.0 : 0.0;
    } else if (wiring_ == BenchWiring::Ground && !ground_wire_open) {
      pin = 0.0;
    } else if (wiring_ == BenchWiring::Supply) {
      pin = 3300.0;
    } else if (wiring_ == BenchWiring::Divider) {
      pin = divider_high_ ? 2200.0 : 0.0;
    }
    chip.time_us += chip.conversion_us;
    mv = chip.Quantise(pin + (chip.noise_mv * chip.rng.Next()));
    return true;
  }
  bool Supply(bool on) {
    chip.SetPower(on || supply_stuck_on);
    return true;
  }
  void DividerLevel(bool high) {
    divider_high_ = high;
  }
  void DelayUs(uint32_t us) {
    chip.Advance(us);
  }
  [[nodiscard]] int64_t NowUs() const {
    return chip.time_us;
  }
  std::size_t FreeHeap() {
    return 1000;
  }
  bool Wire(BenchWiring wiring) {
    if (skip_everything && wiring != BenchWiring::Sensor) {
      return false;
    }
    wiring_ = wiring;
    return true;
  }
  bool Ask(BenchQuestion question, int32_t& answer) {
    if (skip_everything) {
      return false;
    }
    if (question == BenchQuestion::MeterMilliVolts) {
      answer = static_cast<int32_t>(chip.SensorMv()) + meter_error_mv;
      return true;
    }
    if (question == BenchQuestion::RoomTemperature) {
      chip.temperature_mc = 23'000;
    } else {
      chip.temperature_mc = (question == BenchQuestion::IceBath) ? 0 : 60'000;
    }
    answer = chip.temperature_mc + reference_error_mc;
    return true;
  }
  void Print(const char* line) {
    const std::string_view text(line);
    lines_ok = lines_ok && text.size() < 199U && text.starts_with("BENCH ");
    end = line;
    if (text.substr(6, 12) != "REQ-MCP9700-") {
      return;
    }
    const std::string req(text.substr(18, 3));
    const std::string_view verdict = text.substr(22, 4);
    if (verdict == "SKIP") {
      skipped.insert(req);
    } else {
      (verdict == "PASS" ? passed : failed).insert(req);
    }
  }

private:
  BenchWiring wiring_ = BenchWiring::Sensor;
  bool divider_high_ = false;
};

void Run(ModelBoard& board, const mcp9700::Config& config = {}) {
  BenchTest<ModelBoard> bench(board, config);
  const int failures = bench.Run();
  CHECK_EQ(failures > 0, !board.failed.empty());
  CHECK(board.lines_ok);
}

bool Failed(const ModelBoard& board, const char* req) {
  return board.failed.count(req) == 1U;
}

} // namespace

TEST_CASE("Bench: a good sensor on a good rig passes every step") {
  for (std::size_t i = 0; i < 5; ++i) {
    ModelBoard board;
    board.chip.UseRow(mcp9700_test::chip::kRows[i]);
    mcp9700::Config c{};
    c.variant = static_cast<mcp9700::Variant>(i);
    Run(board, c);
    CHECK(board.failed.empty());
    const std::set<std::string> all = {
        "001", "002", "003", "004", "005", "006", "007", "008", "009", "010", "011", "012", "014",
        "015", "016", "018", "019", "020", "021", "022", "023", "024", "033", "041", "043"};
    CHECK(board.passed == all);
    // 2.2 V is a valid MCP9701 output, so the upper limit cannot be shown on that part.
    CHECK_EQ(board.skipped.count("014"), (i >= 3) ? 1U : 0U);
    CHECK(board.end.find("fail=0") != std::string::npos);
  }
}

TEST_CASE("Bench: a skipped step is a SKIP line, never a PASS") {
  ModelBoard board;
  board.skip_everything = true;
  Run(board);
  CHECK(board.failed.empty());
  for (const char* req : {"006", "012", "014", "015", "016", "021", "043"}) {
    CHECK_EQ(board.skipped.count(req), 1U);
    CHECK_EQ(board.passed.count(req), 0U);
  }
}

TEST_CASE("Bench: a sensor outside its accuracy, or the wrong part, fails the temperature steps") {
  ModelBoard off;
  off.chip.accuracy_offset_mc = 11'000;
  Run(off);
  CHECK(Failed(off, "012"));
  ModelBoard wrong; // an MCP9701 declared as an MCP9700
  wrong.chip.UseRow(mcp9700_test::chip::kRows[3]);
  Run(wrong);
  CHECK(Failed(wrong, "012"));
  ModelBoard adc;
  adc.chip.gain_error_ppm = 150'000;
  Run(adc);
  CHECK(Failed(adc, "021"));
  CHECK(Failed(adc, "012"));
}

TEST_CASE("Bench: a slow sensor fails the turn-on step") {
  ModelBoard board;
  board.chip.turn_on_us = 2600.0;
  Run(board);
  CHECK(Failed(board, "003"));
}

TEST_CASE("Bench: a supply that does not switch off fails the switch-off steps") {
  ModelBoard board;
  board.supply_stuck_on = true;
  Run(board);
  for (const char* req : {"005", "006", "007", "008", "010"}) {
    CHECK(Failed(board, req));
  }
}

TEST_CASE("Bench: a fault wire without contact fails the fault step") {
  ModelBoard board;
  board.ground_wire_open = true;
  Run(board);
  CHECK(Failed(board, "014"));
  CHECK(Failed(board, "007"));
}

TEST_CASE("Bench: no sensor at all fails at the first start") {
  ModelBoard board;
  board.chip.fault = mcp9700_test::Fault::None;
  board.chip.v0_mv = 0.0;
  board.chip.tc_mv_per_c = 0.0;
  Run(board);
  CHECK(Failed(board, "003"));
  CHECK_EQ(board.passed.count("012"), 0U);
}
