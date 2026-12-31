// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file bench_test.hpp
 * @brief The bench test of docs/bench-rig.md: it runs the driver on a real sensor and prints one
 * line per requirement that the rig can show.
 *
 * No ESP-IDF in here: everything it needs of the board is a `Board` (below), so
 * tests/bench_test_check.cpp runs the same steps on the host against the sensor model and proves
 * that a good sensor passes and a bad one fails.
 *
 * Output, one line per result:
 *
 *     BENCH <requirement> <PASS|FAIL|SKIP> <hw|mcu> <what was measured and the limit>
 *
 * `hw` is decided by a voltage, a time or a temperature of the rig. `mcu` is the driver's logic run
 * on the target, seen through its port calls; a failing port call is simulated there.
 *
 * `Board` has: `bool AdcUp()`, `bool Convert(uint8_t channel, uint32_t& mv)`, `bool Supply(bool
 * on)`, `void DividerLevel(bool high)`, `void DelayUs(uint32_t us)`, `int64_t NowUs()`,
 * `std::size_t FreeHeap()`, `void Print(const char* line)`, `bool Wire(BenchWiring wiring)` and
 * `bool Ask(BenchQuestion question, int32_t& answer)` (both false when the operator skips the
 * step), and the constants `kSensorChannel`, `kSupplyChannel`, `kAdcFullScaleMv` and `kAdcErrorMv`.
 */
#ifndef MCP9700_BENCH_TEST_HPP
#define MCP9700_BENCH_TEST_HPP

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "mcp9700.hpp"

/// What the ADC pin is wired to. The operator moves one wire.
enum class BenchWiring : uint8_t { Sensor, Ground, Supply, Divider };

/// What the operator measures and types in: degrees C, or millivolts for the meter.
enum class BenchQuestion : uint8_t { RoomTemperature, MeterMilliVolts, IceBath, WarmWater };

/// What the ports recorded since `Clear()`, and the port failures to simulate.
struct BenchRecord {
  static constexpr std::size_t kMax = 68; ///< The most conversions one reading makes (4 + 64).
  std::array<uint32_t, kMax> mv{};
  int conversions = 0;
  int calls = 0; ///< Every port call except `Log()`.
  int64_t powered_us = -1;
  int64_t first_us = -1;
  int64_t last_us = -1;
  int64_t shortest_gap_us = INT64_MAX;
  const char* last_error = "";
  // Simulated failures; `Clear()` keeps them.
  int fail_conversion = -1;     ///< Fail the conversion with this index.
  bool fail_supply = false;     ///< The supply write reports a failure and changes nothing.
  bool withhold_supply = false; ///< The supply write reports success, but the sensor stays off.
  bool toggle_divider = false;  ///< Change the divider's level at every wait.

  void Clear() noexcept {
    const BenchRecord keep = *this;
    *this = BenchRecord{};
    fail_conversion = keep.fail_conversion;
    fail_supply = keep.fail_supply;
    withhold_supply = keep.withhold_supply;
    toggle_divider = keep.toggle_divider;
  }
};

/// The driver's port on the board, recording every call.
template <typename Self, typename Board>
class BenchPortBase : public mcp9700::AdcInterface<Self> {
public:
  BenchPortBase(Board& board, BenchRecord& record) noexcept : board_(board), record_(record) {}

  bool EnsureInitialized() noexcept {
    record_.calls++;
    return board_.AdcUp();
  }
  bool ReadVoltageMv(uint8_t channel, uint32_t& mv) noexcept {
    const int64_t now = board_.NowUs();
    if (record_.last_us >= 0 && (now - record_.last_us) < record_.shortest_gap_us) {
      record_.shortest_gap_us = now - record_.last_us;
    }
    record_.first_us = (record_.first_us < 0) ? now : record_.first_us;
    record_.last_us = now;
    record_.calls++;
    const int index = record_.conversions++;
    if (index == record_.fail_conversion || !board_.Convert(channel, mv)) {
      return false;
    }
    if (static_cast<std::size_t>(index) < BenchRecord::kMax) {
      record_.mv.at(static_cast<std::size_t>(index)) = mv;
    }
    return true;
  }
  void DelayUs(uint32_t us) noexcept {
    record_.calls++;
    if (record_.toggle_divider) {
      level_ = !level_;
      board_.DividerLevel(level_);
    }
    board_.DelayUs(us);
  }
  void Log(mcp9700::LogLevel level, const char* message) noexcept {
    if (level == mcp9700::LogLevel::Error) {
      record_.last_error = message;
    }
  }

protected:
  Board& board_;        // NOLINT(*-non-private-member-variables-in-classes)
  BenchRecord& record_; // NOLINT(*-non-private-member-variables-in-classes)

private:
  bool level_ = false;
};

/// A sensor on the supply: no `GpioSet()`.
template <typename Board>
class BenchFixedPort : public BenchPortBase<BenchFixedPort<Board>, Board> {
public:
  using BenchPortBase<BenchFixedPort<Board>, Board>::BenchPortBase;
};

/// A sensor powered from a pin, as the rig is wired.
template <typename Board>
class BenchSwitchedPort : public BenchPortBase<BenchSwitchedPort<Board>, Board> {
public:
  using BenchPortBase<BenchSwitchedPort<Board>, Board>::BenchPortBase;

  bool GpioSet(mcp9700::CtrlPin pin, mcp9700::GpioSignal signal) noexcept {
    BenchRecord& r = this->record_;
    r.calls++;
    if (r.fail_supply || pin != mcp9700::CtrlPin::Enable) {
      return false;
    }
    const bool on = signal == mcp9700::GpioSignal::ACTIVE;
    r.powered_us = on ? this->board_.NowUs() : r.powered_us;
    return (on && r.withhold_supply) || this->board_.Supply(on);
  }
};

/// The steps. `Run()` returns the number of FAIL lines.
template <typename Board>
class BenchTest {
  using Config = mcp9700::Config;
  using Error = mcp9700::Error;
  using Port = BenchSwitchedPort<Board>;
  using Sensor = mcp9700::MCP9700<Port>;

public:
  /// `config` names the part on the rig; the ADC fields and the margin are set here.
  BenchTest(Board& board, const Config& config) noexcept : board_(board), config_(config) {
    config_.channel = Board::kSensorChannel;
    config_.adc_full_scale_mv = Board::kAdcFullScaleMv;
    config_.adc_resolution_bits = 12;
    // The window's floor must lie above the ADC's error, or a grounded pin can read as very cold:
    // 80 mV (MCP9700) or 166 mV (MCP9701) instead of 20 mV or 49 mV.
    config_.range_margin_mc = 2000;
  }

  int Run() noexcept {
    const auto spec = mcp9700::ResolveSpec(config_);
    if (!spec || !board_.AdcUp() || !board_.Supply(false)) {
      board_.Print("BENCH ABORT the configuration is invalid or the board did not start");
      return ++failed_;
    }
    spec_ = spec.value;
    if (board_.Wire(BenchWiring::Sensor)) {
      board_.DelayUs(kSupplyFallUs);
      StopsAndStarts();
      Readings();
      SimulatedFailures();
      Unpowered();
      Temperatures();
      FaultsOnPin();
    } else {
      Skip({"003", "005", "006", "007", "008", "012", "014", "015", "016", "021", "043"},
           "no sensor wired");
    }
    (void)board_.Supply(false);
    Line("BENCH END pass=%d fail=%d skip=%d", passed_, failed_, skipped_);
    return failed_;
  }

private:
  static constexpr uint32_t kSupplyFallUs = 100'000; ///< The supply node is low long before this.
  static constexpr uint32_t kSupplyOffMv = 200;      ///< Below this the sensor is off.
  static constexpr int32_t kReferenceErrorMc = 500;  ///< The reference thermometer's error.
  static constexpr int32_t kMeterErrorMv = 10;       ///< The multimeter's error.

  template <typename... Args>
  void Line(const char* format, Args... args) noexcept {
    std::array<char, 200> text{};
    (void)std::snprintf(text.data(), text.size(), format, args...);
    board_.Print(text.data());
  }

  /// One result line: `kind` is hw or mcu.
  template <typename... Args>
  void Result(const char* req, bool pass, const char* kind, const char* format,
              Args... args) noexcept {
    std::array<char, 140> detail{};
    (void)std::snprintf(detail.data(), detail.size(), format, args...);
    (pass ? passed_ : failed_)++;
    Line("BENCH REQ-MCP9700-%s %s %s %s", req, pass ? "PASS" : "FAIL", kind, detail.data());
  }

  template <std::size_t N>
  void Skip(const char* const (&reqs)[N], const char* why) noexcept {
    for (const char* req : reqs) {
      skipped_++;
      Line("BENCH REQ-MCP9700-%s SKIP hw %s: skipped by the operator", req, why);
    }
  }

  /// A voltage of the rig, read past the driver (mean of 16, after one dummy conversion).
  uint32_t PinMv(uint8_t channel) noexcept {
    uint32_t sum = 0;
    uint32_t mv = 0;
    (void)board_.Convert(channel, mv);
    for (int i = 0; i < 16; ++i) {
      sum += board_.Convert(channel, mv) ? mv : 0U;
    }
    return (sum + 8U) / 16U;
  }
  uint32_t SupplyMv() noexcept {
    return PinMv(Board::kSupplyChannel);
  }

  static long Int(int64_t v) noexcept {
    return static_cast<long>(v);
  }
  static unsigned long Uint(uint64_t v) noexcept {
    return static_cast<unsigned long>(v);
  }

  /// Every call that needs the sensor says NotInitialized.
  static bool AllNotInitialized(Sensor& sensor) noexcept {
    return sensor.ReadMeasurement().error == Error::NotInitialized &&
           sensor.ReadTemperatureMilliC().error == Error::NotInitialized &&
           sensor.ReadOutputMv().error == Error::NotInitialized &&
           sensor.ReadRawPortMv().error == Error::NotInitialized &&
           sensor.Sleep().error == Error::NotInitialized;
  }

  // --- 1. Start and stop
  // --------------------------------------------------------------------------
  void StopsAndStarts() noexcept {
    record_ = BenchRecord{};
    Port port(board_, record_);
    Sensor sensor(port, config_);
    Result("001", record_.calls == 0, "mcu", "constructor: %d port calls (0)", record_.calls);
    const bool silent = AllNotInitialized(sensor) && record_.calls == 0;
    const uint32_t before = SupplyMv();
    Result("005", silent && before < kSupplyOffMv, "hw",
           "before the start: NotInitialized, supply node %lu mV (< %lu)", Uint(before),
           Uint(kSupplyOffMv));

    Config bad = config_;
    bad.samples = 0;
    Sensor invalid(port, bad);
    const Error refused = invalid.EnsureInitialized().error;
    Result("002", refused == Error::InvalidArgument && record_.calls == 0, "mcu",
           "invalid configuration: %s, %d port calls (0)", mcp9700::ToString(refused),
           record_.calls);

    // The start itself, on a sensor that was off.
    record_.Clear();
    const Error started = sensor.EnsureInitialized().error;
    const int64_t waited = record_.first_us - record_.powered_us;
    const uint32_t on = SupplyMv();
    const uint32_t readable = Board::kAdcFullScaleMv - Board::kAdcErrorMv;
    const uint32_t supply = (spec_.vdd_min_mv < readable) ? spec_.vdd_min_mv : readable;
    const uint32_t least = supply - Board::kAdcErrorMv;
    Result("003", started == Error::Ok && on >= least && waited >= config_.power_on_settle_us, "hw",
           "start: %s, supply node %lu mV (>= %lu), first conversion %ld us after power (>= %lu)",
           mcp9700::ToString(started), Uint(on), Uint(least), Int(waited),
           Uint(config_.power_on_settle_us));

    record_.Clear();
    const Error again = sensor.EnsureInitialized().error;
    Result("004", again == Error::Ok && record_.calls == 0, "mcu",
           "second start: %s, %d port calls (0)", mcp9700::ToString(again), record_.calls);

    const Error slept = sensor.Sleep().error;
    board_.DelayUs(kSupplyFallUs);
    const uint32_t off = SupplyMv();
    Result("008", slept == Error::Ok && off < kSupplyOffMv, "hw",
           "Sleep: %s, supply node %lu mV (< %lu)", mcp9700::ToString(slept), Uint(off),
           Uint(kSupplyOffMv));
    record_.Clear();
    const bool quiet = AllNotInitialized(sensor) && record_.calls == 0;
    const uint32_t still = SupplyMv();
    Result("005", quiet && still < kSupplyOffMv, "hw",
           "after Sleep: NotInitialized, supply node %lu mV (< %lu)", Uint(still),
           Uint(kSupplyOffMv));
    TurnOnTime();

    const bool restarted = sensor.EnsureInitialized().ok();
    const Error stopped = sensor.Deinitialize().error;
    board_.DelayUs(kSupplyFallUs);
    const uint32_t down = SupplyMv();
    Result("008", restarted && stopped == Error::Ok && down < kSupplyOffMv, "hw",
           "Deinitialize: %s, supply node %lu mV (< %lu)", mcp9700::ToString(stopped), Uint(down),
           Uint(kSupplyOffMv));
  }

  /// The time from power-on until VOUT stays within 20 mV of its final value.
  void TurnOnTime() noexcept {
    static constexpr std::size_t kPoints = 200;
    static std::array<uint32_t, kPoints> mv{};
    static std::array<int64_t, kPoints> at{};
    uint32_t dummy = 0;
    (void)board_.Convert(Board::kSensorChannel, dummy); // select the channel first
    const int64_t start = board_.NowUs();
    (void)board_.Supply(true);
    for (std::size_t i = 0; i < kPoints; ++i) {
      at.at(i) = board_.NowUs() - start;
      (void)board_.Convert(Board::kSensorChannel, mv.at(i));
      board_.DelayUs(50);
    }
    board_.DelayUs(kSupplyFallUs);
    const auto end = static_cast<int64_t>(PinMv(Board::kSensorChannel));
    int64_t settled = 0;
    for (std::size_t i = 0; i < kPoints; ++i) {
      if (std::llabs(static_cast<int64_t>(mv.at(i)) - end) > 20) {
        settled = (i + 1U < kPoints) ? at.at(i + 1U) : INT32_MAX;
      }
    }
    (void)board_.Supply(false);
    board_.DelayUs(kSupplyFallUs);
    Result("003", settled <= config_.power_on_settle_us, "hw",
           "turn-on: VOUT within 20 mV of %ld mV after %ld us (<= %lu; datasheet 800 typical)",
           Int(end), Int(settled), Uint(config_.power_on_settle_us));
  }

  // --- 2. A reading
  // -------------------------------------------------------------------------------
  void Readings() noexcept {
    record_ = BenchRecord{};
    Port port(board_, record_);
    Sensor sensor(port, config_);
    if (!Started(sensor)) {
      return;
    }
    const std::size_t heap = board_.FreeHeap();
    record_.Clear();
    const auto m = sensor.ReadMeasurement();
    const std::size_t heap_after = board_.FreeHeap();
    const int total = config_.discard_conversions + config_.samples;
    Result("011",
           m.ok() && record_.conversions == total &&
               record_.shortest_gap_us >= config_.sample_interval_us,
           "mcu", "one reading: %d conversions (%d), at least %ld us apart (>= %lu)",
           record_.conversions, total, Int(record_.shortest_gap_us),
           Uint(config_.sample_interval_us));

    // The same reading worked out again in floating point, from the recorded conversions.
    double sum = 0.0;
    uint32_t low = UINT32_MAX;
    uint32_t high = 0;
    for (int i = config_.discard_conversions; i < total; ++i) {
      const uint32_t v = record_.mv.at(static_cast<std::size_t>(i));
      sum += v;
      low = (v < low) ? v : low;
      high = (v > high) ? v : high;
    }
    const double mean = sum / config_.samples;
    const double mc = (mean - spec_.v0_mv) * 1e6 / spec_.tc_uv_per_c + config_.offset_cal_mc;
    Result("041",
           m.ok() && std::fabs(m.value.temperature_mc - mc) <= 1.0 &&
               std::fabs(m.value.output_mv - mean) <= 0.5 && m.value.spread_mv == (high - low),
           "mcu", "%ld mC, %lu mV, spread %lu mV; from the conversions %.1f mC, %.2f mV, %lu mV",
           Int(m.value.temperature_mc), Uint(m.value.output_mv), Uint(m.value.spread_mv), mc, mean,
           Uint(high - low));

    Config shifted = config_;
    shifted.offset_cal_mc = (config_.offset_cal_mc > 0) ? -5000 : 5000;
    Sensor calibrated(port, shifted);
    record_.Clear();
    const bool up = calibrated.EnsureInitialized().ok();
    const auto t = calibrated.ReadTemperatureMilliC();
    const long moved = Int(t.value - m.value.temperature_mc);
    const long expected = Int(shifted.offset_cal_mc - config_.offset_cal_mc);
    Result("022", up && t.ok() && std::labs(moved - expected) <= 1000, "mcu",
           "offset_cal_mc changed by %ld: the reading moved by %ld mC (within 1000)", expected,
           moved);

    record_.Clear();
    const auto raw = sensor.ReadRawPortMv();
    Result("023", raw.ok() && record_.conversions == 1 && raw.value == record_.mv.at(0), "mcu",
           "ReadRawPortMv: %lu mV from %d conversion (1)", Uint(raw.value), record_.conversions);
    const uint32_t last = sensor.GetLastRawPortMv();
    const bool followed = last == raw.value;
    const bool stopped = sensor.Deinitialize().ok();
    Result("024", followed && stopped && sensor.GetLastRawPortMv() == 0U, "mcu",
           "GetLastRawPortMv: %lu mV, after a stop %lu (0)", Uint(last),
           Uint(sensor.GetLastRawPortMv()));
    Result("033", heap_after == heap, "mcu", "free heap %lu bytes before a reading, %lu after",
           Uint(heap), Uint(heap_after));
  }

  // --- 3. Port failures, simulated
  // ----------------------------------------------------------------
  void SimulatedFailures() noexcept {
    record_ = BenchRecord{};
    Port port(board_, record_);
    Sensor sensor(port, config_);
    if (!Started(sensor)) {
      return;
    }
    record_.fail_conversion = 3;
    record_.Clear();
    const auto failed = sensor.ReadMeasurement();
    const int made = record_.conversions;
    record_.fail_conversion = -1;
    Result("018", failed.error == Error::Bus && made == 4, "mcu",
           "conversion 4 fails: %s after %d conversions (4)", mcp9700::ToString(failed.error),
           made);
    Result("019", !failed.ok() && failed.value.temperature_mc == 0 && failed.value.output_mv == 0U,
           "mcu", "its value: %ld mC, %lu mV (0, 0)", Int(failed.value.temperature_mc),
           Uint(failed.value.output_mv));
    const Error next = sensor.ReadMeasurement().error;
    Result("020", sensor.IsInitialized() && next == Error::Ok, "mcu", "the next reading: %s",
           mcp9700::ToString(next));

    record_.fail_supply = true;
    const Error stuck = sensor.Sleep().error;
    const uint32_t on = SupplyMv();
    record_.fail_supply = false;
    const bool retried = sensor.EnsureInitialized().ok() && sensor.Sleep().ok();
    board_.DelayUs(kSupplyFallUs);
    const uint32_t off = SupplyMv();
    Result("010", stuck == Error::Bus && on >= kSupplyOffMv && retried && off < kSupplyOffMv, "mcu",
           "the switch-off fails: %s, node %lu mV; start and Sleep again: node %lu mV (< %lu)",
           mcp9700::ToString(stuck), Uint(on), Uint(off), Uint(kSupplyOffMv));

    BenchFixedPort<Board> fixed(board_, record_);
    mcp9700::MCP9700<BenchFixedPort<Board>> unswitched(fixed, config_);
    (void)board_.Supply(true);
    const bool up = unswitched.EnsureInitialized().ok();
    const Error sleep = unswitched.Sleep().error;
    Result("009", up && sleep == Error::Unsupported && unswitched.ReadMeasurement().ok(), "mcu",
           "Sleep without GpioSet: %s, and the driver still reads", mcp9700::ToString(sleep));
    (void)board_.Supply(false);
    board_.DelayUs(kSupplyFallUs);
  }

  // --- 4. A sensor without power
  // ------------------------------------------------------------------
  /// The datasheet does not say what VOUT does without a supply; this shows that it is refused.
  void Unpowered() noexcept {
    record_ = BenchRecord{};
    record_.withhold_supply = true;
    Port port(board_, record_);
    Sensor sensor(port, config_);
    const Error error = sensor.EnsureInitialized().error;
    Result("007", error == Error::NoDevice, "hw",
           "sensor without power: %s, VOUT %lu mV, supply node %lu mV", mcp9700::ToString(error),
           Uint(PinMv(Board::kSensorChannel)), Uint(SupplyMv()));
  }

  // --- 5. Known temperatures
  // ----------------------------------------------------------------------
  void Temperatures() noexcept {
    record_ = BenchRecord{};
    Port port(board_, record_);
    Config c = config_;
    c.offset_cal_mc = 0; // the part's own error is what is judged
    Sensor sensor(port, c);
    if (!Started(sensor)) {
      return;
    }
    int32_t meter = 0;
    if (board_.Ask(BenchQuestion::MeterMilliVolts, meter)) {
      const auto v = sensor.ReadOutputMv();
      const long error = Int(static_cast<int64_t>(v.value) - meter);
      const long limit = Int(Board::kAdcErrorMv + kMeterErrorMv);
      Result("021", v.ok() && std::labs(error) <= limit, "hw",
             "ReadOutputMv %lu mV, meter %ld mV: %ld (within %ld: ADC %lu, meter %ld)",
             Uint(v.value), Int(meter), error, limit, Uint(Board::kAdcErrorMv), Int(kMeterErrorMv));
    } else {
      Skip({"021"}, "meter at VOUT");
    }
    Temperature(sensor, BenchQuestion::RoomTemperature, "room");
    Temperature(sensor, BenchQuestion::IceBath, "ice bath");
    Temperature(sensor, BenchQuestion::WarmWater, "warm water");
    (void)sensor.Sleep();
  }

  void Temperature(Sensor& sensor, BenchQuestion question, const char* where) noexcept {
    int32_t reference = 0;
    if (!board_.Ask(question, reference)) {
      Skip({"012"}, where);
      return;
    }
    const auto t = sensor.ReadTemperatureMilliC();
    const auto band = mcp9700::AccuracyLimitsFor(spec_, config_.range, reference);
    const int32_t rig = static_cast<int32_t>(Board::kAdcErrorMv * 1'000'000U / spec_.tc_uv_per_c) +
                        kReferenceErrorMc;
    const int32_t error = t.value - reference;
    Result(
        "012",
        t.ok() && band.ok() && error >= band.value.min_mc - rig && error <= band.value.max_mc + rig,
        "hw", "%s: %ld mC, reference %ld mC: %ld (part %ld to %ld, rig +-%ld)", where, Int(t.value),
        Int(reference), Int(error), Int(band.value.min_mc), Int(band.value.max_mc), Int(rig));
  }

  // --- 6. Faults on the ADC pin
  // -------------------------------------------------------------------
  void FaultsOnPin() noexcept {
    record_ = BenchRecord{};
    Port port(board_, record_);
    Sensor running(port,
                   config_); // started on the good sensor; it stays started through the faults
    if (!Started(running)) {
      return;
    }
    if (board_.Wire(BenchWiring::Ground)) {
      Fault(running, "grounded pin", Error::OutputLow, "014", "too low");
    } else {
      Skip({"006", "007", "014", "043"}, "grounded pin");
    }
    if (board_.Wire(BenchWiring::Supply)) {
      Fault(running, "pin at 3.3 V", Error::Saturated, "015", "full scale");
    } else {
      Skip({"006", "007", "015", "043"}, "pin at 3.3 V");
    }
    if (!board_.Wire(BenchWiring::Divider)) {
      Skip({"006", "007", "014", "016", "043"}, "pin at the divider");
      return;
    }
    board_.DividerLevel(true);
    board_.DelayUs(kSupplyFallUs);
    const bool high = config_.range == mcp9700::TemperatureClass::High;
    const int32_t top_mc = high ? spec_.max_high_mc : spec_.max_ext_mc;
    const int32_t limit_mc = top_mc + config_.range_margin_mc;
    const uint32_t limit_mv = mcp9700::MilliCToOutputMv(spec_, limit_mc);
    if (PinMv(Board::kSensorChannel) > limit_mv + Board::kAdcErrorMv) {
      Fault(running, "divider, steady", Error::OutputHigh, "014", "too high");
    } else {
      skipped_++;
      Line("BENCH REQ-MCP9700-014 SKIP hw divider, steady: below this part's upper limit, %lu mV",
           Uint(limit_mv));
    }
    record_.toggle_divider = true;
    Fault(running, "divider, toggling", Error::Unstable, "016", "unstable");
    record_.toggle_divider = false;
    board_.DividerLevel(false);
  }

  /// A running driver returns `expected` with a zero value; a start returns `NoDevice`, switches
  /// the sensor off and logs the reason.
  void Fault(Sensor& running, const char* what, Error expected, const char* req,
             const char* reason) noexcept {
    const uint32_t pin = PinMv(Board::kSensorChannel);
    const auto reading = running.ReadMeasurement();
    Result(req, reading.error == expected && reading.value.temperature_mc == 0, "hw",
           "%s, pin %lu mV: a reading says %s (%s)", what, Uint(pin),
           mcp9700::ToString(reading.error), mcp9700::ToString(expected));

    record_.last_error = "";
    Port port(board_, record_);
    Sensor starting(port, config_);
    const Error start = starting.EnsureInitialized().error;
    board_.DelayUs(kSupplyFallUs);
    const uint32_t off = SupplyMv();
    Result("007", start == Error::NoDevice, "hw", "%s: a start says %s", what,
           mcp9700::ToString(start));
    Result("006", !starting.IsInitialized() && off < kSupplyOffMv, "hw",
           "%s: after the failed start the supply node is at %lu mV (< %lu)", what, Uint(off),
           Uint(kSupplyOffMv));
    Result("043", std::strstr(record_.last_error, reason) != nullptr, "hw", "%s: logged \"%s\"",
           what, record_.last_error);
  }

  bool Started(Sensor& sensor) noexcept {
    const Error error = sensor.EnsureInitialized().error;
    if (error != Error::Ok) {
      Result("003", false, "hw", "the start on the wired sensor says %s; steps left out",
             mcp9700::ToString(error));
    }
    return error == Error::Ok;
  }

  Board& board_;
  Config config_;
  mcp9700::VariantSpec spec_{};
  BenchRecord record_{};
  int passed_ = 0;
  int failed_ = 0;
  int skipped_ = 0;
};
#endif
