# Contract

What the MCP970x driver promises, what it needs, and the rules a caller follows.

The driver inherits the [Kokeb Labs driver contract](https://github.com/kokeb-labs/.github/blob/main/standards/driver.md);
this page states only what is specific to it.

<!-- generated: datasheet-refs -->
??? abstract "Datasheet sections this page relies on"

    From Microchip Technology Inc. DS20001942 L:

    - Output voltage range and an output outside it: 3.2 Output Voltage Pin (VOUT), [p. 9](https://ww1.microchip.com/downloads/aemDocuments/documents/MSLD/ProductDocuments/DataSheets/MCP970X-Family-Data-Sheet-DS20001942.pdf#page=9)

    All of them, with the driver API for each: [Datasheet map](datasheet.md).
<!-- /generated -->

## Promises

Each promise is a requirement with the tests that verify it: [Verification](verification.md).

<!-- requirements: promises -->

**Start and stop**

- The constructor is `noexcept`, stores the configuration, makes no port call and cannot fail.
  ([REQ-MCP9700-001](verification.md#req-mcp9700-001))
- `EnsureInitialized()` checks the configuration first. An invalid one returns `InvalidArgument` with no port call.
  ([REQ-MCP9700-002](verification.md#req-mcp9700-002))
- `EnsureInitialized()` brings the ADC up, powers the sensor when the port has `GpioSet()`, waits at least
  `power_on_settle_us`, then takes one validated reading, in that order.
  ([REQ-MCP9700-003](verification.md#req-mcp9700-003))
- After a successful start, `EnsureInitialized()` returns `Ok` with no port call.
  ([REQ-MCP9700-004](verification.md#req-mcp9700-004))
- Before a successful start, and after `Deinitialize()` or `Sleep()`, every call that needs the sensor returns
  `NotInitialized` with no port call. No call starts the sensor as a side effect.
  ([REQ-MCP9700-005](verification.md#req-mcp9700-005))
- A failed start leaves the driver uninitialised and tries to switch the sensor off once it may have been powered.
  The next `EnsureInitialized()` starts again from the beginning.
  ([REQ-MCP9700-006](verification.md#req-mcp9700-006))
- A start that finds no plausible, stable, unclipped output on the channel returns `NoDevice`.
  ([REQ-MCP9700-007](verification.md#req-mcp9700-007))
- With `GpioSet()`, only `EnsureInitialized()` drives the supply pin `ACTIVE`. On a started driver, `Deinitialize()`
  and `Sleep()` drive it `INACTIVE`. ([REQ-MCP9700-008](verification.md#req-mcp9700-008))
- `Sleep()` on a port without `GpioSet()` returns `Unsupported`, and the driver keeps running.
  ([REQ-MCP9700-009](verification.md#req-mcp9700-009))
- A failed switch-off returns `Bus` and leaves the driver uninitialised. `EnsureInitialized()` followed by `Sleep()`
  or `Deinitialize()` retries it. ([REQ-MCP9700-010](verification.md#req-mcp9700-010))
- A start with a `Custom` part logs one warning that the coefficients are the caller's responsibility; a named part
  logs none. ([REQ-MCP9700-040](verification.md#req-mcp9700-040))
- A start that returns `NoDevice` logs one error line that names the failed check: too low, too high, at the full
  scale, or unstable. ([REQ-MCP9700-043](verification.md#req-mcp9700-043))

**Reading**

- A reading in which no conversion fails makes exactly `discard_conversions + samples` conversions, with a wait of
  `sample_interval_us` between two of them. The discarded ones decide nothing. No failed conversion is retried.
  ([REQ-MCP9700-011](verification.md#req-mcp9700-011))
- The temperature is `(VOUT - V0) / TC` of the mean conversion, computed in integers and rounded once, half away
  from zero, to a milli-degree. ([REQ-MCP9700-012](verification.md#req-mcp9700-012))
- V0, TC, the temperature ranges, the supply range and the accuracy bands of the five named parts are the
  datasheet's values. ([REQ-MCP9700-013](verification.md#req-mcp9700-013))
- A reading is never clamped: below the specified range minus `range_margin_mc` it is `OutputLow`, above the range
  plus the margin it is `OutputHigh`. ([REQ-MCP9700-014](verification.md#req-mcp9700-014))
- A reading with a conversion within one ADC step of the declared full scale, or above it, is `Saturated`.
  ([REQ-MCP9700-015](verification.md#req-mcp9700-015))
- A reading whose conversions differ by more than `max_spread_mv` at VOUT is `Unstable`.
  ([REQ-MCP9700-016](verification.md#req-mcp9700-016))
- When more than one error applies, the order is `Bus`, `Saturated`, `Unstable`, then `OutputLow` or `OutputHigh`.
  ([REQ-MCP9700-017](verification.md#req-mcp9700-017))
- A failed ADC bring-up, conversion or supply write is returned as `Bus`, and a reading stops at the first failed
  conversion. One exception: when the switch-off after a failed start fails too, the start's own error is returned.
  ([REQ-MCP9700-018](verification.md#req-mcp9700-018))
- A failed call returns the value zero, never a partial or an earlier reading.
  ([REQ-MCP9700-019](verification.md#req-mcp9700-019))
- A failed reading does not uninitialise the driver. The next reading can succeed.
  ([REQ-MCP9700-020](verification.md#req-mcp9700-020))
- `ReadOutputMv()` returns the mean voltage at VOUT, scaled by the divider and rounded half away from zero, after
  the checks of a reading. ([REQ-MCP9700-021](verification.md#req-mcp9700-021))
- `offset_cal_mc` is added to the temperature after the range check.
  ([REQ-MCP9700-022](verification.md#req-mcp9700-022))
- `ReadRawPortMv()` sends one conversion and returns what the port gave, with no scaling, check or retry.
  ([REQ-MCP9700-023](verification.md#req-mcp9700-023))
- `GetLastRawPortMv()` returns the last conversion of any call, and 0 before the first one, after a failed one and
  after a stop. ([REQ-MCP9700-024](verification.md#req-mcp9700-024))
- Each named part reads over its whole specified temperature range with its default configuration.
  ([REQ-MCP9700-025](verification.md#req-mcp9700-025))
- `ReadMeasurement()` returns the temperature, the mean voltage and the spread (largest minus smallest, at VOUT) of
  the same conversions. ([REQ-MCP9700-041](verification.md#req-mcp9700-041))

**Configuration**

- `Validate()` accepts every field at its documented limits and returns `InvalidArgument` beyond them.
  ([REQ-MCP9700-026](verification.md#req-mcp9700-026))
- A `Custom` part must declare its transfer function, range and accuracy. A named part accepts none of those fields,
  and the `High` class only where the datasheet has it. ([REQ-MCP9700-027](verification.md#req-mcp9700-027))
- A constant configuration can be checked at compile time, and an invalid one then does not compile.
  ([REQ-MCP9700-028](verification.md#req-mcp9700-028))
- `AccuracyLimitsFor()` returns the datasheet's accuracy band at a temperature, and `InvalidArgument` where the
  datasheet gives none. ([REQ-MCP9700-029](verification.md#req-mcp9700-029))
- `ResolutionMilliC()` returns one ADC step in milli-degrees, rounded up, and 0 for an invalid configuration.
  ([REQ-MCP9700-030](verification.md#req-mcp9700-030))
- `KconfigDefaults()` returns the values set in menuconfig, and `Config{}` without Kconfig.
  ([REQ-MCP9700-031](verification.md#req-mcp9700-031))
- The pure conversions apply no range check. `OutputMvToMilliC()` solves Equation 4-1 for the temperature and takes
  a voltage above 65535 mV as 65535 mV. `MilliCToOutputMv()` is its inverse to the nearest millivolt, 0 where the
  output would be negative. `ToCelsius()` divides by 1000. ([REQ-MCP9700-037](verification.md#req-mcp9700-037))
- `Config{}` holds the defaults of the Configuration page, and each preset is `Config{}` with only its documented
  fields changed. All of them pass `Validate()`. ([REQ-MCP9700-039](verification.md#req-mcp9700-039))
- `GetSpec()` returns the table row of a named part, the declaration of a `Custom` one, and `InvalidArgument` for an
  invalid configuration. ([REQ-MCP9700-042](verification.md#req-mcp9700-042))

**Port and build**

- A port that lacks a required hook, or has a hook with another signature or without `noexcept`, does not compile.
  ([REQ-MCP9700-032](verification.md#req-mcp9700-032))
- The driver uses no heap, exceptions or RTTI, and its constructor and member functions are `noexcept`.
  ([REQ-MCP9700-033](verification.md#req-mcp9700-033))
- Every log line is non-empty plain text, never a format string.
  ([REQ-MCP9700-034](verification.md#req-mcp9700-034))
- Each chip-specific error is returned by some call, and `Timeout`, `DeviceIdMismatch`, `Crc`, `Busy` and
  `DeviceFault` never are. ([REQ-MCP9700-035](verification.md#req-mcp9700-035))
- The version getters return the version of the build system. ([REQ-MCP9700-036](verification.md#req-mcp9700-036))
- `ToString()` returns each error's own name, and "Unknown" for a value that is no error.
  ([REQ-MCP9700-038](verification.md#req-mcp9700-038))

<!-- /requirements -->

## Depends on

| Dependency | Version | Why |
| --- | --- | --- |
| A C++20 compiler | GCC 10, Clang 13 or later | Concepts constrain the port |
| CMake | 3.16 or later | Generates `mcp9700_version.h` |
| Your port | | The ADC in millivolts, the delay, optionally the supply pin and a log |

## Threading

Not thread-safe; takes no lock. One owner task, or one mutex around every call.

## Errors

| `Error` | Value | Returned when |
| --- | --- | --- |
| `Ok` | 0 | The call succeeded |
| `NotInitialized` | 1 | Before `EnsureInitialized()` succeeded, or after `Deinitialize()` or `Sleep()` |
| `InvalidArgument` | 2 | `Validate()` failed at `EnsureInitialized()`; nothing was sent |
| `Bus` | 3 | The port's ADC bring-up, a conversion or a pin write failed |
| `Timeout` | 4 | Never returned |
| `DeviceIdMismatch` | 5 | Not returned: the sensor has no identity register |
| `Crc` | 6 | Never returned |
| `Busy` | 7 | Never returned |
| `DeviceFault` | 8 | Never returned |
| `Unsupported` | 9 | `Sleep()` on a port without `GpioSet()` |
| `OutputLow` | 16 | The temperature is below the specified range minus the margin |
| `OutputHigh` | 17 | The temperature is above the specified range plus the margin |
| `Saturated` | 18 | A conversion is within one ADC step of the declared full scale, or above it |
| `Unstable` | 19 | The conversions of one reading differ by more than `max_spread_mv` |
| `NoDevice` | 20 | Start-up found no plausible, stable, unclipped output on the channel |

The base set keeps its values 0 to 9; the four chip-specific values start at 16, and each is returned by a call the
tests make. `Timeout`, `Crc`, `Busy` and `DeviceFault` stay in the enumeration so a port can share one error type
across drivers, and a test asserts that this driver never returns them. During `EnsureInitialized()`, `OutputLow`,
`OutputHigh`, `Saturated` and `Unstable` are reported as `NoDevice` with the reason logged; after it, a
reading reports them as they are.

When more than one applies, the order is `Bus`, `Saturated`, `Unstable`, then `OutputLow` or `OutputHigh`.

## Memory

No heap, exceptions, RTTI or static mutable state. The object holds a port reference, a `Config`, the resolved
variant row and the last conversion, a few hundred bytes. The driver has no floating-point except the optional
`ToCelsius()`.

## Platform

Platform-free; the ESP-IDF port in `examples/esp32` is an example.

## Deviations from the standard

None.
