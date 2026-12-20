// JUCE-free DSP checks.  g++ -O2 -std=c++17 -I../source dsp_test.cpp -o dsp_test
#include "ConsoleEngine.h"
#include <cstdio>
#include <vector>
using namespace cc;
static double band (const std::vector<float>& x, size_t from, double f, double fs)
{ const double w = 2 * kPi * f / fs, c = 2 * std::cos (w); double s1 = 0, s2 = 0;
  for (size_t i = from; i < x.size(); ++i) { const double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
  return (s1 * s1 + s2 * s2 - c * s1 * s2) / (double) (x.size() - from); }
int main()
{
    const double fs = 192000; const int N = (int) fs; const size_t from = N / 2;
    std::printf ("2) Harmonics of a 100 Hz and 1 kHz sine at -18 dBFS vs drive (dB rel. fundamental): H2 / H3 / H5\n");
    for (int m : { 0, 1, 2, 5, 6, 9 }) { std::printf ("%-16s", models()[(size_t) m].name);
        for (double d : { 0.0, 12.0, 24.0, 36.0 }) {
            ConsoleEngine e; EngineParams p; p.model = m; p.driveDb = (float) d; e.setParams (p); e.prepare (fs);
            const double f = 1000, g = std::pow (10.0, (-18 + d) / 20.0);
            std::vector<float> L (N), R (N); for (int i = 0; i < N; ++i) L[i] = R[i] = (float) (g * std::sin (2 * kPi * f * i / fs));
            e.process (L.data(), R.data(), N);
            const double b1 = band (L, from, f, fs);
            std::printf ("  [%+3.0f] %5.0f/%5.0f/%5.0f", d, 10 * std::log10 (band (L, from, 2 * f, fs) / b1 + 1e-30), 10 * std::log10 (band (L, from, 3 * f, fs) / b1 + 1e-30), 10 * std::log10 (band (L, from, 5 * f, fs) / b1 + 1e-30)); }
        std::printf ("\n"); }
    std::printf ("3) Slew limiter: energy above 6 kHz for a loud 3 kHz square (dB, slew on vs off), OS 4x rate\n");
    for (double fpb : { 20.0, 10.0, 5.0, 2.5 }) {
        double r[2];
        for (int on = 0; on < 2; ++on) { ConsoleEngine e; EngineParams p; p.model = 1; p.driveDb = 12; p.slewOn = on; p.slewKHz = (float) fpb; e.setParams (p); e.prepare (fs);
            std::vector<float> L (N), R (N); for (int i = 0; i < N; ++i) L[i] = R[i] = (float) (0.9 * ((std::fmod (3000.0 * i / fs, 1.0) < 0.5) ? 1.0 : -1.0) * 0.25 * 4);
            e.process (L.data(), R.data(), N);
            double hi = 0; for (double f = 6000; f < 30000; f += 3000) hi += band (L, from, f, fs); r[on] = 10 * std::log10 (hi); }
        std::printf ("   FPB %4.1f kHz: %+.1f dB\n", fpb, r[1] - r[0]); }
    std::printf ("4) Stability: 0 dBFS noise-like sweep at +36 dB drive, all models\n");
    for (int m = 0; m < numModels; ++m) { ConsoleEngine e; EngineParams p; p.model = m; p.driveDb = 36; p.crosstalk = 1; p.tolerance = 1; e.setParams (p); e.prepare (fs);
        std::vector<float> L (N), R (N); double ph = 0; for (int i = 0; i < N; ++i) { ph += 2 * kPi * (20 + 20000.0 * i / N) / fs; L[i] = (float) std::sin (ph); R[i] = (float) std::sin (ph * 1.3); }
        e.process (L.data(), R.data(), N); double mx = 0; bool ok = true; for (int i = 0; i < N; ++i) { ok &= std::isfinite (L[i]); mx = std::max (mx, (double) std::fabs (L[i])); }
        std::printf ("   %-16s peak %.2f %s\n", models()[(size_t) m].name, mx, ok ? "ok" : "NaN"); }
    return 0;
}
