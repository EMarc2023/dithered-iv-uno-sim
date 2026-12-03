#!/usr/bin/env python3
"""Make SVG plots from ../plots/*.csv (stdlib only). Run after the simulations; works from any directory."""

import csv
import math
from pathlib import Path

W, H, L, R, T, B = 800, 480, 70, 150, 40, 55
# CSV inputs and SVG outputs both live in test/plots/, next to this folder. Tests point this elsewhere.
PLOTS_DIR = Path(__file__).resolve().parents[1] / "plots"
COL = ["#1f77b4", "#d62728", "#2ca02c", "#ff7f0e", "#9467bd", "#7f7f7f"]


def rows(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def ticks(lo, hi, n=6):
    span = hi - lo or 1.0
    step = 10 ** (len(str(int(span))) - 1) if span >= 1 else 0.1
    if span < 0.5:  # small ranges (e.g. rail voltage): start from the power of ten just below the span
        step = 10 ** math.floor(math.log10(span))
    for m in (1, 2, 5, 10, 0.5, 0.2):
        if span / (step * m) <= n:
            step *= m
            break
    v = (lo // step) * step
    out = []
    while v <= hi + 1e-9:
        if v >= lo - 1e-9:
            out.append(v)
        v += step
    return out


def frame(title, xl, yl, xlo, xhi, ylo, yhi, xt, yt):

    def sx(x):
        return L + (x - xlo) / (xhi - xlo) * (W - L - R)

    def sy(y):
        return H - B - (y - ylo) / (yhi - ylo) * (H - T - B)

    s = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
        'font-family="sans-serif" font-size="12">',
        f'<rect width="{W}" height="{H}" fill="white"/>',
        f'<text x="{W / 2}" y="22" text-anchor="middle" font-size="15">{title}</text>',
        f'<text x="{(L + W - R) / 2}" y="{H - 12}" text-anchor="middle">{xl}</text>',
        f'<text transform="translate(16,{(T + H - B) / 2}) rotate(-90)" text-anchor="middle">{yl}</text>',
    ]
    for x in xt:
        s.append(
            f'<line x1="{sx(x):.1f}" y1="{T}" x2="{sx(x):.1f}" y2="{H - B}" stroke="#ddd"/>'
            f'<text x="{sx(x):.1f}" y="{H - B + 16}" text-anchor="middle">{x:g}</text>'
        )
    for y in yt:
        s.append(
            f'<line x1="{L}" y1="{sy(y):.1f}" x2="{W - R}" y2="{sy(y):.1f}" stroke="#ddd"/>'
            f'<text x="{L - 6}" y="{sy(y) + 4:.1f}" text-anchor="end">{y:g}</text>'
        )
    s.append(f'<rect x="{L}" y="{T}" width="{W - L - R}" height="{H - T - B}" fill="none" stroke="black"/>')
    return s, sx, sy


def lines(name, title, yl, data, xcol, series, xl="Temperature (C)", dots=False):
    xs = [float(r[xcol]) for r in data]
    ys = [float(r[c]) for _, c in series for r in data]
    ylo, yhi = min(ys), max(ys)
    pad = (yhi - ylo) * 0.05 or 0.5
    ylo, yhi = ylo - pad, yhi + pad
    s, sx, sy = frame(title, xl, yl, min(xs), max(xs), ylo, yhi, ticks(min(xs), max(xs), 8), ticks(ylo, yhi))
    for i, (lab, c) in enumerate(series):
        pts = " ".join(f"{sx(float(r[xcol])):.1f},{sy(float(r[c])):.1f}" for r in data)
        s.append(f'<polyline points="{pts}" fill="none" stroke="{COL[i]}" stroke-width="1.6"/>')
        y = T + 14 + 18 * i
        s.append(
            f'<line x1="{W - R + 12}" y1="{y - 4}" x2="{W - R + 34}" y2="{y - 4}" stroke="{COL[i]}" stroke-width="2"/>'
            f'<text x="{W - R + 40}" y="{y}">{lab}</text>'
        )
    save(name, s)


def bars(name, title, yl, data, col, color, xl="Case number (see sim_supply table)"):
    vals = [float(r[col]) for r in data]
    yhi = max(vals) * 1.1
    n = len(vals)
    s, sx, sy = frame(title, xl, yl, 0.5, n + 0.5, 0, yhi, range(1, n + 1), ticks(0, yhi))
    for i, v in enumerate(vals):
        s.append(
            f'<rect x="{sx(i + 0.7):.1f}" y="{sy(v):.1f}" width="{sx(i + 1.3) - sx(i + 0.7):.1f}" '
            f'height="{sy(0) - sy(v):.1f}" fill="{color}"/>'
        )
        s.append(f'<text x="{sx(i + 1):.1f}" y="{sy(v) - 4:.1f}" text-anchor="middle">{v:g}</text>')
    save(name, s)


def save(name, s):
    s.append("</svg>")
    path = PLOTS_DIR / f"{name}.svg"
    with open(path, "w") as f:
        f.write("\n".join(s) + "\n")
    print("wrote", path)


def grouped_bars(name, title, xl, yl, data, xcol, series):
    yhi = max(float(r[c]) for r in data for _, c in series) * 1.1 or 1.0
    xlo, xhi = float(data[0][xcol]), float(data[-1][xcol])
    step = float(data[1][xcol]) - xlo
    s, sx, sy = frame(title, xl, yl, xlo - step, xhi + step, 0, yhi, ticks(xlo, xhi, 8), ticks(0, yhi))
    k = len(series)
    bw = (sx(xlo + step) - sx(xlo)) * 0.9 / k
    for j, (lab, c) in enumerate(series):
        for r in data:
            x0 = sx(float(r[xcol])) - bw * k / 2 + j * bw
            v = float(r[c])
            if v > 0:
                s.append(
                    f'<rect x="{x0:.1f}" y="{sy(v):.1f}" width="{bw:.1f}" height="{sy(0) - sy(v):.1f}" '
                    f'fill="{COL[j]}" fill-opacity="0.75"/>'
                )
        y = T + 14 + 18 * j
        s.append(
            f'<rect x="{W - R + 12}" y="{y - 10}" width="22" height="10" fill="{COL[j]}" fill-opacity="0.75"/>'
            f'<text x="{W - R + 40}" y="{y}">{lab}</text>'
        )
    save(name, s)


def main():
    a = rows(PLOTS_DIR / "analog.csv")
    for key, title, yl, cols in [
        (
            "analog_voltage",
            "Sensor output voltage vs temperature (modelled)",
            "Voltage (V)",
            ("tmp36_V", "lm35_V", "ntc_V"),
        ),
        (
            "analog_counts",
            "ADC counts vs temperature (10-bit, 5 V ref, modelled)",
            "Counts (0-1023)",
            ("tmp36_cnt", "lm35_cnt", "ntc_cnt"),
        ),
        (
            "analog_error",
            "Quantisation error vs temperature (modelled)",
            "Recovered - true (C)",
            ("tmp36_err_C", "lm35_err_C", "ntc_err_C"),
        ),
    ]:
        lines(key, title, yl, a, "T_C", list(zip(["TMP36", "LM35", "NTC 10k"], cols, strict=True)))
    lines(
        "ntc_current",
        "NTC divider current vs temperature (modelled)",
        "Current (uA)",
        a,
        "T_C",
        [("NTC 10k", "ntc_I_uA")],
    )
    # Calibration curve: recovered temperature against the voltage at A0 (the table the firmware would use)
    a_sorted = sorted(a, key=lambda r: float(r["ntc_V"]))
    lines(
        "ntc_calibration",
        "NTC calibration curve: temperature vs A0 voltage (modelled)",
        "Temperature (C)",
        a_sorted,
        "ntc_V",
        [("True T", "T_C")],
        xl="Voltage at A0 (V)",
    )
    sp = rows(PLOTS_DIR / "supply.csv")
    bars("supply_current", "5 V rail current per case (modelled)", "Current (mA)", sp, "I_mA", "#3b7dd8")
    bars("supply_power", "Power at board rail per case (modelled)", "Power (mW)", sp, "P_mW", "#d8693b")

    d = rows(PLOTS_DIR / "dither.csv")
    lines(
        "dither_transfer",
        "ADC transfer characteristic, zoom (modelled, N=64)",
        "Output (counts)",
        d,
        "V_mV",
        [("Ideal", "ideal_cnt"), ("Single, no dither", "single_cnt"), ("Avg, dithered", "avg_dither_cnt")],
        xl="Input voltage (mV)",
    )
    lines(
        "dither_error",
        "Quantisation error vs input, zoom (modelled, N=64)",
        "Recovered - true (LSB)",
        d,
        "V_mV",
        [
            ("Single, no dither", "single_err_LSB"),
            ("Avg, no dither", "avg_err_LSB"),
            ("Avg, dithered", "avg_dither_err_LSB"),
        ],
        xl="Input voltage (mV)",
    )
    lines(
        "dither_compare",
        "Dither vs no dither: error vs input, zoom (modelled, N=64)",
        "Recovered - true (LSB)",
        d,
        "V_mV",
        [("No dither, avg", "avg_err_LSB"), ("Dither, avg", "avg_dither_err_LSB")],
        xl="Input voltage (mV)",
    )

    # ---- dithering seen as a temperature estimate (sim_dither_temperature) ----
    for stem, csv_name, window in (
        ("dither_temperature_estimate", "dither_temperature.csv", "25.0 to 25.5 C"),
        ("dither_temperature_estimate_hot", "dither_temperature_hot.csv", "84 to 86 C"),
    ):
        lines(
            stem,
            f"Estimated vs true temperature, {window} (modelled NTC, N=64)",
            "Estimated temperature (C)",
            rows(PLOTS_DIR / csv_name),
            "T_true_C",
            [("Ideal", "T_true_C"), ("No dither", "T_nodither_C"), ("Dither + 64", "T_dither_C")],
            xl="True (modelled) temperature (C)",
        )
    lines(
        "dither_temperature_resolution",
        "Temperature error over one ADC step vs temperature (modelled NTC)",
        "Error (C)",
        rows(PLOTS_DIR / "dither_temperature_range.csv"),
        "T_C",
        [
            ("One ADC code", "C_per_code"),
            ("RMS, no dither", "rms_nodither_C"),
            ("RMS, dither + 64", "rms_dither_C"),
        ],
        xl="True (modelled) temperature (C)",
    )

    # ---- transient / thermal / coupled models (sim_transient_supply, sim_thermal, sim_coupled) ----
    ir = rows(PLOTS_DIR / "inrush.csv")
    lines(
        "inrush_voltage",
        "Power-up: board rail voltage (modelled RLC)",
        "Rail voltage (V)",
        ir,
        "t_us",
        [("No load", "v_noload_V"), ("With load", "v_load_V")],
        xl="Time (us)",
    )
    lines(
        "inrush_current",
        "Power-up: inductor (cable) current (modelled RLC)",
        "Current (mA)",
        ir,
        "t_us",
        [("No load", "i_noload_mA"), ("With load", "i_load_mA")],
        xl="Time (us)",
    )
    ls = rows(PLOTS_DIR / "loadstep.csv")
    lines(
        "loadstep_dip",
        "Rail response to +20 mA backlight step at 50 us (modelled)",
        "Rail change (mV)",
        ls,
        "t_us",
        [("100 nF", "dv_100nF_mV"), ("10 uF", "dv_10uF_mV"), ("100 uF, ESR 0.3", "dv_100uF_mV")],
        xl="Time (us)",
    )
    lsum = rows(PLOTS_DIR / "loadstep_summary.csv")
    capx = "Capacitor: 1 = 100 nF ceramic, 2 = 10 uF ceramic, 3 = 100 uF electrolytic"
    bars(
        "loadstep_peak",
        "Peak rail dip for +20 mA step (modelled)",
        "Peak dip (mV)",
        lsum,
        "dip_BL_mV",
        "#3b7dd8",
        xl=capx,
    )
    bars(
        "loadstep_settle",
        "Settling time after +20 mA step (modelled)",
        "Settle to within 5% (us)",
        lsum,
        "settle_BL_us",
        "#d8693b",
        xl=capx,
    )
    th = rows(PLOTS_DIR / "thermal.csv")
    lines(
        "thermal_step",
        "Room 20 to 30 C step: true vs DS18B20 reading (modelled)",
        "Temperature (C)",
        th,
        "t_s",
        [("Room air", "T_air_C"), ("Bare TO-92", "bare_C"), ("Probe", "probe_C")],
        xl="Time (s)",
    )
    lines(
        "thermal_lag",
        "Thermal lag: air minus die, no self-heating (modelled)",
        "Lag (C)",
        th,
        "t_s",
        [("Bare TO-92", "lag_bare_C"), ("Probe", "lag_probe_C")],
        xl="Time (s)",
    )
    lines(
        "thermal_selfheat",
        "Self-heating offset (5 mW, 75% duty, modelled)",
        "Die rise (C)",
        th,
        "t_s",
        [("Bare TO-92", "sh_bare_C"), ("Probe", "sh_probe_C")],
        xl="Time (s)",
    )
    cp = rows(PLOTS_DIR / "coupled.csv")
    lines(
        "coupled_rail",
        "Coupled model: rail at each reading (modelled)",
        "Rail voltage (V)",
        cp,
        "t_s",
        [("Rail", "rail_V")],
        xl="Time (s)",
    )
    lines(
        "coupled_tmp36_stack",
        "Coupled model: TMP36 error contributions (modelled)",
        "Error (C)",
        cp,
        "t_s",
        [
            ("Total", "tmp36_total_C"),
            ("Thermal lag", "tmp36_lag_C"),
            ("Self-heating", "tmp36_selfheat_C"),
            ("Vref droop", "tmp36_ref_C"),
            ("ADC + dither", "tmp36_adc_C"),
        ],
        xl="Time (s)",
    )
    lines(
        "coupled_total",
        "Coupled model: total reading error per sensor (modelled)",
        "Reading - air (C)",
        cp,
        "t_s",
        [("DS18B20", "ds_total_C"), ("TMP36", "tmp36_total_C"), ("NTC ratiometric", "ntc_total_C")],
        xl="Time (s)",
    )

    # ---- timer arithmetic and polling-vs-interrupt models (sim_timer, sim_sampling) ----
    tm = rows(PLOTS_DIR / "timer.csv")
    bars(
        "timer_error",
        "Timer1 best achievable period error per target (modelled)",
        "log10(1 + |error in ppm|): 0 = exact, 1.1 = 12 ppm, 5.2 = 16%",
        tm,
        "t1_log10_1p_err",
        "#3b7dd8",
        xl="Target: 1=1 s 2=500 ms 3=100 ms 4=10 ms 5=1 ms 6=100 us 7=7 ms 8=333.3 ms 9=12.345 ms 10=5 s",
    )
    tsw = rows(PLOTS_DIR / "timer_sweep.csv")
    lines(
        "timer_reach",
        "Best achievable period vs target, log10 scale (modelled)",
        "log10 achieved period (s)",
        tsw,
        "log10_target_s",
        [
            ("Ideal", "log10_target_s"),
            ("Timer1 (16-bit)", "log10_t1_period_s"),
            ("Timer2 (8-bit)", "log10_t2_period_s"),
        ],
        xl="log10 target period (s)",
    )

    bt = rows(PLOTS_DIR / "battery.csv")
    _bs = [
        ("Uno, backlight off", "uno_off_%s"),
        ("Uno, backlight on", "uno_on_%s"),
        ("Bare chip, backlight off", "bare_off_%s"),
        ("Bare chip, backlight on", "bare_on_%s"),
    ]
    lines(
        "battery_life",
        "Battery life vs awake fraction, 2000 mAh (estimate)",
        "Battery life (hours)",
        bt,
        "f",
        [(a, b % "h") for a, b in _bs],
        xl="Awake fraction of each second (1 = never sleeps)",
    )
    lines(
        "battery_life_log",
        "Battery life vs awake fraction, log scale (estimate)",
        "log10 battery life (hours): 2 = 100 h, 3 = 1000 h",
        bt,
        "f",
        [(a, "log10_" + b % "h") for a, b in _bs],
        xl="Awake fraction of each second (1 = never sleeps)",
    )

    sa = rows(PLOTS_DIR / "sampling.csv")
    lines(
        "sampling_interval",
        "Interval between readings: polling vs Timer1 flag (modelled)",
        "Interval (ms)",
        sa[1:],
        "sample",
        [("Polling", "poll_interval_ms"), ("Timer1 flag", "int_interval_ms")],
        xl="Sample index",
    )
    lines(
        "sampling_drift",
        "Cumulative drift vs sample index (modelled)",
        "Drift (ms)",
        sa,
        "sample",
        [("Polling", "poll_drift_ms"), ("Timer1 flag", "int_drift_ms")],
        xl="Sample index",
    )
    grouped_bars(
        "sampling_hist",
        "Histogram of intervals, 0.5 ms bins (modelled)",
        "Interval (ms)",
        "Count",
        rows(PLOTS_DIR / "sampling_hist.csv"),
        "bin_center_ms",
        [("Polling", "poll_count"), ("Timer1 flag", "int_count")],
    )


if __name__ == "__main__":
    main()
