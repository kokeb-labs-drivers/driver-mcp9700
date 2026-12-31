# Bench rig

A test you run on a real sensor, in about 30 minutes: it asks for one wire at a time and prints one line per
requirement. **It has not been run on hardware yet**, and the driver stays at level H0 until it has.

## Purpose

Show on a real MCP970x and an ESP32-C6 the requirements that hardware can show, as the evidence for level H1
([Testing](testing.md#on-hardware)). The log is the evidence: every result line names its requirement
([Verification](verification.md)).

## Equipment

| Item | Role | Setting |
| --- | --- | --- |
| ESP32-C6 development board | Runs the driver; its ADC reads the sensor | 3.3 V, USB to the UART connector |
| One MCP9700, MCP9700A, MCP9700B, MCP9701 or MCP9701A | The sensor under test | On short leads; in a thin waterproof sleeve for the water steps |
| 200 Ω resistor, 1 µF capacitor | Supply filter of the switched sensor (datasheet section 4.2, p. 11) | |
| 10 kΩ and 20 kΩ resistors | Divider that makes 2.2 V, or a changing level, from a pin | |
| Multimeter | Measures VOUT | DC volts; ±10 mV or better at 1 V |
| Reference thermometer | The true temperature | ±0.5 °C or better |
| Two insulated cups | Ice bath (crushed ice and water, stirred, 0 °C) and warm water (40 to 60 °C) | Not above 60 °C |

## Wiring

| Sensor or rig | ESP32-C6 pin | Notes |
| --- | --- | --- |
| Sensor VDD | GPIO3 | Through 200 Ω; 1 µF from VDD to GND at the sensor |
| Sensor VDD | GPIO2 (ADC1 channel 2) | Direct, so that the test sees the sensor's supply |
| Sensor GND | GND | |
| Test wire | GPIO0 (ADC1 channel 0) | To VOUT at first; the test says when to move it |
| 10 kΩ, then 20 kΩ to GND | GPIO1 | The middle of the divider is a place for the test wire |

Two rules keep the parts safe. The sensor can source only 100 µA (p. 3), so a fault is made by moving the test wire to
GND or 3V3, never by connecting VOUT to them. Take the wire off one point before it touches the next.

## Bus settings

There is no bus. The ADC runs at 12 dB attenuation and 12 bits with the chip's curve-fitting calibration. Two tolerances
decide what the test can show:

| Error | MCP9700 family | MCP9701 family | Source |
| --- | --- | --- | --- |
| ESP32-C6 ADC, ±40 mV | ±4.0 °C | ±2.1 °C | ESP32-C6 datasheet v1.6, Table 5-6 |
| Reference thermometer | ±0.5 °C | ±0.5 °C | The equipment table |
| Sensor, 0 to 70 °C | ±4 °C, A: ±2 °C, B: ±1 °C | ±4 °C, A: ±2 °C | Sensor datasheet, p. 3 |

The temperature limits are the sum of the three, so for an MCP9700 a reading may be 8.5 °C off and pass. That is
enough to catch a wrong part, equation or scale, and **not** enough to prove the sensor's accuracy. The test prints the
measured numbers, so a tighter judgement is possible from the log.

## Firmware

`mcp9700_bench_test` in [`examples/esp32`](../examples/esp32/README.md), built with ESP-IDF v5.5. Commit first: the
first log line carries the driver version and the commit, and a commit that ends in `-dirty` is no evidence.

```bash
cd examples/esp32
. $IDF_PATH/export.sh
idf.py -DAPP_TYPE=mcp9700_bench_test -DBUILD_TYPE=Release \
  -DAPP_SOURCE_FILE=mcp9700_bench_test.cpp menuconfig   # Component config, MCP970x: choose your part
idf.py build flash
idf.py monitor | tee bench.log                          # keep the whole file
```

The steps are in [`bench_test.hpp`](../examples/esp32/main/bench_test.hpp) and know nothing of ESP-IDF. The host test
`mcp9700_bench_test_check` runs the same steps against the sensor model: a good sensor passes all of them, and a slow
sensor, the wrong part, a sensor outside its accuracy, a supply that does not switch off and a fault wire without
contact each fail the right ones.

## Steps and results

Follow the `>>` lines on the console: do what the line says and press Enter, or type `s` to skip. A skipped step prints
`SKIP`, never `PASS`. The last line counts them; the run is good when it says `fail=0`.

```text
BENCH START driver=0.1.0 commit=<commit> part=MCP9700 target=esp32c6 idf=<version>
BENCH REQ-MCP9700-008 PASS hw Sleep: Ok, supply node 10 mV (< 200)
BENCH END pass=41 fail=0 skip=0
```

(An example of the form, from the host model.)

### Shown by a voltage, a time or a temperature (`hw`)

| Requirement | Step | Passes when | Observed | Result |
| --- | --- | --- | --- | --- |
| [003](verification.md#req-mcp9700-003) | Start with the sensor off; then record VOUT every 50 µs after power-on | Supply present; first conversion at least 2400 µs after power; VOUT within 20 mV of its final value by then (typical turn-on 800 µs, p. 4) | | not run |
| [005](verification.md#req-mcp9700-005) | Every reading call before the start and after `Sleep()` | `NotInitialized`, no port call, supply node below 200 mV | | not run |
| [006](verification.md#req-mcp9700-006) | A start with each fault below | Not initialised; supply node below 200 mV after it | | not run |
| [007](verification.md#req-mcp9700-007) | A start without sensor power, and with each fault below | `NoDevice` | | not run |
| [008](verification.md#req-mcp9700-008) | `Sleep()`, then a start and `Deinitialize()` | Supply node below 200 mV, 100 ms later | | not run |
| [012](verification.md#req-mcp9700-012) | Room, ice bath, warm water: sensor and reference together for 5 minutes, then type the reference | Difference within sensor + ADC + reference error | | not run |
| [014](verification.md#req-mcp9700-014) | Test wire to GND; then to the divider at 2.2 V | `OutputLow`; `OutputHigh` (skipped on an MCP9701, where 2.2 V is a valid 92 °C) | | not run |
| [015](verification.md#req-mcp9700-015) | Test wire to 3V3 | `Saturated` | | not run |
| [016](verification.md#req-mcp9700-016) | Test wire to the divider, its level changed between conversions | `Unstable` | | not run |
| [021](verification.md#req-mcp9700-021) | Multimeter on VOUT; type the millivolts | `ReadOutputMv()` within 50 mV: ADC 40, meter 10 | | not run |
| [043](verification.md#req-mcp9700-043) | A start with each fault | The log line names the failed check | | not run |

### Shown by the driver's calls on the target (`mcu`)

These run the driver's logic on the ESP32-C6 and count its port calls. They show that the target build behaves like the
host build; they say nothing about the sensor. A failing port call is simulated, because a working ADC does not fail on
request.

| Requirement | Passes when | Result |
| --- | --- | --- |
| [001](verification.md#req-mcp9700-001), [002](verification.md#req-mcp9700-002), [004](verification.md#req-mcp9700-004) | No port call from the constructor, an invalid configuration or a second start | not run |
| [009](verification.md#req-mcp9700-009) | `Sleep()` without `GpioSet()` says `Unsupported`, and a reading still works | not run |
| [010](verification.md#req-mcp9700-010) | A simulated failed switch-off is `Bus`; after another start and `Sleep()` the supply node is below 200 mV | not run |
| [011](verification.md#req-mcp9700-011) | One reading makes the configured number of conversions, far enough apart | not run |
| [018](verification.md#req-mcp9700-018), [019](verification.md#req-mcp9700-019), [020](verification.md#req-mcp9700-020) | A simulated failed conversion is `Bus` with a zero value, and the next reading works | not run |
| [022](verification.md#req-mcp9700-022) | A 5 °C offset moves the reading by 5 °C, within 1 °C of noise | not run |
| [023](verification.md#req-mcp9700-023), [024](verification.md#req-mcp9700-024) | One raw conversion, unscaled; the last one is returned, and 0 after a stop | not run |
| [033](verification.md#req-mcp9700-033) | The free heap is the same after a reading | not run |
| [041](verification.md#req-mcp9700-041) | The reading equals one worked out in floating point from the same conversions | not run |

## Discrepancies with the model

None known: nothing has been run. Two results are open questions rather than checks of the driver, because the datasheet
is silent: the output of a sensor without power (step 007) and the longest turn-on time (step 003). A FAIL there is a
finding about the sensor. Report it with the log; do not change the limit to make it pass.

## Not covered

| Requirement | Why hardware cannot show it | Proven by |
| --- | --- | --- |
| [013](verification.md#req-mcp9700-013), [029](verification.md#req-mcp9700-029) | The datasheet's numbers cannot be confirmed from one sensor | Host tests against a second copy of the datasheet values |
| [017](verification.md#req-mcp9700-017) | Two errors in one reading cannot be made on request | Host tests |
| [025](verification.md#req-mcp9700-025) | The whole range, -40 to +150 °C, needs a climate chamber; the rig has three points | Model at both ends of the accuracy band, every 5 °C |
| [026](verification.md#req-mcp9700-026), [027](verification.md#req-mcp9700-027), [028](verification.md#req-mcp9700-028), [030](verification.md#req-mcp9700-030), [037](verification.md#req-mcp9700-037), [039](verification.md#req-mcp9700-039), [042](verification.md#req-mcp9700-042) | Pure functions: the same inputs give the same result anywhere | Host tests and compile-time checks |
| [031](verification.md#req-mcp9700-031), [032](verification.md#req-mcp9700-032), [035](verification.md#req-mcp9700-035), [036](verification.md#req-mcp9700-036) | Properties of the source and the build | Compile-fail, build and version tests, fuzzing |
| [034](verification.md#req-mcp9700-034), [038](verification.md#req-mcp9700-038), [040](verification.md#req-mcp9700-040) | Fixed text, the same on every target | Host tests |

Also not covered: a floating input that rests at a plausible level (the driver cannot detect it, O-14 in
[Limitations](limitations.md)), long-term drift, supply ripple, radio interference, other ESP32 parts and other
converters.
