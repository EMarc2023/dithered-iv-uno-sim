// Modeled estimate of the 5 V rail: Uno + DS18B20 + I2C LCD. Not a measurement.
// Build: g++ -std=c++17 -Wall -o sim_supply sim_supply.cpp && ./sim_supply
#include <cstdio>
#include <filesystem>

// Assumed values (datasheet-typical, rounded)
const double V_SRC      = 5.00;     // V, USB source open-circuit voltage
const double R_SRC      = 1.0;      // ohm, USB cable (0.5) + polyfuse (0.5), assumed
const double I_UNO      = 45e-3;    // A, Uno R3 board: ATmega328P ~15 mA at 16 MHz + regulator, LED, USB chip
const double I_LCD_LOGIC= 1.5e-3;   // A, HD44780 + PCF8574 backpack, backlight off
const double I_LCD_BL   = 20e-3;    // A, backlight LED with typical backpack resistor
const double I_DS_IDLE  = 0.75e-6;  // A, DS18B20 standby, typ 750 nA
const double I_DS_CONV  = 1.0e-3;   // A, DS18B20 active during conversion, typ 1 mA
const double R_PULLUP   = 4.7e3;    // ohm, data line pull-up to 5 V
const double V_BUS_LOW  = 0.0;      // V, bus held low (driver Vol ~0.4 V ignored for simplicity)

int main() {
  printf("MODELED ESTIMATES, not measurements.\nAssumed values:\n");
  printf("  Source        %.2f V, series R %.2f ohm (cable + polyfuse)\n", V_SRC, R_SRC);
  printf("  Uno board     %.2f mA\n", I_UNO * 1e3);
  printf("  LCD logic     %.2f mA, backlight %.2f mA\n", I_LCD_LOGIC * 1e3, I_LCD_BL * 1e3);
  printf("  DS18B20       idle %.2f uA, converting %.2f mA\n", I_DS_IDLE * 1e6, I_DS_CONV * 1e3);
  printf("  Pull-up       %.1f k to 5 V; bus low at %.2f V draws %.3f mA\n\n",
         R_PULLUP / 1e3, V_BUS_LOW, (V_SRC - V_BUS_LOW) / R_PULLUP * 1e3);
  struct C { const char *name; bool bl, conv, low; };
  C cs[] = {{"BL off, DS idle, bus high", 0, 0, 0}, {"BL on,  DS idle, bus high", 1, 0, 0},
            {"BL off, DS conv, bus high", 0, 1, 0}, {"BL on,  DS conv, bus high", 1, 1, 0},
            {"BL off, DS idle, bus low ", 0, 0, 1}, {"BL on,  DS conv, bus low ", 1, 1, 1}};
  printf("%-26s | %9s | %9s | %9s | %9s\n", "case", "I mA", "Vdrop mV", "Vrail V", "P mW");
  printf("---------------------------+-----------+-----------+-----------+----------\n");
  std::filesystem::create_directories("plots");
  FILE *f = fopen("plots/supply.csv", "w");
  if (!f) { perror("plots/supply.csv"); return 1; }
  fprintf(f, "case,label,I_mA,Vdrop_mV,Vrail_V,P_mW\n");
  int k = 0;
  for (auto &c : cs) {
    double i = I_UNO + I_LCD_LOGIC + (c.bl ? I_LCD_BL : 0) + (c.conv ? I_DS_CONV : I_DS_IDLE) +
               (c.low ? (V_SRC - V_BUS_LOW) / R_PULLUP : 0);
    double vd = i * R_SRC, v = V_SRC - vd;
    printf("%-26s | %9.3f | %9.2f | %9.4f | %9.2f\n", c.name, i * 1e3, vd * 1e3, v, v * i * 1e3);
    fprintf(f, "%d,case %d,%.4f,%.3f,%.5f,%.3f\n", k, k + 1, i * 1e3, vd * 1e3, v, v * i * 1e3);
    k++;
  }
  fclose(f);
  printf("(P = power delivered at the board rail, Vrail * I)\nWrote plots/supply.csv\n");
}
