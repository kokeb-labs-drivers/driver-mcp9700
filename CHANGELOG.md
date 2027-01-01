# Changelog

All notable changes to this repository are listed here. Versions follow [Semantic Versioning](https://semver.org/).
Entries under **Breaking** need source changes in code that used the affected API; any of them calls for a major
version bump (a minor bump before 1.0).

## [Unreleased]

### Breaking

- A start that finds no usable sensor returns the new `Error::NoDevice` (20) instead of `DeviceIdMismatch`: the
  sensor has no identity register. `DeviceIdMismatch` stays in the enum and is no longer returned.

### Added

- A bench test for a real sensor (`mcp9700_bench_test` for the ESP32-C6, `docs/bench-rig.md`): guided steps
  and one PASS, FAIL or SKIP line per requirement. It is tested on the host against the sensor model and not yet run on
  hardware.
- Requirements 037 to 043 for behaviour that had none: the conversion helpers, the error names, the defaults and
  presets, the `Custom` warning, the fields of a measurement, `GetSpec()` and the reason a start failed.
- Requirements traceability (pilot, report only): `docs/requirements.yml` lists 43 requirements, each test names
  the ones it verifies, and `docs/verification.md` and the promises of the contract page are generated from both. The
  `Traceability` job reads the results from the host tests of the same run. A release carries the CI reports as zips.
- Host tests for promises that had none: the exact order of the port calls, no port call from a stopped driver, a zero
  value with every error, the text of every log line, `noexcept` on every member function, and no heap allocation.
- MCP970x driver, first version: the MCP9700, MCP9700A, MCP9700B, MCP9701 and MCP9701A analog temperature sensors
  as rows of one variant table, plus an explicit `Custom` variant for other first-order linear sensors.
- Integer core: milli-degrees and millivolts, one optional `ToCelsius()` helper; the standard millivolt ADC hook.
- Reading checks: dummy conversions, averaging, clipped ADC (`Saturated`), noise (`Unstable`), range (`OutputLow`,
  `OutputHigh`); one-point calibration; `Sleep()` through an optional supply pin.
- Port types for a sensor on the supply and for one powered from a pin (ESP32 example), a host test of a `GpioSet()`
  with no pin behind it, and tests pinning the ground-fault floor of the default window per variant.
- Branch and condition coverage in the coverage gate output (`tools/ci-container/gates.sh`).
- Host tests against an independent sensor and ADC model with a differential oracle, a fuzz target, compile-fail
  tests, host and ESP32 examples, and the documentation with its figures.
- Declares its hardware level in `driver.yml` (`hardware.level: H0`, host model only) and in the README badge; nothing
  in this driver is verified on a chip.

### Fixed

- A `GpioSet()`, `DelayUs()` or `Log()` hook with the wrong parameters is a compile error. It was taken for a missing
  hook, so a sensor behind such a `GpioSet()` was never powered.
- The ESP32 port uses the ADC calibration of the channel it reads. It used that of channel 0 for every channel.
- The ESP32 example sets a 4 °C margin, so that a grounded pin is refused in spite of the ADC's ±40 mV error.
- Requirements 008, 011 and 018 say what the driver does in the cases they left out: a stop of a stopped driver, a
  reading that fails part-way, and a switch-off that fails after a failed start.

### Changed

- The ESP32 examples build with espidf-tools v1.1.0, which takes ESP-IDF v5.5.7 (Mbed TLS 3.6.8 security fixes) instead
  of the moving `release/v5.5`; the CI container has the same commit.
- **plan-driver skill: the driver stands on its own.** The plan no longer surveys kb-core or proposes
  concepts to it; section 5 lists what the driver asks of its own port and board instead.
- Takes driver-template #45: `tools/preflight.sh --container` also runs the ESP32 example builds and the MISRA scan, and
  the host tests accept the GCC 10 floor.
- Builds and passes its tests with the declared compiler floor, GCC 10 and Clang 13 (`language.compilers`), as the
  weekly floor job checks.
