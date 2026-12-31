// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_contract.cpp
 * @brief Promises about every call at once: the order of the port calls, the silence of a stopped
 * driver, the zero value of a failed call, the log text, `noexcept` and no heap.
 */
#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>

#include "mcp9700.hpp"
#include "test_harness.hpp"
#include "test_util.hpp"

using mcp9700::Error;
using mcp9700_test::Fault;
using mcp9700_test::FullPort;
using mcp9700_test::HeapCalls;
using mcp9700_test::ScriptPort;

namespace {

/// Records every port call as one letter: U ADC bring-up, P pin ACTIVE, p pin INACTIVE, D delay,
/// C conversion, L log.
class EventPort : public mcp9700::AdcInterface<EventPort> {
public:
  bool up_ok = true;
  bool pin_ok = true;

  bool EnsureInitialized() noexcept {
    record('U');
    return up_ok;
  }
  bool ReadVoltageMv(uint8_t channel, uint32_t& mv) noexcept {
    (void)channel;
    record('C');
    mv = 750;
    return true;
  }
  void DelayUs(uint32_t us) noexcept {
    (void)us;
    record('D');
  }
  bool GpioSet(mcp9700::CtrlPin pin, mcp9700::GpioSignal signal) noexcept {
    (void)pin;
    record((signal == mcp9700::GpioSignal::ACTIVE) ? 'P' : 'p');
    return pin_ok;
  }
  void Log(mcp9700::LogLevel level, const char* message) noexcept {
    (void)level;
    (void)message;
    record('L');
  }

  /// The calls since the last `Take()`, in order.
  std::string_view Take() noexcept {
    const std::string_view events{events_.data() + taken_, count_ - taken_};
    taken_ = count_;
    return events;
  }

private:
  void record(char event) noexcept {
    if (count_ < events_.size()) {
      events_.at(count_++) = event;
    }
  }
  std::array<char, 256> events_{};
  std::size_t count_ = 0;
  std::size_t taken_ = 0;
};

/// Two samples after one dummy conversion, 10 us apart: a short, distinctive call sequence.
mcp9700::Config ShortConfig() {
  mcp9700::Config c{};
  c.discard_conversions = 1;
  c.samples = 2;
  c.sample_interval_us = 10;
  return c;
}

/// Every call that needs a started driver returns `expected`, with a zero value.
template <typename Port>
void CheckReadsFail(mcp9700::MCP9700<Port>& sensor, Error expected) {
  const auto reading = sensor.ReadMeasurement();
  CHECK_EQ(reading.error, expected);
  CHECK_EQ(reading.value.temperature_mc, 0);
  CHECK_EQ(reading.value.output_mv, 0U);
  CHECK_EQ(reading.value.spread_mv, 0U);
  const auto temperature = sensor.ReadTemperatureMilliC();
  CHECK_EQ(temperature.error, expected);
  CHECK_EQ(temperature.value, 0);
  const auto output = sensor.ReadOutputMv();
  CHECK_EQ(output.error, expected);
  CHECK_EQ(output.value, 0U);
}

/// The text of the last log line of a start-up with `fault` on the line at `temperature_mc`.
const char* StartupLog(Fault fault, int32_t temperature_mc) {
  FullPort port;
  port.state.fault = fault;
  port.state.temperature_mc = temperature_mc;
  mcp9700::MCP9700<FullPort> sensor(port);
  CHECK_EQ(sensor.EnsureInitialized().error, Error::NoDevice);
  CHECK_EQ(port.log_lines, 1);
  return port.last_log;
}

} // namespace

// Verifies: REQ-MCP9700-003, REQ-MCP9700-004, REQ-MCP9700-008@2, REQ-MCP9700-011@2
TEST_CASE("The port calls of a start are in order, a second start makes none, a stop only "
          "switches off") {
  EventPort port;
  mcp9700::MCP9700<EventPort> sensor(port, ShortConfig());
  CHECK(port.Take().empty());
  REQUIRE(sensor.EnsureInitialized().ok());
  CHECK(port.Take() == "UPDCDCDC"); // ADC, supply, settle wait, then the three conversions
  CHECK(sensor.EnsureInitialized().ok());
  CHECK(port.Take().empty());
  CHECK(sensor.ReadMeasurement().ok());
  CHECK(port.Take() == "CDCDC");
  CHECK(sensor.Sleep().ok());
  CHECK(port.Take() == "p");
  CHECK(sensor.EnsureInitialized().ok());
  CHECK(port.Take() == "UPDCDCDC");
  CHECK(sensor.Deinitialize().ok());
  CHECK(port.Take() == "p");
}

// Verifies: REQ-MCP9700-002, REQ-MCP9700-006, REQ-MCP9700-018@2
TEST_CASE("A start that fails stops at the failed step, then switches the sensor off") {
  mcp9700::Config bad = ShortConfig();
  bad.samples = 0;
  EventPort idle;
  mcp9700::MCP9700<EventPort> invalid(idle, bad);
  CHECK_EQ(invalid.EnsureInitialized().error, Error::InvalidArgument);
  CHECK(idle.Take().empty()); // not even a log line or a wait

  EventPort port;
  mcp9700::MCP9700<EventPort> sensor(port, ShortConfig());
  port.up_ok = false;
  CHECK_EQ(sensor.EnsureInitialized().error, Error::Bus);
  CHECK(port.Take() == "UL"); // never powered, so nothing to switch off
  port.up_ok = true;
  port.pin_ok = false;
  CHECK_EQ(sensor.EnsureInitialized().error, Error::Bus);
  CHECK(port.Take() == "UPpL");
  port.pin_ok = true;
  CHECK(sensor.EnsureInitialized().ok());
  CHECK(port.Take() == "UPDCDCDC");
}

// Verifies: REQ-MCP9700-005, REQ-MCP9700-019
TEST_CASE("Before a start and after each kind of stop, every call is NotInitialized with no port "
          "call") {
  EventPort port;
  mcp9700::MCP9700<EventPort> sensor(port, ShortConfig());
  for (int stop = 0; stop < 3; ++stop) { // 0 never started, 1 Deinitialize(), 2 Sleep()
    if (stop > 0) {
      REQUIRE(sensor.EnsureInitialized().ok());
      REQUIRE(((stop == 1) ? sensor.Deinitialize() : sensor.Sleep()).ok());
      (void)port.Take();
    }
    CheckReadsFail(sensor, Error::NotInitialized);
    const auto raw = sensor.ReadRawPortMv();
    CHECK_EQ(raw.error, Error::NotInitialized);
    CHECK_EQ(raw.value, 0U);
    CHECK_EQ(sensor.Sleep().error, Error::NotInitialized);
    CHECK(!sensor.IsInitialized());
    CHECK(port.Take().empty());
  }
}

// Verifies: REQ-MCP9700-018@2, REQ-MCP9700-019
TEST_CASE("Every reading error comes with a zero value, from every call") {
  ScriptPort port;
  mcp9700::Config c = ShortConfig();
  c.discard_conversions = 0;
  mcp9700::MCP9700<ScriptPort> sensor(port, c);
  REQUIRE(sensor.EnsureInitialized().ok());
  struct Case {
    uint32_t first;
    uint32_t second;
    Error expected;
  };
  const Case cases[] = {{0, 0, Error::OutputLow},
                        {2500, 2500, Error::OutputHigh},
                        {3300, 3300, Error::Saturated},
                        {600, 900, Error::Unstable}};
  for (const Case& k : cases) {
    // The script holds one pair per call of CheckReadsFail().
    for (std::size_t i = 0; i < 6; i += 2) {
      port.values[i] = k.first;
      port.values[i + 1] = k.second;
    }
    port.count = 6;
    port.next = 0;
    CheckReadsFail(sensor, k.expected);
  }
  port.Set(750);
  port.fail_at = port.conversions;
  CHECK_EQ(sensor.ReadMeasurement().error, Error::Bus);
  port.fail_at = port.conversions;
  const auto temperature = sensor.ReadTemperatureMilliC();
  CHECK_EQ(temperature.error, Error::Bus);
  CHECK_EQ(temperature.value, 0);
  port.fail_at = port.conversions + 1; // the second conversion, after a good one
  const auto output = sensor.ReadOutputMv();
  CHECK_EQ(output.error, Error::Bus);
  CHECK_EQ(output.value, 0U);
  port.fail_at = port.conversions;
  const auto raw = sensor.ReadRawPortMv();
  CHECK_EQ(raw.error, Error::Bus);
  CHECK_EQ(raw.value, 0U);
  port.fail_at = -1;
  REQUIRE(sensor.ReadRawPortMv().ok()); // 750 mV: an earlier value the failure must not repeat
  port.fail_at = port.conversions;
  const auto stale = sensor.ReadRawPortMv();
  CHECK_EQ(stale.error, Error::Bus);
  CHECK_EQ(stale.value, 0U);
  mcp9700::Config bad{};
  bad.samples = 0;
  const mcp9700::MCP9700<ScriptPort> invalid(port, bad);
  CHECK_EQ(invalid.GetSpec().error, Error::InvalidArgument);
  CHECK_EQ(invalid.GetSpec().value.tc_uv_per_c, 0U);
}

// Verifies: REQ-MCP9700-043
TEST_CASE("The log line of a NoDevice start names the check that failed") {
  const auto says = [](const char* line, std::string_view words) {
    return line != nullptr && std::string_view(line).find(words) != std::string_view::npos;
  };
  CHECK(says(StartupLog(Fault::StuckLow, 25'000), "too low"));
  CHECK(says(StartupLog(Fault::None, 200'000), "too high"));
  CHECK(says(StartupLog(Fault::FloatHigh, 25'000), "full scale"));
  CHECK(says(StartupLog(Fault::FloatingDrift, 25'000), "unstable"));
}

// Verifies: REQ-MCP9700-034
TEST_CASE("Each of the seven log lines is plain text of its own, never a format string") {
  std::array<const char*, 7> lines{};
  lines[0] = StartupLog(Fault::StuckLow, 25'000);
  lines[1] = StartupLog(Fault::None, 200'000); // too high
  lines[2] = StartupLog(Fault::FloatHigh, 25'000);
  lines[3] = StartupLog(Fault::FloatingDrift, 25'000);

  FullPort no_adc;
  no_adc.state.bus_up_ok = false;
  mcp9700::MCP9700<FullPort> without_adc(no_adc);
  CHECK_EQ(without_adc.EnsureInitialized().error, Error::Bus);
  lines[4] = no_adc.last_log;

  FullPort stuck_pin;
  stuck_pin.gpio_fail_at = 1; // the switch-off
  mcp9700::MCP9700<FullPort> stuck(stuck_pin);
  REQUIRE(stuck.EnsureInitialized().ok());
  CHECK_EQ(stuck.Deinitialize().error, Error::Bus);
  lines[5] = stuck_pin.last_log;

  FullPort custom_port;
  custom_port.state.UseSynthetic(mcp9700_test::chip::kSynthetics[1]);
  mcp9700::MCP9700<FullPort> custom(custom_port, mcp9700_test::ValidCustom());
  REQUIRE(custom.EnsureInitialized().ok());
  lines[6] = custom_port.last_log;

  for (std::size_t i = 0; i < lines.size(); ++i) {
    CHECK(mcp9700_test::IsPlainText(lines.at(i)));
    REQUIRE(lines.at(i) != nullptr);
    for (std::size_t j = 0; j < i; ++j) {
      CHECK(std::string_view(lines.at(i)) != lines.at(j));
    }
  }
  CHECK(!mcp9700_test::IsPlainText("")); // the check itself can fail
  CHECK(!mcp9700_test::IsPlainText("100 %"));
  CHECK(!mcp9700_test::IsPlainText("two\nlines"));
}

// Verifies: REQ-MCP9700-001, REQ-MCP9700-033
TEST_CASE("The constructor and every member function are noexcept") {
  using Sensor = mcp9700::MCP9700<FullPort>;
  CHECK((std::is_nothrow_constructible_v<Sensor, FullPort&, const mcp9700::Config&>));
  CHECK((std::is_nothrow_constructible_v<Sensor, FullPort&>));
  CHECK(noexcept(std::declval<Sensor&>().EnsureInitialized()));
  CHECK(noexcept(std::declval<Sensor&>().Deinitialize()));
  CHECK(noexcept(std::declval<Sensor&>().Sleep()));
  CHECK(noexcept(std::declval<Sensor&>().ReadMeasurement()));
  CHECK(noexcept(std::declval<Sensor&>().ReadTemperatureMilliC()));
  CHECK(noexcept(std::declval<Sensor&>().ReadOutputMv()));
  CHECK(noexcept(std::declval<Sensor&>().ReadRawPortMv()));
  CHECK(noexcept(std::declval<const Sensor&>().IsInitialized()));
  CHECK(noexcept(std::declval<const Sensor&>().GetLastRawPortMv()));
  CHECK(noexcept(std::declval<const Sensor&>().ResolutionMilliC()));
  CHECK(noexcept(std::declval<const Sensor&>().GetConfig()));
  CHECK(noexcept(std::declval<const Sensor&>().GetSpec()));
}

// Verifies: REQ-MCP9700-033
TEST_CASE("A whole life of the driver, errors included, makes no heap allocation") {
  const std::size_t before = HeapCalls();
  ::operator delete(::operator new(1)); // the counter works
  REQUIRE(HeapCalls() == before + 1U);
  FullPort port;
  mcp9700::MCP9700<FullPort> sensor(port, ShortConfig());
  CHECK(sensor.EnsureInitialized().ok());
  CHECK(sensor.ReadMeasurement().ok());
  CHECK(sensor.ReadRawPortMv().ok());
  CHECK(sensor.GetSpec().ok());
  CHECK(sensor.ResolutionMilliC() > 0U);
  port.state.fault = Fault::StuckLow;
  CHECK_EQ(sensor.ReadMeasurement().error, Error::OutputLow);
  CHECK(sensor.Sleep().ok());
  CHECK_EQ(sensor.EnsureInitialized().error, Error::NoDevice);
  CHECK(sensor.Deinitialize().ok());
  CHECK_EQ(HeapCalls(), before + 1U);
}
