// Unit tests for src/temperature.h (pure logic, no hardware).
#include "../../src/temperature.h"

#include "check.h"

using namespace temperature;

TEST(sensor_error_detects_disconnected) { CHECK(isSensorError(-127.0f)); }

TEST(sensor_error_detects_power_on_default) { CHECK(isSensorError(85.0f)); }

TEST(sensor_error_accepts_normal_readings) {
  const float good[] = {25.0625f, 0.0f, -5.5f, 100.25f, -55.0f, 125.0f, 20.0f};
  for (float c : good) CHECK(!isSensorError(c));
}

TEST(sensor_error_only_matches_exact_sentinels) {
  // One 12-bit step (0.0625 C) either side of 85 C is a real reading.
  CHECK(!isSensorError(84.9375f));
  CHECK(!isSensorError(85.0625f));
  CHECK(!isSensorError(-126.9375f));
}

TEST(fahrenheit_reference_points) {
  CHECK_NEAR(celsiusToFahrenheit(0.0f), 32.0, 1e-4);
  CHECK_NEAR(celsiusToFahrenheit(100.0f), 212.0, 1e-4);
  CHECK_NEAR(celsiusToFahrenheit(-40.0f), -40.0, 1e-4);  // scales cross at -40
  CHECK_NEAR(celsiusToFahrenheit(37.0f), 98.6, 1e-3);
}

TEST(fahrenheit_is_monotonic) {
  float prev = celsiusToFahrenheit(-55.0f);
  for (int c = -54; c <= 125; c++) {
    const float f = celsiusToFahrenheit(static_cast<float>(c));
    CHECK(f > prev);
    prev = f;
  }
}

TEST(pad_line_pads_short_text) {
  char buf[17];
  padLine(buf, sizeof(buf), "Hi");
  CHECK_EQ_STR(buf, "Hi              ");
  CHECK(strlen(buf) == 16);
}

TEST(pad_line_keeps_exact_width_text) {
  char buf[17];
  padLine(buf, sizeof(buf), "Room temp sensor");
  CHECK_EQ_STR(buf, "Room temp sensor");
}

TEST(pad_line_truncates_long_text) {
  char buf[17];
  padLine(buf, sizeof(buf), "This text is longer than the display");
  CHECK_EQ_STR(buf, "This text is lon");
  CHECK(strlen(buf) == 16);
}

TEST(pad_line_empty_text_gives_spaces) {
  char buf[17];
  padLine(buf, sizeof(buf), "");
  CHECK_EQ_STR(buf, "                ");
}

TEST(pad_line_size_zero_writes_nothing) {
  char buf[4] = {'x', 'y', 'z', '\0'};
  padLine(buf, 0, "abc");
  CHECK_EQ_STR(buf, "xyz");
}

TEST(pad_line_size_one_gives_empty_string) {
  char buf[2] = {'x', 'y'};
  padLine(buf, 1, "abc");
  CHECK(buf[0] == '\0');
  CHECK(buf[1] == 'y');
}

TEST(format_reading_layout) {
  char line[17];
  formatReading(line, sizeof(line), "25.1", "77.1");
  CHECK_EQ_STR(line, "25.1 C  77.1 F");
}

TEST(format_reading_fits_sensor_range_extremes) {
  // The DS18B20 range is -55 to 125 C. Both extremes must fit the 16-character LCD row.
  char line[17];
  formatReading(line, sizeof(line), "-55.0", "-67.0");
  CHECK_EQ_STR(line, "-55.0 C  -67.0 F");
  formatReading(line, sizeof(line), "125.0", "257.0");
  CHECK_EQ_STR(line, "125.0 C  257.0 F");
}

TEST(format_reading_truncates_instead_of_overflowing) {
  char line[8];
  formatReading(line, sizeof(line), "125.0", "257.0");
  CHECK_EQ_STR(line, "125.0 C");
}

int main() { return runAllTests(); }
