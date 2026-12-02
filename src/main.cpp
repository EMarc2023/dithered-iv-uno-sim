// Room temperature sensor: DS18B20 -> Arduino Uno -> 16x2 I2C LCD + Serial.
#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "temperature.h"

constexpr uint8_t ONE_WIRE_PIN = 2;    // DS18B20 data pin
constexpr uint8_t LCD_ADDRESS = 0x27;  // try 0x3F if the LCD stays blank
constexpr uint8_t LCD_COLS = 16;
constexpr uint8_t LCD_ROWS = 2;
constexpr uint8_t SENSOR_RESOLUTION = 12;  // bits: 0.0625 C steps, ~750 ms conversion
constexpr unsigned long READ_INTERVAL_MS = 1000;

OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature sensors(&oneWire);
LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLS, LCD_ROWS);

unsigned long lastRead = 0;

// Print a line padded to the full LCD width so old characters are cleared.
static void lcdLine(uint8_t row, const char *text) {
  char buf[LCD_COLS + 1];
  temperature::padLine(buf, sizeof(buf), text);
  lcd.setCursor(0, row);
  lcd.print(buf);
}

void setup() {
  Serial.begin(9600);
  lcd.init();
  lcd.backlight();
  lcdLine(0, "Room temp sensor");
  lcdLine(1, "Starting...");

  sensors.begin();
  sensors.setResolution(SENSOR_RESOLUTION);
  sensors.setWaitForConversion(false);  // don't block loop() during conversion
  sensors.requestTemperatures();
  lastRead = millis();

  if (sensors.getDeviceCount() == 0) {
    Serial.println(F("No DS18B20 found. Check wiring and pull-up resistor."));
  }
}

void loop() {
  if (millis() - lastRead < READ_INTERVAL_MS) return;
  lastRead = millis();

  float c = sensors.getTempCByIndex(0);  // result of the previous request
  sensors.requestTemperatures();         // start the next conversion

  if (temperature::isSensorError(c)) {
    // Disconnected (-127 C) or the 85.0 C power-on default, returned if no conversion finished.
    Serial.println(F("Sensor error"));
    lcdLine(0, "Room temp");
    lcdLine(1, "Sensor error");
    return;
  }

  float f = temperature::celsiusToFahrenheit(c);

  char cStr[10], fStr[10], line[LCD_COLS + 1];
  dtostrf(c, 1, 1, cStr);
  dtostrf(f, 1, 1, fStr);

  Serial.print(cStr);
  Serial.print(F(" C / "));
  Serial.print(fStr);
  Serial.println(F(" F"));

  lcdLine(0, "Room temp");
  temperature::formatReading(line, sizeof(line), cStr, fStr);
  lcdLine(1, line);
}
