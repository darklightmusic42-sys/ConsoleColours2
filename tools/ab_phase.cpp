// Phase/brightness A-B. Build against old or new engine headers.
#include "ConsoleEngine.h"
#include <cstdio>
#include <random>
#include <vector>
using namespace cc;
static void run (int model, double f, double fs, double amp, double driveDb, double& dB, double& phaseDeg)
{
    ConsoleEngine e; EngineParams p; p.model = model; p.slewOn = false; p.dynamics = 0;
#ifdef NEWENGINE
    p.driveDb = (float) driveDb;
#endif
    e.setParams (p); e.prepare (fs);
    const int N = (int) fs * 3; std::vector<float> L (N), R (N);
    const double g = std::pow (10.0, driveDb / 20.0);
    for (int i = 0; i < N; ++i) L[i] = R[i] = (float) (amp * g * std::sin (2 * kPi * f * i / fs));
    e.process (L.data(), R.data(), N);
    double sI = 0, cI = 0, sO = 0, cO = 0; int cnt = 0;
    for (int i = N / 2; i < N; ++i) { const double ph = 2 * kPi * f * i / fs;
        sI += amp * g * std::sin (ph) * std::sin (ph); cI += amp * g * std::sin (ph) * std::cos (ph);
        sO += L[i] * std::sin (ph); cO += L[i] * std::cos (ph); ++cnt; }
    const double mi = std::hypot (sI, cI), mo = std::hypot (sO, cO);
    dB = 20 * std::log10 (mo / mi);
    phaseDeg = (std::atan2 (cO, sO) - std::atan2 (cI, sI)) * 180 / kPi;
    while (phaseDeg > 180) phaseDeg -= 360; while (phaseDeg < -180) phaseDeg += 360;
}
int main()
{
    const double fs = 192000; const double fr[] = { 30, 50, 80, 120, 200, 400 };
    std::printf ("Small-signal phase (deg) at low frequencies   Hz:"); for (double f : fr) std::printf ("%7.0f", f); std::printf ("\n");
    for (int m = 0; m < 6; ++m) { std::printf ("%-18s", models()[(size_t) m].name);
        for (double f : fr) { double d, ph; run (m, f, fs, 0.003, 0, d, ph); std::printf ("%7.1f", ph); } std::printf ("\n"); }
    return 0;
}
