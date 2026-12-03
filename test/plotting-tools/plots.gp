# Run from test/plotting-tools/ after ../simulations/sim_analog and sim_supply:  gnuplot plots.gp
# Reads ../plots/analog.csv and ../plots/supply.csv, writes PNG files into ../plots/. (Not run yet: gnuplot was not installed in the authoring sandbox.)
set datafile separator ","
set key outside right
set grid
set terminal pngcairo size 900,540

set output "../plots/analog_voltage.png"
set title "Sensor output voltage vs temperature (modelled)"
set xlabel "Temperature (C)"; set ylabel "Voltage (V)"
plot "../plots/analog.csv" skip 1 u 1:2 w l t "TMP36", "" skip 1 u 1:5 w l t "LM35", "" skip 1 u 1:8 w l t "NTC 10k"

set output "../plots/analog_counts.png"
set title "ADC counts vs temperature (10-bit, 5 V ref, modelled)"
set ylabel "Counts (0-1023)"
plot "../plots/analog.csv" skip 1 u 1:3 w l t "TMP36", "" skip 1 u 1:6 w l t "LM35", "" skip 1 u 1:9 w l t "NTC 10k"

set output "../plots/analog_error.png"
set title "Quantisation error vs temperature (modelled)"
set ylabel "Recovered - true (C)"
plot "../plots/analog.csv" skip 1 u 1:4 w l t "TMP36", "" skip 1 u 1:7 w l t "LM35", "" skip 1 u 1:10 w l t "NTC 10k"

unset key; unset xlabel
set style fill solid 0.8
set boxwidth 0.6
set xtics 1
set output "../plots/supply_current.png"
set title "5 V rail current per case (modelled)"
set xlabel "Case number (see sim_supply table)"; set ylabel "Current (mA)"
plot "../plots/supply.csv" skip 1 u ($1+1):3 w boxes lc rgb "#3b7dd8"

set output "../plots/supply_power.png"
set title "Power at board rail per case (modelled)"
set ylabel "Power (mW)"
plot "../plots/supply.csv" skip 1 u ($1+1):6 w boxes lc rgb "#d8693b"
