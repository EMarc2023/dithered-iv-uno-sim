# Plotting tools

Scripts that turn the simulation CSV data in `../plots/` (that is `test/plots/`) into figures. They only read CSV files. They do not run the simulations, so run the simulations in `../simulations/` first.

## `make_svg.py`

Writes 31 SVG figures into `../plots/`. It uses only the Python standard library (Python 3.10 or newer) and needs no extra install. It locates `../plots/` from its own path, so it works from any directory.

    python3 test/plotting-tools/make_svg.py      # from the repository root
    python3 make_svg.py                          # or from this folder

It reads these CSVs and writes these figures:

| CSV (written by) | SVG figures |
|---|---|
| `analog.csv` (`sim_analog`) | `analog_voltage`, `analog_counts`, `analog_error`, `ntc_current`, `ntc_calibration` |
| `supply.csv` (`sim_supply`) | `supply_current`, `supply_power` |
| `dither.csv` (`sim_dither`) | `dither_transfer`, `dither_error`, `dither_compare` |
| `dither_temperature.csv`, `dither_temperature_hot.csv`, `dither_temperature_range.csv` (`sim_dither_temperature`) | `dither_temperature_estimate`, `dither_temperature_estimate_hot`, `dither_temperature_resolution` |
| `inrush.csv` (`sim_transient_supply`) | `inrush_voltage`, `inrush_current` |
| `loadstep.csv` (`sim_transient_supply`) | `loadstep_dip` |
| `loadstep_summary.csv` (`sim_transient_supply`) | `loadstep_peak`, `loadstep_settle` |
| `thermal.csv` (`sim_thermal`) | `thermal_step`, `thermal_lag`, `thermal_selfheat` |
| `coupled.csv` (`sim_coupled`) | `coupled_rail`, `coupled_tmp36_stack`, `coupled_total` |
| `timer.csv` (`sim_timer`) | `timer_error` |
| `timer_sweep.csv` (`sim_timer`) | `timer_reach` |
| `battery.csv` (`sim_battery`) | `battery_life`, `battery_life_log` |
| `sampling.csv` (`sim_sampling`) | `sampling_interval`, `sampling_drift` |
| `sampling_hist.csv` (`sim_sampling`) | `sampling_hist` |

All CSVs must already exist, otherwise the script stops with a "file not found" error. The figures are plain SVG, so open them in a browser. The top-level `README.md` explains what each plot shows.

How it is organised:

- `lines()`, `bars()` and `grouped_bars()` draw the three chart types. `frame()` draws the axes and `ticks()` picks axis ticks.
- `main()` lists every figure: its CSV, title, axis labels and series. Add a plot by adding a call there.
- `PLOTS_DIR` is the module-level folder for both input and output. Tests point it at a temporary folder.

## `plots.gp`

An optional gnuplot script that draws PNG versions of only the analog and supply plots (`analog_voltage`, `analog_counts`, `analog_error`, `supply_current`, `supply_power`). It does not cover the dither, transient, thermal, coupled, timer, sampling or battery plots.

    cd test/plotting-tools
    gnuplot plots.gp

The paths in the script are relative (`../plots/...`), so run it from this folder. It needs gnuplot (`sudo apt install gnuplot`). It has not been run yet because gnuplot was not installed when it was written.

## Tests and checks

- `../unit/test_make_svg.py` tests the drawing helpers and runs the whole script on copies of the committed CSVs. It fails if the committed SVGs in `../plots/` differ from what the script produces, so after a change to a simulation or to `make_svg.py` you must regenerate and commit the figures.
- From the repository root: `make test-py` runs those tests, `make lint-py` runs ruff, and `make format-check` checks formatting.

## Related folders

- `../simulations/`: the programs that write the CSVs.
- `../plots/`: the CSVs (input) and the SVG or PNG figures (output).
