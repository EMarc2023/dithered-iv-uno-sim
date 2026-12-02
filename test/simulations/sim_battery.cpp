// Duty-cycle battery life estimate. Pure arithmetic, no main.cpp, no mocks.
// The firmware does NOT sleep yet; this estimates what sleeping could give.
// Every value below is an assumption (or taken from sim_supply.cpp). Estimates, not measurements.
#include <cmath>
#include <cstdio>

#include "battery_model.h"
#include "supply_model.h"

// Battery (assumption: an example capacity)
const double BATTERY_MAH = 2000.0;
// From supply_model.h (shared with sim_supply.cpp), converted to mA
const double UNO_AWAKE_MA = supply::I_UNO * 1e3;        // whole Uno board, awake
const double LCD_LOGIC_MA = supply::I_LCD_LOGIC * 1e3;  // I2C LCD logic, draws awake and asleep
const double BACKLIGHT_MA = supply::I_LCD_BL * 1e3;     // backlight, only when on
// DS18B20 is neglected: 0.75 uA idle, 1 mA only while converting (under 2% of the awake current,
// and left out so that the no-sleep baseline is exactly 46.5 mA / 66.5 mA).
// Uno case (assumption): ATmega328P in power-down, but the regulator, USB chip and power LED keep
// drawing most of the board's current. Whole-board sleep current:
const double UNO_SLEEP_MA = 30.0;
// Bare ATmega328P case (assumptions, no Uno board):
const double BARE_AWAKE_MA = 10.0;   // chip running at 16 MHz, 5 V (typical datasheet order of magnitude)
const double BARE_SLEEP_MA = 0.006;  // power-down with the watchdog timer running as the wake-up source
// The LCD logic (and backlight if on) stays powered during sleep, so it is added to both states.
// Duty cycle (assumption): one reading per second, awake for AWAKE_MS of it.
const double PERIOD_MS = 1000.0;
const double AWAKE_MS = 100.0;  // headline case; the sweep covers 1% to 100% awake

double avg_mA(double awake_mA, double sleep_mA, double f, bool backlight) {
  return battery::averageMa(awake_mA, sleep_mA, f, LCD_LOGIC_MA, BACKLIGHT_MA, backlight);
}
double hours(double mA) { return battery::hours(BATTERY_MAH, mA); }

int main() {
  printf("Duty-cycle battery life (estimates from assumed currents, not measurements)\n");
  printf("Battery %.0f mAh (assumed example). Period %.0f ms, headline awake %.0f ms (f = %.2f)\n", BATTERY_MAH,
         PERIOD_MS, AWAKE_MS, AWAKE_MS / PERIOD_MS);
  printf("LCD logic %.1f mA and backlight %.1f mA stay on while asleep. DS18B20 neglected.\n", LCD_LOGIC_MA,
         BACKLIGHT_MA);
  printf("Uno board: awake %.1f mA (sim_supply), asleep %.1f mA (assumed: regulator, USB chip, LED)\n", UNO_AWAKE_MA,
         UNO_SLEEP_MA);
  printf(
      "Bare ATmega328P: awake %.1f mA (assumed, 16 MHz 5 V), asleep %.3f mA (assumed: power-down, watchdog "
      "running)\n\n",
      BARE_AWAKE_MA, BARE_SLEEP_MA);

  printf("Baseline, no sleep (f = 1):\n");
  for (int bl = 0; bl < 2; bl++) {
    double mA = avg_mA(UNO_AWAKE_MA, UNO_SLEEP_MA, 1.0, bl);
    printf("  Uno, backlight %-3s: %6.2f mA -> %6.1f h (%.1f days)\n", bl ? "on" : "off", mA, hours(mA),
           hours(mA) / 24);
  }
  printf("\n awake f |    Uno BL off          |    Uno BL on           |   bare BL off          |   bare BL on\n");
  printf(
      "         |   mA      hours   days |   mA      hours   days |   mA      hours   days |   mA      hours   days\n");

  FILE *csv = fopen("../plots/battery.csv", "w");
  if (!csv) {
    perror("../plots/battery.csv");
    return 1;
  }
  fprintf(csv,
          "f,uno_off_mA,uno_on_mA,bare_off_mA,bare_on_mA,uno_off_h,uno_on_h,bare_off_h,bare_on_h,"
          "log10_uno_off_h,log10_uno_on_h,log10_bare_off_h,log10_bare_on_h\n");
  for (int i = 1; i <= 100; i++) {
    double f = i / 100.0;
    const double mA[4] = {avg_mA(UNO_AWAKE_MA, UNO_SLEEP_MA, f, false), avg_mA(UNO_AWAKE_MA, UNO_SLEEP_MA, f, true),
                          avg_mA(BARE_AWAKE_MA, BARE_SLEEP_MA, f, false),
                          avg_mA(BARE_AWAKE_MA, BARE_SLEEP_MA, f, true)};
    fprintf(csv, "%.2f", f);
    for (int k = 0; k < 4; k++) fprintf(csv, ",%.4f", mA[k]);
    for (int k = 0; k < 4; k++) fprintf(csv, ",%.2f", hours(mA[k]));
    for (int k = 0; k < 4; k++) fprintf(csv, ",%.4f", std::log10(hours(mA[k])));
    fprintf(csv, "\n");
    if (i == 1 || i == 5 || i == 10 || i == 25 || i == 50 || i == 75 || i == 100) {
      printf("  %5.2f  |", f);
      for (int k = 0; k < 4; k++)
        printf(" %6.2f %8.1f %6.1f %s", mA[k], hours(mA[k]), hours(mA[k]) / 24, k < 3 ? "|" : "\n");
    }
  }
  fclose(csv);
  printf("\nwrote ../plots/battery.csv\n");
  return 0;
}
