// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_kconfig.cpp
 * @brief KconfigDefaults(): Config{} without Kconfig, the menuconfig values
 * with it (KCONFIG_SET).
 */
#include "mcp9700_kconfig.hpp"
#include "test_harness.hpp"

namespace {
/// `KconfigDefaults()` called at run time, so that the coverage report sees it.
mcp9700::Config Defaults() {
  mcp9700::Config (*const volatile make)() noexcept = &mcp9700::KconfigDefaults;
  return make();
}
} // namespace

#if defined(KCONFIG_SET)
// Verifies: REQ-MCP9700-031
TEST_CASE("Kconfig values reach the Config, and the result validates") {
  const mcp9700::Config c = Defaults();
  CHECK_EQ(c.channel, 2);
  CHECK_EQ(c.samples, 16);
  CHECK(c.variant == mcp9700::Variant::Custom);
  CHECK_EQ(c.custom.v0_mv, 750U);
  CHECK_EQ(c.custom.tc_uv_per_c, 10'000U);
  CHECK_EQ(c.custom.min_mc, -40'000);
  CHECK_EQ(c.custom.max_mc, 125'000);
  CHECK_EQ(c.custom.accuracy_min_mc, -2000);
  CHECK_EQ(c.custom.accuracy_max_mc, 3000);
  CHECK_EQ(c.adc_full_scale_mv, 3100U);
  CHECK_EQ(c.sample_interval_us, 50U);
  CHECK_EQ(c.offset_cal_mc, -500);
  CHECK(mcp9700::Validate(c) == mcp9700::Error::Ok);
}
#elif defined(KCONFIG_HIGH)
// Verifies: REQ-MCP9700-031
TEST_CASE("The MCP9700B with the High option from Kconfig") {
  const mcp9700::Config c = Defaults();
  CHECK(c.variant == mcp9700::Variant::Mcp9700B);
  CHECK(c.range == mcp9700::TemperatureClass::High);
  CHECK(mcp9700::Validate(c) == mcp9700::Error::Ok);
}
#elif defined(KCONFIG_9701A)
// Verifies: REQ-MCP9700-031
TEST_CASE("Each variant symbol selects its variant") {
  CHECK(Defaults().variant == mcp9700::Variant::Mcp9701A);
  CHECK(mcp9700::Validate(Defaults()) == mcp9700::Error::Ok);
}
#elif defined(KCONFIG_9701) || defined(KCONFIG_9700A)
// Verifies: REQ-MCP9700-031
TEST_CASE("Each variant symbol selects its variant (second set)") {
#if defined(KCONFIG_9701)
  CHECK(Defaults().variant == mcp9700::Variant::Mcp9701);
#else
  CHECK(Defaults().variant == mcp9700::Variant::Mcp9700A);
#endif
}
#else
// Verifies: REQ-MCP9700-031
TEST_CASE("Without Kconfig, KconfigDefaults() equals Config{}") {
  const mcp9700::Config c = Defaults();
  constexpr mcp9700::Config kD{};
  CHECK_EQ(c.channel, kD.channel);
  CHECK(c.variant == kD.variant);
  CHECK(c.range == kD.range);
  CHECK_EQ(c.adc_full_scale_mv, kD.adc_full_scale_mv);
  CHECK_EQ(c.samples, kD.samples);
  CHECK_EQ(c.sample_interval_us, kD.sample_interval_us);
  CHECK_EQ(c.offset_cal_mc, kD.offset_cal_mc);
  CHECK_EQ(c.custom.tc_uv_per_c, kD.custom.tc_uv_per_c);
}
#endif
