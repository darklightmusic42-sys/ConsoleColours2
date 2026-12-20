// Level-dependent response vs internal sample rate (should be the same at every oversampling factor)
#include "ConsoleEngine.h"
#include <cstdio>
#include <vector>
using namespace cc;
static double gainDb (int model, double f, double fs, double amp, double drive, double dyn)
{
    ConsoleEngine e; EngineParams p; p.model = model; p.driveDb = (float) drive; p.dynamics = (float) dyn; p.slewOn = false; e.setParams (p); e.prepare (fs);
    const int N = (int) (fs * 1.2); std::vector<float> L (N), R (N); const double g = std::pow (10.0, drive / 20.0);
    for (int i = 0; i < N; ++i) L[i] = R[i] = (float) (amp * g * std::sin (2 * kPi * f * i / fs));
    e.process (L.data(), R.data(), N);
    double so = 0, si = 0; for (int i = N / 2; i < N; ++i) { const double s = std::sin (2 * kPi * f * i / fs); so += L[i] * s; si += amp * s * s; }
    double co = 0; for (int i = N / 2; i < N; ++i) co += L[i] * std::cos (2 * kPi * f * i / fs);
    return 20 * std::log10 (std::hypot (so, co) / si);
}
int main()
{
    const double rates[] = { 44100, 88200, 176400, 352800, 705600, 1411200 };
    for (int m : { 0, 1, 7, 8 }) {
        std::printf ("%s  (dB change from -30 to -6 dBFS, drive +12):  Hz\\fs", models()[(size_t) m].name);
        for (double r : rates) std::printf ("%8.0fk", r / 1000); std::printf ("\n");
        for (double f : { 60.0, 250.0, 1000.0, 6000.0 }) {
            std::printf ("   dyn=1 %6.0f Hz              ", f);
            for (double r : rates) std::printf ("%9.2f", gainDb (m, f, r, 0.5, 12, 1) - gainDb (m, f, r, 0.0316, 12, 1));
            std::printf ("\n   dyn=0 %6.0f Hz              ", f);
            for (double r : rates) std::printf ("%9.2f", gainDb (m, f, r, 0.5, 12, 0) - gainDb (m, f, r, 0.0316, 12, 0));
            std::printf ("\n"); }
    }
}
