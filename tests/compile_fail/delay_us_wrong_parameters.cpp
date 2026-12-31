// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file delay_us_wrong_parameters.cpp
 * @brief Must NOT compile: a DelayUs hook with other parameters is a mistake, and the message says
 * what the hook must be.
 *
 * EXPECT: the DelayUs hook must be
 */
// Verifies: REQ-MCP9700-032
#include "mcp9700.hpp"
#include "mock_mcp9700.hpp"

class NoArgumentPort : public mcp9700_test::MockPortBase<NoArgumentPort> {
public:
  void DelayUs() noexcept {}
};

int main() {
  NoArgumentPort port;
  mcp9700::MCP9700<NoArgumentPort> sensor(port);
  return static_cast<int>(sensor.EnsureInitialized().error);
}
