// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file log_wrong_parameters.cpp
 * @brief Must NOT compile: a Log hook with other parameters is a mistake, not "no hook". A port
 * accepted like that would lose every log line.
 *
 * EXPECT: Log hook must be
 */
// Verifies: REQ-MCP9700-032
#include "mcp9700.hpp"
#include "mock_mcp9700.hpp"

class TextLogPort : public mcp9700_test::MockPortBase<TextLogPort> {
public:
  void DelayUs(uint32_t us) noexcept {
    (void)us;
  }
  void Log(const char* message) noexcept {
    (void)message;
  }
};

int main() {
  TextLogPort port;
  mcp9700::MCP9700<TextLogPort> sensor(port);
  return static_cast<int>(sensor.EnsureInitialized().error);
}
