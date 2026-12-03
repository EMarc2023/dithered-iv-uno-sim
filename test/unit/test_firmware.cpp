// Behaviour tests for src/main.cpp, run unmodified against the mock hardware in test/mock/.
// The sketch is included on purpose: the tests run the firmware unmodified against the mocks.
#include "../../src/main.cpp"  // NOLINT(bugprone-suspicious-include)

#include "check.h"

float g_sensorC = 0;
SerialMock Serial;

namespace {

// Reset the fake clock and all observable output, then run setup() like a power-up.
void powerUp(int deviceCount = 1, float sensorC = 25.0f) {
  g_us = 0;
  g_deviceCount = deviceCount;
  g_sensorC = sensorC;
  Serial.out.clear();
  lcd.rows[0].clear();
  lcd.rows[1].clear();
  setup();
}

// Advance the clock to the next reading and run loop() once.
void nextReading(float sensorC) {
  g_sensorC = sensorC;
  Serial.out.clear();
  mock_advance_us(1000000);
  loop();
}

}  // namespace

TEST(setup_shows_startup_banner) {
  powerUp();
  CHECK_EQ_STR(lcd.rows[0], "Room temp sensor");
  CHECK_EQ_STR(lcd.rows[1], "Starting...     ");
}

TEST(setup_is_silent_when_sensor_found) {
  powerUp(1);
  CHECK(Serial.out.empty());
}

TEST(setup_reports_missing_sensor) {
  powerUp(0);
  CHECK(Serial.out.find("No DS18B20 found") != std::string::npos);
}

TEST(loop_does_not_read_before_interval) {
  powerUp();
  mock_advance_us(999000);  // 999 ms
  loop();
  CHECK(Serial.out.empty());
  CHECK_EQ_STR(lcd.rows[1], "Starting...     ");
}

TEST(loop_reads_exactly_at_interval) {
  powerUp();
  mock_advance_us(1000000);  // 1000 ms
  loop();
  CHECK_EQ_STR(Serial.out, "25.0 C / 77.0 F\n");
}

TEST(loop_reads_once_per_interval) {
  powerUp();
  nextReading(25.0f);
  Serial.out.clear();
  mock_advance_us(500000);
  loop();
  CHECK(Serial.out.empty());
  mock_advance_us(500000);
  loop();
  CHECK(!Serial.out.empty());
}

TEST(normal_reading_goes_to_serial_and_lcd) {
  powerUp();
  nextReading(25.0625f);
  CHECK_EQ_STR(Serial.out, "25.1 C / 77.1 F\n");
  CHECK_EQ_STR(lcd.rows[0], "Room temp       ");
  CHECK_EQ_STR(lcd.rows[1], "25.1 C  77.1 F  ");
}

TEST(negative_reading) {
  powerUp();
  nextReading(-5.5f);
  CHECK_EQ_STR(Serial.out, "-5.5 C / 22.1 F\n");
  CHECK_EQ_STR(lcd.rows[1], "-5.5 C  22.1 F  ");
}

TEST(zero_reading_is_valid) {
  powerUp();
  nextReading(0.0f);
  CHECK_EQ_STR(Serial.out, "0.0 C / 32.0 F\n");
  CHECK_EQ_STR(lcd.rows[1], "0.0 C  32.0 F   ");
}

TEST(hot_reading_fills_the_row) {
  powerUp();
  nextReading(100.25f);
  CHECK_EQ_STR(lcd.rows[1], "100.2 C  212.4 F");
}

TEST(sensor_range_extremes_fit_the_row) {
  powerUp();
  nextReading(-55.0f);
  CHECK_EQ_STR(lcd.rows[1], "-55.0 C  -67.0 F");
  nextReading(125.0f);
  CHECK_EQ_STR(lcd.rows[1], "125.0 C  257.0 F");
}

TEST(disconnected_sensor_shows_error) {
  powerUp();
  nextReading(-127.0f);
  CHECK_EQ_STR(Serial.out, "Sensor error\n");
  CHECK_EQ_STR(lcd.rows[0], "Room temp       ");
  CHECK_EQ_STR(lcd.rows[1], "Sensor error    ");
}

TEST(power_on_default_is_treated_as_error) {
  powerUp();
  nextReading(85.0f);
  CHECK_EQ_STR(Serial.out, "Sensor error\n");
  CHECK_EQ_STR(lcd.rows[1], "Sensor error    ");
}

TEST(recovers_after_sensor_error) {
  powerUp();
  nextReading(-127.0f);
  nextReading(22.5f);
  CHECK_EQ_STR(Serial.out, "22.5 C / 72.5 F\n");
  CHECK_EQ_STR(lcd.rows[1], "22.5 C  72.5 F  ");
}

TEST(shorter_text_overwrites_longer_text) {
  powerUp();
  nextReading(100.25f);
  nextReading(0.0f);  // shorter than the previous line: no leftover characters
  CHECK_EQ_STR(lcd.rows[1], "0.0 C  32.0 F   ");
}

TEST(first_conversion_is_ready_at_first_read) {
  // setup() requests a conversion; the 1 s interval is longer than the 750 ms 12-bit conversion time,
  // so the first read must return the real value, not the 85 C scratchpad default.
  powerUp(1, 30.0f);
  mock_advance_us(1000000);
  loop();
  CHECK_EQ_STR(Serial.out, "30.0 C / 86.0 F\n");
}

int main() { return runAllTests(); }
