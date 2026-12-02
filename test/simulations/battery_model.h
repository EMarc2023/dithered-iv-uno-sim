// Duty-cycle battery life arithmetic. Inputs are assumed currents, so results are estimates, not measurements.
#pragma once

namespace battery {

// Average current in mA for a duty cycle: the MCU is awake for fraction f of each period and asleep for the rest.
// The LCD logic (and the backlight, if on) stays powered in both states, so it is added on top.
inline double averageMa(double awakeMa, double sleepMa, double f, double lcdLogicMa, double backlightMa,
                        bool backlightOn) {
  const double lcd = lcdLogicMa + (backlightOn ? backlightMa : 0.0);
  return f * awakeMa + (1.0 - f) * sleepMa + lcd;
}

// Battery life in hours for a capacity in mAh and an average current in mA.
inline double hours(double capacityMah, double ma) { return capacityMah / ma; }

}  // namespace battery
