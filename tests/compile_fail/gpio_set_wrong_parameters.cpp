// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file gpio_set_wrong_parameters.cpp
 * @brief Must NOT compile: a GpioSet hook with other parameters is a mistake, not "no hook". A port
 * accepted like that would never drive the sensor's supply pin.
 *
 * EXPECT: GpioSet hook must be
 */
// Verifies: REQ-MCP9700-032
#include "mcp9700.hpp"
#include "mock_mcp9700.hpp"

class OnOffPort : public mcp9700_test::MockPortBase<OnOffPort> {
public:
  void DelayUs(uint32_t us) noexcept {
    (void)us;
  }
  bool GpioSet(bool on) noexcept {
    return on;
  }
};

int main() {
  OnOffPort port;
  mcp9700::MCP9700<OnOffPort> sensor(port);
  return static_cast<int>(sensor.EnsureInitialized().error);
}
