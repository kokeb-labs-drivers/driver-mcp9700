# Verification

**Requirements traced to host tests; not verified on hardware; not certified.**

Each requirement of this component, and the host tests that verify it. This page shows the links
only. The results are in the `traceability` artifact of each CI run, read from that run.

This page is generated from `docs/requirements.yml` and the tags in the tests; do not edit it.

| Count | |
| --- | --- |
| Requirements | 43 |
| Approved by a person | 33 of 43 |
| Safety requirements | 15 |
| With at least one linked test | 43 |
| Verified on hardware | 0 of 43 (not run) |

A link is a claim that the test proves the requirement; a reviewer decides whether it does. The host
tests run against a model written from the datasheet, so a pass says nothing about a real chip.

## Matrix

| Requirement | Linked tests | Hardware |
| --- | --- | --- |
| [REQ-MCP9700-001](#req-mcp9700-001) | 3 | not run |
| [REQ-MCP9700-002](#req-mcp9700-002) | 3 | not run |
| [REQ-MCP9700-003](#req-mcp9700-003) | 6 | not run |
| [REQ-MCP9700-004](#req-mcp9700-004) | 2 | not run |
| [REQ-MCP9700-005](#req-mcp9700-005) | 4 | not run |
| [REQ-MCP9700-006](#req-mcp9700-006) | 4 | not run |
| [REQ-MCP9700-007](#req-mcp9700-007) | 2 | not run |
| [REQ-MCP9700-008](#req-mcp9700-008) | 3 | not run |
| [REQ-MCP9700-009](#req-mcp9700-009) | 1 | not run |
| [REQ-MCP9700-010](#req-mcp9700-010) | 3 | not run |
| [REQ-MCP9700-040](#req-mcp9700-040) | 1 | not run |
| [REQ-MCP9700-043](#req-mcp9700-043) | 1 | not run |
| [REQ-MCP9700-011](#req-mcp9700-011) | 7 | not run |
| [REQ-MCP9700-012](#req-mcp9700-012) | 8 | not run |
| [REQ-MCP9700-013](#req-mcp9700-013) | 2 | not run |
| [REQ-MCP9700-014](#req-mcp9700-014) | 11 | not run |
| [REQ-MCP9700-015](#req-mcp9700-015) | 6 | not run |
| [REQ-MCP9700-016](#req-mcp9700-016) | 5 | not run |
| [REQ-MCP9700-017](#req-mcp9700-017) | 4 | not run |
| [REQ-MCP9700-018](#req-mcp9700-018) | 5 | not run |
| [REQ-MCP9700-019](#req-mcp9700-019) | 3 | not run |
| [REQ-MCP9700-020](#req-mcp9700-020) | 2 | not run |
| [REQ-MCP9700-021](#req-mcp9700-021) | 4 | not run |
| [REQ-MCP9700-022](#req-mcp9700-022) | 3 | not run |
| [REQ-MCP9700-023](#req-mcp9700-023) | 2 | not run |
| [REQ-MCP9700-024](#req-mcp9700-024) | 2 | not run |
| [REQ-MCP9700-025](#req-mcp9700-025) | 1 | not run |
| [REQ-MCP9700-041](#req-mcp9700-041) | 2 | not run |
| [REQ-MCP9700-026](#req-mcp9700-026) | 6 | not run |
| [REQ-MCP9700-027](#req-mcp9700-027) | 7 | not run |
| [REQ-MCP9700-028](#req-mcp9700-028) | 2 | not run |
| [REQ-MCP9700-029](#req-mcp9700-029) | 3 | not run |
| [REQ-MCP9700-030](#req-mcp9700-030) | 2 | not run |
| [REQ-MCP9700-031](#req-mcp9700-031) | 5 | not run |
| [REQ-MCP9700-037](#req-mcp9700-037) | 4 | not run |
| [REQ-MCP9700-039](#req-mcp9700-039) | 1 | not run |
| [REQ-MCP9700-042](#req-mcp9700-042) | 1 | not run |
| [REQ-MCP9700-032](#req-mcp9700-032) | 10 | not run |
| [REQ-MCP9700-033](#req-mcp9700-033) | 2 | not run |
| [REQ-MCP9700-034](#req-mcp9700-034) | 2 | not run |
| [REQ-MCP9700-035](#req-mcp9700-035) | 1 | not run |
| [REQ-MCP9700-036](#req-mcp9700-036) | 2 | not run |
| [REQ-MCP9700-038](#req-mcp9700-038) | 1 | not run |

## Start and stop

### REQ-MCP9700-001

The constructor is `noexcept`, stores the configuration, makes no port call and cannot fail.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- The constructor and every member function are noexcept (`tests/test_contract.cpp`)
- The constructor does no I/O and every call returns NotInitialized before the start (`tests/test_lifecycle.cpp`)
- The constructor stores every field of the configuration it is given (`tests/test_lifecycle.cpp`)

### REQ-MCP9700-002

`EnsureInitialized()` checks the configuration first. An invalid one returns `InvalidArgument` with no port call.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)
- **Safety requirement.** If it fails: The sensor is read with a wrong scale or range, and the temperature looks
  plausible.
- **Code:** `src/mcp9700.ipp`

Tests:

- A start that fails stops at the failed step, then switches the sensor off (`tests/test_contract.cpp`)
- An invalid configuration fails at EnsureInitialized with zero port traffic (`tests/test_validation.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-003

`EnsureInitialized()` brings the ADC up, powers the sensor when the port has `GpioSet()`, waits at least
`power_on_settle_us`, then takes one validated reading, in that order.

- **Status:** approved, version 1
- **Source:** DS20001942 L, p. 4 (t_ON, 800 us typical, no maximum); design decision
- **Safety requirement.** If it fails: A reading taken before the output has settled is used as a temperature.
- **Code:** `src/mcp9700.ipp`

Tests:

- A settle of 0 is a valid declaration and still calls DelayUs once (`tests/test_timing.cpp`)
- EnsureInitialized powers the sensor, waits, reads once, then is a no-op (`tests/test_lifecycle.cpp`)
- Start-up waits at least power\_on\_settle\_us and no single wait is longer than needed (`tests/test_timing.cpp`)
- The port calls of a start are in order, a second start makes none, a stop only switches off
  (`tests/test_contract.cpp`)
- The settle knob is the only protection: t\_ON 3000 us fails at 2400 and passes at 4000 (`tests/test_timing.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-004

After a successful start, `EnsureInitialized()` returns `Ok` with no port call.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- EnsureInitialized powers the sensor, waits, reads once, then is a no-op (`tests/test_lifecycle.cpp`)
- The port calls of a start are in order, a second start makes none, a stop only switches off
  (`tests/test_contract.cpp`)

### REQ-MCP9700-005

Before a successful start, and after `Deinitialize()` or `Sleep()`, every call that needs the sensor returns
`NotInitialized` with no port call. No call starts the sensor as a side effect.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)
- **Safety requirement.** If it fails: A stopped or unpowered sensor is read, or is powered unasked.
- **Code:** `src/mcp9700.ipp`

Tests:

- Before a start and after each kind of stop, every call is NotInitialized with no port call
  (`tests/test_contract.cpp`)
- Deinitialize switches off first and then every read is NotInitialized; Sleep and wake (`tests/test_lifecycle.cpp`)
- The constructor does no I/O and every call returns NotInitialized before the start (`tests/test_lifecycle.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-006

A failed start leaves the driver uninitialised and tries to switch the sensor off once it may have been powered. The
next `EnsureInitialized()` starts again from the beginning.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- A failed start stays uninitialised, powers the sensor off and can be retried (`tests/test_lifecycle.cpp`)
- A start that fails stops at the failed step, then switches the sensor off (`tests/test_contract.cpp`)
- Bus failures at start-up: ADC bring-up, pin write, conversion, switch-off (`tests/test_faults.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-007

A start that finds no plausible, stable, unclipped output on the channel returns `NoDevice`.

- **Status:** approved, version 2
- **Source:** DS20001942 L, 3.2, p. 9 (output range); the part has no identity register, so this is a design
  decision
- **Safety requirement.** If it fails: A missing, unpowered or wrongly wired sensor is accepted.
- **Code:** `src/mcp9700.ipp`

Tests:

- A failed start stays uninitialised, powers the sensor off and can be retried (`tests/test_lifecycle.cpp`)
- Start-up maps every output fault to NoDevice (`tests/test_faults.cpp`)

### REQ-MCP9700-008

With `GpioSet()`, only `EnsureInitialized()` drives the supply pin `ACTIVE`. On a started driver, `Deinitialize()`
and `Sleep()` drive it `INACTIVE`.

- **Status:** proposed, version 2
- **Source:** DS20001942 L, 4.2, p. 11 (shutdown from an I/O pin)
- **Safety requirement.** If it fails: The sensor is powered, or left powered, without the application asking.
- **Code:** `src/mcp9700.ipp`

Tests:

- Deinitialize switches off first and then every read is NotInitialized; Sleep and wake (`tests/test_lifecycle.cpp`)
- The port calls of a start are in order, a second start makes none, a stop only switches off
  (`tests/test_contract.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-009

`Sleep()` on a port without `GpioSet()` returns `Unsupported`, and the driver keeps running.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- Sleep without a GpioSet hook is Unsupported and keeps the driver running (`tests/test_lifecycle.cpp`)

### REQ-MCP9700-010

A failed switch-off returns `Bus` and leaves the driver uninitialised. `EnsureInitialized()` followed by `Sleep()`
or `Deinitialize()` retries it.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- A failed switch-off is retried by EnsureInitialized() and Sleep(), as documented (`tests/test_faults.cpp`)
- Bus failures at start-up: ADC bring-up, pin write, conversion, switch-off (`tests/test_faults.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-040

A start with a `Custom` part logs one warning that the coefficients are the caller's responsibility; a named part
logs none.

- **Status:** proposed, version 1
- **Source:** Design decision

Tests:

- A Custom start logs its one warning, a named one does not (`tests/test_lifecycle.cpp`)

### REQ-MCP9700-043

A start that returns `NoDevice` logs one error line that names the failed check: too low, too high, at the full
scale, or unstable.

- **Status:** proposed, version 1
- **Source:** Design decision

Tests:

- The log line of a NoDevice start names the check that failed (`tests/test_contract.cpp`)

## Reading

### REQ-MCP9700-011

A reading in which no conversion fails makes exactly `discard_conversions + samples` conversions, with a wait of
`sample_interval_us` between two of them. The discarded ones decide nothing. No failed conversion is retried.

- **Status:** proposed, version 2
- **Source:** Design decision

Tests:

- A discarded conversion decides nothing, whatever it reads (`tests/test_boundaries.cpp`)
- A failure of conversion k is Bus, stops there, and leaves the next read intact (`tests/test_faults.cpp`)
- Intervals: discard + samples - 1 waits, none after the last, none when the interval is 0 (`tests/test_timing.cpp`)
- ReadOutputMv and ReadTemperatureMilliC send exactly one reading's traffic (`tests/test_timing.cpp`)
- The first conversion after a channel switch is wrong, and discard removes it (`tests/test_faults.cpp`)
- The port calls of a start are in order, a second start makes none, a stop only switches off
  (`tests/test_contract.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-012

The temperature is `(VOUT - V0) / TC` of the mean conversion, computed in integers and rounded once, half away from
zero, to a milli-degree.

- **Status:** approved, version 1
- **Source:** DS20001942 L, Equation 4-1, p. 10
- **Safety requirement.** If it fails: The temperature is wrong and looks right.
- **Code:** `inc/mcp9700_types.hpp`, `src/mcp9700.ipp`

Tests:

- Dividers: 2/1 and 3/2 scale the pin back to VOUT and round half away from zero (`tests/test_boundaries.cpp`)
- Every named variant and every synthetic custom part tracks the model, -60 to +160 C (`tests/test_model.cpp`)
- Extremes: 64 samples, divider 65535 and a 10 V full scale do not overflow (`tests/test_boundaries.cpp`)
- OutputMvToMilliC matches the oracle for every mV 0 to 4000, every variant (`tests/test_conversion.cpp`)
- Reference points of both families (`tests/test_conversion.cpp`)
- Rounding is half away from zero; the 9701 has 51.28 mC per mV (`tests/test_conversion.cpp`)
- The driver equals the oracle over random conversions of random valid configurations (`tests/test_model.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-013

V0, TC, the temperature ranges, the supply range and the accuracy bands of the five named parts are the datasheet's
values.

- **Status:** approved, version 1
- **Source:** DS20001942 L, pp. 3-4
- **Safety requirement.** If it fails: Every temperature of that part is wrong and looks right.
- **Code:** `inc/mcp9700_types.hpp`

Tests:

- ConfigFor passes Validate for every named variant, and GetSpec returns the row (`tests/test_variant_table.cpp`)
- The table equals the datasheet rows value by value (`tests/test_variant_table.cpp`)

### REQ-MCP9700-014

A reading is never clamped: below the specified range minus `range_margin_mc` it is `OutputLow`, above the range
plus the margin it is `OutputHigh`.

- **Status:** approved, version 1
- **Source:** DS20001942 L, p. 4 (temperature ranges) and 3.2, p. 9 (output range); design decision
- **Safety requirement.** If it fails: A shorted, open or unpowered sensor reads as a real temperature.
- **Code:** `src/mcp9700.ipp`

Tests:

- A smaller margin lifts the floor: 2 C gives 80 mV on an MCP9700 and 166 mV on an MCP9701
  (`tests/test_boundaries.cpp`)
- A supply that drops mid-run reads as OutputLow, not as a temperature (`tests/test_lifecycle.cpp`)
- Custom 0 mV, 10 mV/C, 0 to 150 C: the part's own minimum is 0 mV (limit O-12) (`tests/test_boundaries.cpp`)
- High class accepts 2080 mV (+158 C) and rejects 2081 (`tests/test_boundaries.cpp`)
- MCP9700: 20 mV (-48 C) and 1830 mV (+133 C) are accepted, one mV beyond is not (`tests/test_boundaries.cpp`)
- MCP9701: 49 mV (-18 C) and 2993 mV are accepted, 48 and 2994 are not (`tests/test_boundaries.cpp`)
- Stuck, floating and noisy lines are errors, never data (`tests/test_faults.cpp`)
- The driver equals the oracle over random conversions of random valid configurations (`tests/test_model.cpp`)
- The ground-fault floor of the default window, per variant, as documented (`tests/test_boundaries.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)
- range\_margin\_mc 0 puts the edges at -40 C / 100 mV and +125 C / 1750 mV (`tests/test_boundaries.cpp`)

### REQ-MCP9700-015

A reading with a conversion within one ADC step of the declared full scale, or above it, is `Saturated`.

- **Status:** approved, version 1
- **Source:** Design decision
- **Safety requirement.** If it fails: A clipped ADC hides a higher temperature.
- **Code:** `src/mcp9700.ipp`

Tests:

- A clip below the declared full scale is Saturated only when the declaration says so (`tests/test_faults.cpp`)
- One clipped conversion among good ones is Saturated, at every position (`tests/test_boundaries.cpp`)
- Saturation: full scale minus one LSB is the boundary, at every resolution (`tests/test_boundaries.cpp`)
- Stuck, floating and noisy lines are errors, never data (`tests/test_faults.cpp`)
- The driver equals the oracle over random conversions of random valid configurations (`tests/test_model.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-016

A reading whose conversions differ by more than `max_spread_mv` at VOUT is `Unstable`.

- **Status:** approved, version 1
- **Source:** Design decision
- **Safety requirement.** If it fails: A floating or disturbed line is averaged into a temperature.
- **Code:** `src/mcp9700.ipp`

Tests:

- Stuck, floating and noisy lines are errors, never data (`tests/test_faults.cpp`)
- The driver equals the oracle over random conversions of random valid configurations (`tests/test_model.cpp`)
- The spread is compared at VOUT, after the divider (`tests/test_boundaries.cpp`)
- The spread limit: exactly max\_spread\_mv passes, one more is Unstable (`tests/test_boundaries.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-017

When more than one error applies, the order is `Bus`, `Saturated`, `Unstable`, then `OutputLow` or `OutputHigh`.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- Precedence: Bus beats what the conversions before it would have said (`tests/test_faults.cpp`)
- Precedence: Saturated beats Unstable beats the window (`tests/test_faults.cpp`)
- The driver equals the oracle over random conversions of random valid configurations (`tests/test_model.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-018

A failed ADC bring-up, conversion or supply write is returned as `Bus`, and a reading stops at the first failed
conversion. One exception: when the switch-off after a failed start fails too, the start's own error is returned.

- **Status:** proposed, version 2
- **Source:** Design decision (Kokeb Labs driver standard)
- **Safety requirement.** If it fails: A failed conversion is averaged into a temperature.
- **Code:** `src/mcp9700.ipp`

Tests:

- A failure of conversion k is Bus, stops there, and leaves the next read intact (`tests/test_faults.cpp`)
- A start that fails stops at the failed step, then switches the sensor off (`tests/test_contract.cpp`)
- Bus failures at start-up: ADC bring-up, pin write, conversion, switch-off (`tests/test_faults.cpp`)
- Every reading error comes with a zero value, from every call (`tests/test_contract.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-019

A failed call returns the value zero, never a partial or an earlier reading.

- **Status:** approved, version 1
- **Source:** Design decision
- **Safety requirement.** If it fails: A caller that ignores the error uses a partial or old value as a temperature.
- **Code:** `inc/mcp9700_types.hpp`, `src/mcp9700.ipp`

Tests:

- Before a start and after each kind of stop, every call is NotInitialized with no port call
  (`tests/test_contract.cpp`)
- Every reading error comes with a zero value, from every call (`tests/test_contract.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-020

A failed reading does not uninitialise the driver. The next reading can succeed.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- A failed read does not uninitialise; the sensor can recover (`tests/test_lifecycle.cpp`)
- A failure of conversion k is Bus, stops there, and leaves the next read intact (`tests/test_faults.cpp`)

### REQ-MCP9700-021

`ReadOutputMv()` returns the mean voltage at VOUT, scaled by the divider and rounded half away from zero, after the
checks of a reading.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- Dividers: 2/1 and 3/2 scale the pin back to VOUT and round half away from zero (`tests/test_boundaries.cpp`)
- ReadOutputMv and ReadTemperatureMilliC send exactly one reading's traffic (`tests/test_timing.cpp`)
- ReadOutputMv is the mean of the conversions, not one of them (`tests/test_boundaries.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-022

`offset_cal_mc` is added to the temperature after the range check.

- **Status:** approved, version 1
- **Source:** DS20001942 L, 4.1, p. 10 (calibration); design decision (order)
- **Safety requirement.** If it fails: The correction is lost or applied twice, or it moves the range check.
- **Code:** `src/mcp9700.ipp`

Tests:

- The calibration is added after the window check: the result may leave the window (`tests/test_calibration.cpp`)
- The driver equals the oracle over random conversions of random valid configurations (`tests/test_model.cpp`)
- offset\_cal\_mc corrects a part that reads 3 C high (`tests/test_calibration.cpp`)

### REQ-MCP9700-023

`ReadRawPortMv()` sends one conversion and returns what the port gave, with no scaling, check or retry.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- ReadRawPortMv: one conversion, unscaled, unchecked; GetLastRawPortMv follows every conversion
  (`tests/test_raw.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-024

`GetLastRawPortMv()` returns the last conversion of any call, and 0 before the first one, after a failed one and
after a stop.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- ReadRawPortMv: one conversion, unscaled, unchecked; GetLastRawPortMv follows every conversion
  (`tests/test_raw.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-025

Each named part reads over its whole specified temperature range with its default configuration.

- **Status:** approved, version 1
- **Source:** DS20001942 L, p. 4 (temperature ranges)

Tests:

- Each named part reads over its whole range with its default configuration, at both ends of its accuracy band
  (`tests/test_model.cpp`)

### REQ-MCP9700-041

`ReadMeasurement()` returns the temperature, the mean voltage and the spread (largest minus smallest, at VOUT) of
the same conversions.

- **Status:** proposed, version 1
- **Source:** Design decision

Tests:

- The spread is compared at VOUT, after the divider (`tests/test_boundaries.cpp`)
- The spread limit: exactly max\_spread\_mv passes, one more is Unstable (`tests/test_boundaries.cpp`)

## Configuration

### REQ-MCP9700-026

`Validate()` accepts every field at its documented limits and returns `InvalidArgument` beyond them.

- **Status:** approved, version 1
- **Source:** Design decision (Configuration page)
- **Safety requirement.** If it fails: A configuration outside the arithmetic's limits gives a wrong temperature.
- **Code:** `inc/mcp9700_types.hpp`

Tests:

- A value that is not an enumerator is rejected, and a 9701 cannot be High (`tests/test_validation.cpp`)
- ConfigFor passes Validate for every named variant, and GetSpec returns the row (`tests/test_variant_table.cpp`)
- Every numeric field is checked at its limit (`tests/test_validation.cpp`)
- Extremes: 64 samples, divider 65535 and a 10 V full scale do not overflow (`tests/test_boundaries.cpp`)
- The averaging window is capped at 1 000 000 us, exactly (`tests/test_validation.cpp`)
- Validate agrees with the oracle over a grid of configurations (`tests/test_validation.cpp`)

### REQ-MCP9700-027

A `Custom` part must declare its transfer function, range and accuracy. A named part accepts none of those fields,
and the `High` class only where the datasheet has it.

- **Status:** approved, version 1
- **Source:** DS20001942 L, p. 4 (High range); design decision
- **Safety requirement.** If it fails: A part is read with another part's coefficients or range.
- **Code:** `inc/mcp9700_types.hpp`

Tests:

- A named variant rejects every non-zero custom field, one test per field (`tests/test_variant_table.cpp`)
- A value that is not an enumerator is rejected, and a 9701 cannot be High (`tests/test_validation.cpp`)
- Custom: an unset declaration, High and a bad variant are rejected (`tests/test_variant_table.cpp`)
- Custom: the accuracy declaration (`tests/test_variant_table.cpp`)
- Custom: the transfer function limits at every boundary (`tests/test_variant_table.cpp`)
- High is accepted only where the row has it (`tests/test_variant_table.cpp`)
- Validate agrees with the oracle over a grid of configurations (`tests/test_validation.cpp`)

### REQ-MCP9700-028

A constant configuration can be checked at compile time, and an invalid one then does not compile.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- compile\_fail\_config\_variant\_invalid\_checked (`tests/compile_fail/config_variant_invalid_checked.cpp`)
- compile\_fail\_named\_variant\_with\_custom\_checked (`tests/compile_fail/named_variant_with_custom_checked.cpp`)

### REQ-MCP9700-029

`AccuracyLimitsFor()` returns the datasheet's accuracy band at a temperature, and `InvalidArgument` where the
datasheet gives none.

- **Status:** approved, version 1
- **Source:** DS20001942 L, p. 3 (sensor accuracy)

Tests:

- A band gap inside the range reports InvalidArgument; Custom has its one band (`tests/test_accuracy.cpp`)
- Every band and its edges, as the datasheet lists them (`tests/test_accuracy.cpp`)
- Outside the specified range, and High without a High class, is InvalidArgument (`tests/test_accuracy.cpp`)

### REQ-MCP9700-030

`ResolutionMilliC()` returns one ADC step in milli-degrees, rounded up, and 0 for an invalid configuration.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- An invalid configuration fails at EnsureInitialized with zero port traffic (`tests/test_validation.cpp`)
- ResolutionMilliC: one ADC step at the slope, rounded up (`tests/test_boundaries.cpp`)

### REQ-MCP9700-031

`KconfigDefaults()` returns the values set in menuconfig, and `Config{}` without Kconfig.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- Each variant symbol selects its variant (`tests/test_kconfig.cpp`)
- Each variant symbol selects its variant (second set) (`tests/test_kconfig.cpp`)
- Kconfig values reach the Config, and the result validates (`tests/test_kconfig.cpp`)
- The MCP9700B with the High option from Kconfig (`tests/test_kconfig.cpp`)
- Without Kconfig, KconfigDefaults() equals Config{} (`tests/test_kconfig.cpp`)

### REQ-MCP9700-037

The pure conversions apply no range check. `OutputMvToMilliC()` solves Equation 4-1 for the temperature and takes a
voltage above 65535 mV as 65535 mV. `MilliCToOutputMv()` is its inverse to the nearest millivolt, 0 where the output
would be negative. `ToCelsius()` divides by 1000.

- **Status:** proposed, version 1
- **Source:** DS20001942 L, Equation 4-1, p. 10; design decision (limits)

Tests:

- Extremes do not overflow: huge inputs are clamped (`tests/test_conversion.cpp`)
- MilliCToOutputMv round-trips within one millivolt (`tests/test_conversion.cpp`)
- Reference points of both families (`tests/test_conversion.cpp`)
- ToCelsius and the constants (`tests/test_conversion.cpp`)

### REQ-MCP9700-039

`Config{}` holds the defaults of the Configuration page, and each preset is `Config{}` with only its documented
fields changed. All of them pass `Validate()`.

- **Status:** proposed, version 1
- **Source:** Design decision (Configuration page)

Tests:

- Config{} holds the documented defaults, and each preset changes only its own fields (`tests/test_validation.cpp`)

### REQ-MCP9700-042

`GetSpec()` returns the table row of a named part, the declaration of a `Custom` one, and `InvalidArgument` for an
invalid configuration.

- **Status:** proposed, version 1
- **Source:** Design decision

Tests:

- GetSpec returns the row of a named part and the declaration of a Custom one (`tests/test_variant_table.cpp`)

## Port and build

### REQ-MCP9700-032

A port that lacks a required hook, or has a hook with another signature or without `noexcept`, does not compile.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- compile\_fail\_adc\_returns\_void (`tests/compile_fail/adc_returns_void.cpp`)
- compile\_fail\_delay\_us\_narrowed (`tests/compile_fail/delay_us_narrowed.cpp`)
- compile\_fail\_delay\_us\_wrong\_parameters (`tests/compile_fail/delay_us_wrong_parameters.cpp`)
- compile\_fail\_gpio\_set\_returns\_void (`tests/compile_fail/gpio_set_returns_void.cpp`)
- compile\_fail\_gpio\_set\_wrong\_parameters (`tests/compile_fail/gpio_set_wrong_parameters.cpp`)
- compile\_fail\_hook\_narrowed\_parameter (`tests/compile_fail/hook_narrowed_parameter.cpp`)
- compile\_fail\_hook\_not\_noexcept (`tests/compile_fail/hook_not_noexcept.cpp`)
- compile\_fail\_log\_wrong\_parameters (`tests/compile_fail/log_wrong_parameters.cpp`)
- compile\_fail\_not\_a\_port (`tests/compile_fail/not_a_port.cpp`)
- compile\_fail\_port\_without\_delay (`tests/compile_fail/port_without_delay.cpp`)

### REQ-MCP9700-033

The driver uses no heap, exceptions or RTTI, and its constructor and member functions are `noexcept`.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- A whole life of the driver, errors included, makes no heap allocation (`tests/test_contract.cpp`)
- The constructor and every member function are noexcept (`tests/test_contract.cpp`)

### REQ-MCP9700-034

Every log line is non-empty plain text, never a format string.

- **Status:** approved, version 1
- **Source:** Design decision

Tests:

- Each of the seven log lines is plain text of its own, never a format string (`tests/test_contract.cpp`)
- fuzz\_mcp9700\_corpus (`tests/fuzz/fuzz_mcp9700.cpp`)

### REQ-MCP9700-035

Each chip-specific error is returned by some call, and `Timeout`, `DeviceIdMismatch`, `Crc`, `Busy` and
`DeviceFault` never are.

- **Status:** approved, version 2
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- Every chip-specific Error is returned, and the five base values never are (`tests/test_errors.cpp`)

### REQ-MCP9700-036

The version getters return the version of the build system.

- **Status:** approved, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- mcp9700\_version (`tests/test_version.cpp`)
- mcp9700\_version\_probe (`tests/test_version.cpp`)

### REQ-MCP9700-038

`ToString()` returns each error's own name, and "Unknown" for a value that is no error.

- **Status:** proposed, version 1
- **Source:** Design decision (Kokeb Labs driver standard)

Tests:

- ToString gives each error its own name, and Unknown to a value that is none (`tests/test_errors.cpp`)
