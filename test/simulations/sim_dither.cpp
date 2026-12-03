// Modelled ADC input-voltage -> output-code transfer characteristic with and without dither.
// 10-bit, 5 V ref Uno ADC, ideal quantiser. Dither and noise are modelled, not measured.
// Build: g++ -std=c++17 -Wall -o sim_dither sim_dither.cpp && ./sim_dither
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "analog_models.h"

using analog::adcCode;
using analog::LSB;

const int N = 64;                     // samples averaged (oversampling)
const double DITHER_LSB = 1.0;        // triangular dither peak amplitude, +-1 LSB (2 LSB pk-pk)
analog::Dither dither_source(12345);  // fixed seed: reproducible runs

// Triangular dither = sum of two uniform +-0.5*DITHER_LSB sources (rms = 0.408 LSB for +-1 LSB), in volts.
double dither() { return dither_source.tpdf() * DITHER_LSB * LSB; }

struct Out {
  double single, avg, avgDither;
};  // recovered volts
Out convert(double v) {
  Out o;
  o.single = adcCode(v) * LSB;
  double a = 0, d = 0;
  for (int i = 0; i < N; i++) {
    a += adcCode(v);
    d += adcCode(v + dither());
  }
  o.avg = a / N * LSB;
  o.avgDither = d / N * LSB;
  return o;
}

struct Stat {
  double s2 = 0, mx = 0;
  long n = 0;
  void add(double e) {
    s2 += e * e;
    n++;
    if (fabs(e) > mx) mx = fabs(e);
  }
  double rms() const { return sqrt(s2 / static_cast<double>(n)); }
};

int main() {
  std::filesystem::create_directories("../plots");
  // Zoomed sweep: 8 LSB starting at 1.000 V, 0.02 LSB steps.
  FILE *f = fopen("../plots/dither.csv", "w");
  if (!f) {
    perror("../plots/dither.csv");
    return 1;
  }
  fprintf(f, "V_mV,ideal_cnt,single_cnt,avg_cnt,avg_dither_cnt,single_err_LSB,avg_err_LSB,avg_dither_err_LSB\n");
  const double V0 = 1.0;
  Stat zs, za, zd;
  for (int i = 0; i <= 400; i++) {
    double v = V0 + i * 0.02 * LSB;
    Out o = convert(v);
    double es = (o.single - v) / LSB, ea = (o.avg - v) / LSB, ed = (o.avgDither - v) / LSB;
    zs.add(es);
    za.add(ea);
    zd.add(ed);
    fprintf(f, "%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n", v * 1e3, v / LSB, o.single / LSB, o.avg / LSB,
            o.avgDither / LSB, es, ea, ed);
  }
  fclose(f);

  // Full-range sweep 0.05..4.95 V (away from the rails, where clamping would bias the dithered mean), 0.37 LSB steps.
  Stat fs, fa, fd;
  for (int i = 0; 0.05 + i * 0.37 * LSB <= 4.95; i++) {
    const double v = 0.05 + i * 0.37 * LSB;
    Out o = convert(v);
    fs.add((o.single - v) / LSB);
    fa.add((o.avg - v) / LSB);
    fd.add((o.avgDither - v) / LSB);
  }

  printf(
      "MODELLED. 10-bit ADC, 5 V ref, 1 LSB = %.3f mV. Dither: triangular +-%.1f LSB (rms %.3f LSB), seed 12345.\n"
      "Averaging N = %d samples. Error = recovered - true input, in LSB; temperature column assumes TMP36 at 10 "
      "mV/C.\n\n",
      LSB * 1e3, DITHER_LSB, DITHER_LSB / sqrt(6.0), N);
  printf("%-34s | %-9s %9s %9s | %9s %9s | %10s\n", "Case", "Range", "RMS LSB", "Max LSB", "RMS mV", "RMS C", "Max C");
  const struct {
    const char *name;
    const char *rng;
    Stat *s;
  } rows[] = {{"(a) no dither, single sample", "zoom 8 LSB", &zs}, {"(b) no dither, averaged", "zoom 8 LSB", &za},
              {"(c) dither, averaged", "zoom 8 LSB", &zd},         {"(a) no dither, single sample", "0.05-4.95V", &fs},
              {"(b) no dither, averaged", "0.05-4.95V", &fa},      {"(c) dither, averaged", "0.05-4.95V", &fd}};
  for (const auto &r : rows)
    printf("%-34s | %-9s %9.4f %9.4f | %9.3f %9.4f | %10.4f\n", r.name, r.rng, r.s->rms(), r.s->mx,
           r.s->rms() * LSB * 1e3, r.s->rms() * LSB / 0.01, r.s->mx * LSB / 0.01);
  printf("\nOne LSB on a TMP36 = %.3f C. Wrote ../plots/dither.csv (zoom sweep)\n", LSB / 0.01);
}
