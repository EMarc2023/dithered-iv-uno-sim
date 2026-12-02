// Shared 5 V supply assumptions for Uno + DS18B20 + I2C LCD. All values are assumptions (datasheet-typical,
// rounded), not measurements. Used by sim_supply, sim_battery, sim_coupled and sim_transient_supply.
#pragma once

namespace supply {

inline constexpr double V_SRC = 5.00;   // V, USB source open-circuit voltage
inline constexpr double R_SRC = 1.0;    // ohm, USB cable (0.5) + polyfuse (0.5), assumed
inline constexpr double I_UNO = 45e-3;  // A, Uno R3 board: ATmega328P ~15 mA at 16 MHz + regulator, LED, USB chip
inline constexpr double I_LCD_LOGIC = 1.5e-3;  // A, HD44780 + PCF8574 backpack, backlight off
inline constexpr double I_LCD_BL = 20e-3;      // A, backlight LED with typical backpack resistor
inline constexpr double I_DS_IDLE = 0.75e-6;   // A, DS18B20 standby, typ 750 nA
inline constexpr double I_DS_CONV = 1.0e-3;    // A, DS18B20 active during conversion, typ 1 mA
inline constexpr double R_PULLUP = 4.7e3;      // ohm, data line pull-up to 5 V
inline constexpr double V_BUS_LOW = 0.0;       // V, bus held low (driver Vol ~0.4 V ignored for simplicity)
inline constexpr double V_ENABLE = 3.5;        // V, rail level at which the board starts drawing current

// Total current drawn from the 5 V rail, in A, for one operating state.
inline double boardCurrent(bool backlightOn, bool dsConverting, bool busLow) {
  return I_UNO + I_LCD_LOGIC + (backlightOn ? I_LCD_BL : 0) + (dsConverting ? I_DS_CONV : I_DS_IDLE) +
         (busLow ? (V_SRC - V_BUS_LOW) / R_PULLUP : 0);
}

}  // namespace supply
