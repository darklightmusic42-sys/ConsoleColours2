#include "ConsoleEngine.h"
#include <cstdio>
#include <vector>
using namespace cc;
static double gainDb (int model, double f, double fs, double amp, double drive)
{
    ConsoleEngine e; EngineParams p; p.model = model; p.driveDb = (float) drive; p.dynamics = 0; p.slewOn = false; p.curve = 1; e.setParams (p); e.prepare (fs);
    const int N = (int) (fs * 1.0); std::vector<float> L (N), R (N); const double g = std::pow (10.0, drive / 20.0);
    for (int i = 0; i < N; ++i) L[i] = R[i] = (float) (amp * g * std::sin (2 * kPi * f * i / fs));
    e.process (L.data(), R.data(), N);
    double so = 0, co = 0, si = 0; for (int i = N / 2; i < N; ++i) { const double ph = 2 * kPi * f * i / fs; so += L[i] * std::sin (ph); co += L[i] * std::cos (ph); si += amp * std::sin (ph) * std::sin (ph); }
    return 20 * std::log10 (std::hypot (so, co) / si);
}
int main()
{
    const double fr[] = { 40, 100, 250, 1000, 3000, 6000, 10000, 16000, 20000 };
    std::printf ("Small-signal response (dB, drive 0, 192k)      Hz:"); for (double f : fr) std::printf ("%7.0f", f); std::printf ("\n");
    for (int m : { 0, 1, 7 }) { std::printf ("%-18s", models()[(size_t) m].name); for (double f : fr) std::printf ("%7.1f", gainDb (m, f, 192000, 0.003, 0)); std::printf ("\n"); }
    std::printf ("Rock at -18 dBFS-ish, drive +18 (nonlinear, HF vs 1k):\n  ");
    for (double f : fr) std::printf ("%7.1f", gainDb (7, f, 192000, 0.1, 18) - gainDb (7, 1000, 192000, 0.1, 18)); std::printf ("\n");
}
