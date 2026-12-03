// Modelled estimate of the 5 V rail: Uno + DS18B20 + I2C LCD. Not a measurement.
// Build: g++ -std=c++17 -Wall -o sim_supply sim_supply.cpp && ./sim_supply
#include <cstdio>
#include <filesystem>

#include "supply_model.h"

using namespace supply;

int main() {
  printf("MODELLED ESTIMATES, not measurements.\nAssumed values:\n");
  printf("  Source        %.2f V, series R %.2f ohm (cable + polyfuse)\n", V_SRC, R_SRC);
  printf("  Uno board     %.2f mA\n", I_UNO * 1e3);
  printf("  LCD logic     %.2f mA, backlight %.2f mA\n", I_LCD_LOGIC * 1e3, I_LCD_BL * 1e3);
  printf("  DS18B20       idle %.2f uA, converting %.2f mA\n", I_DS_IDLE * 1e6, I_DS_CONV * 1e3);
  printf("  Pull-up       %.1f k to 5 V; bus low at %.2f V draws %.3f mA\n\n", R_PULLUP / 1e3, V_BUS_LOW,
         (V_SRC - V_BUS_LOW) / R_PULLUP * 1e3);
  struct C {
    const char *name;
    bool bl, conv, low;
  };
  const C cs[] = {{"BL off, DS idle, bus high", 0, 0, 0}, {"BL on,  DS idle, bus high", 1, 0, 0},
                  {"BL off, DS conv, bus high", 0, 1, 0}, {"BL on,  DS conv, bus high", 1, 1, 0},
                  {"BL off, DS idle, bus low ", 0, 0, 1}, {"BL on,  DS conv, bus low ", 1, 1, 1}};
  printf("%-26s | %9s | %9s | %9s | %9s\n", "case", "I mA", "Vdrop mV", "Vrail V", "P mW");
  printf("---------------------------+-----------+-----------+-----------+----------\n");
  std::filesystem::create_directories("../plots");
  FILE *f = fopen("../plots/supply.csv", "w");
  if (!f) {
    perror("../plots/supply.csv");
    return 1;
  }
  fprintf(f, "case,label,I_mA,Vdrop_mV,Vrail_V,P_mW\n");
  int k = 0;
  for (const auto &c : cs) {
    double i = boardCurrent(c.bl, c.conv, c.low);
    double vd = i * R_SRC, v = V_SRC - vd;
    printf("%-26s | %9.3f | %9.2f | %9.4f | %9.2f\n", c.name, i * 1e3, vd * 1e3, v, v * i * 1e3);
    fprintf(f, "%d,case %d,%.4f,%.3f,%.5f,%.3f\n", k, k + 1, i * 1e3, vd * 1e3, v, v * i * 1e3);
    k++;
  }
  fclose(f);
  printf("(P = power delivered at the board rail, Vrail * I)\nWrote ../plots/supply.csv\n");
}
