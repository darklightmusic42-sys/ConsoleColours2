#pragma once
// ConsoleColours DSP engine.  Header-only, no JUCE dependency.
//
// Per channel, at the (oversampled) processing rate:
//
//   in -> DC block -> crosstalk -> dynamic console EQ (4 SVF sections)
//      -> emphasis W -> drive -> Spiral saturator (+BIP) -> slew limiter -> de-emphasis W^-1
//      -> BussColors impulse (level-dependent taps) -> 1-cos stage -> /drive
//      -> low corner -> drive-dependent warmth tilt -> output corner -> DC block
//
// * There is no band split in the audio path (so no crossover phase smear in the low end).
//   Frequency-dependent saturation comes from the emphasis/de-emphasis pair: it is exactly
//   transparent for small signals, and when driven, lows saturate harder than highs.
// * Level detectors (split into low / mid / high) move the EQ gains and corners, the output
//   corner, the saturator bias and drive, so the response changes with level.
// * Input drive is the ONLY saturation control: more drive -> more saturation, and more
//   high-frequency roll-off (warmth), like pushing a real console input stage.
//
// Saturation lineage: Airwindows ConsoleX3 (Spiral/"Weave" + BIP) and BussColors4
// (sine pre-saturation, level-dependent impulse, 1-cos stage), MIT, (c) Chris Johnson.

#include "BussColorsIR.h"
#include "ConsoleVoicings.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cc
{
constexpr double kPi = 3.14159265358979323846;

struct EngineParams
{
    int model = 0;
    float driveDb = 0;       // input drive, dB (also applied by the host wrapper before the engine)
    float curve = 1.0f;      // 0..1.5   console EQ amount
    float dynamics = 0.5f;   // 0..1     level-dependent response (0.5 = authentic BussColors depth)
    float trimLow = 0, trimLowMid = 0, trimHighMid = 0, trimHigh = 0; // dB
    float crosstalk = 0;     // 0..1
    float tolerance = 0;     // 0..1
    float slewKHz = 10.0f;   // full-power bandwidth of the slew limiter, kHz
    bool slewOn = true;
    bool dcOn = true;
};

struct Svf
{
    double a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0, ic1 = 0, ic2 = 0;

    static double warp (double f, double fs) { return std::tan (kPi * std::min (std::max (f, 5.0), 0.45 * fs) / fs); }
    void set (double g, double k, double c0, double c1, double c2)
    {
        a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; m0 = c0; m1 = c1; m2 = c2;
    }
    void bell (double fs, double f, double q, double dB)
    {
        const double A = std::pow (10.0, dB / 40.0), g = warp (f, fs), k = 1.0 / (q * A);
        set (g, k, 1.0, k * (A * A - 1.0), 0.0);
    }
    void lowShelf (double fs, double f, double q, double dB)
    {
        const double A = std::pow (10.0, dB / 40.0), g = warp (f, fs) / std::sqrt (A), k = 1.0 / q;
        set (g, k, 1.0, k * (A - 1.0), A * A - 1.0);
    }
    void highShelf (double fs, double f, double q, double dB)
    {
        const double A = std::pow (10.0, dB / 40.0), g = warp (f, fs) * std::sqrt (A), k = 1.0 / q;
        set (g, k, A * A, k * A * (1.0 - A), 1.0 - A * A);
    }
    void lowpass (double fs, double f, double q)  { const double g = warp (f, fs); set (g, 1.0 / q, 0.0, 0.0, 1.0); }
    void highpass (double fs, double f, double q) { const double g = warp (f, fs), k = 1.0 / q; set (g, k, 1.0, -k, -1.0); }
    inline double tick (double v0)
    {
        const double v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
        return m0 * v0 + m1 * v1 + m2 * v2;
    }
    void clear() { ic1 = ic2 = 0; }
};

// gentle 6 dB/oct low corner (TPT one-pole)
struct OnePoleHp
{
    double a = 0, z = 0;
    void set (double fs, double f) { const double g = std::tan (kPi * std::min (std::max (f, 1.0), 0.45 * fs) / fs); a = g / (1.0 + g); }
    inline double tick (double x) { const double v = (x - z) * a, lp = v + z; z = lp + v; return x - lp; }
    void clear() { z = 0; }
};

// Spiral saturator: sin(t^s)/t^(s-1), t = k|u|.  s=1.5,k=1.27 is ConsoleX3 "Weave"; s=1,k=1 is BussColors' sin().
// The input is smoothly limited at amax instead of hard-clamped.
inline double spiral (double u, double s, double k, double amax)
{
    double a = std::fabs (u);
    const double th = 0.8 * amax;
    if (a > th) a = th + (amax - th) * std::tanh ((a - th) / (amax - th));
    if (a < 1e-12) return k * u;
    const double t = k * a;
    const double y = (s == 1.0) ? std::sin (t) : std::sin (std::pow (t, s)) * std::pow (t, 1.0 - s);
    return u < 0.0 ? -y : y;
}

struct OnePoleDc
{
    double x1 = 0, y1 = 0, R = 0.999;
    void setup (double fs, double fc) { R = std::exp (-2.0 * kPi * fc / fs); }
    inline double tick (double x) { const double y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
    void clear() { x1 = y1 = 0; }
};

// Airwindows BIP: derivatives of the saturation residual nudge the level.  The differences are taken
// over a fixed time (stride = oversampling factor), so the character is the same at every oversampling setting.
struct Bip
{
    std::vector<double> rA, rB, rC, rD;
    int idx = 0, len = 1;
    void prepare (int stride) { len = std::max (1, stride); rA.assign ((size_t) len, 0.0); rB = rC = rD = rA; idx = 0; }
    inline double factor (double residual)
    {
        const size_t i = (size_t) idx;
        const double dvA = residual, dvB = rA[i] - dvA; rA[i] = dvA;
        const double dvC = rB[i] - dvB; rB[i] = dvB;
        const double dvD = rC[i] - dvC; rC[i] = dvC;
        const double dvE = rD[i] - dvD; rD[i] = dvD;
        if (++idx >= len) idx = 0;
        return 1.0 + std::fabs (dvC) * 0.0618 - std::fabs (dvD) * 0.05982 + std::fabs (dvE) * 0.0206;
    }
    void clear() { std::fill (rA.begin(), rA.end(), 0.0); std::fill (rB.begin(), rB.end(), 0.0);
                   std::fill (rC.begin(), rC.end(), 0.0); std::fill (rD.begin(), rD.end(), 0.0); idx = 0; }
};

class ChannelDsp
{
public:
    static constexpr int kTaps = 33;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        scale = fs / 44100.0;
        dcIn.setup (fs, 3.0); dcOut.setup (fs, 3.0);
        xtK = 1.0 - std::exp (-2.0 * kPi * 1500.0 / fs);
        slowDecay = std::pow (0.999, 1.0 / scale);
        bip.prepare ((int) std::lround (scale));
        int n = 64;
        while (n < (int) std::ceil (kTaps * scale) + 8) n <<= 1;
        hist.assign ((size_t) n, 0.0);
        mask = n - 1;
        for (int k = 0; k < kTaps; ++k)
        {
            const double pos = (k + 1) * scale;
            lagI[(size_t) k] = (int) std::floor (pos);
            lagF[(size_t) k] = pos - lagI[(size_t) k];
        }
        reset();
    }
    void reset()
    {
        for (auto& s : eq) s.clear();
        for (auto* s : { &detLo, &detHi, &empLo, &empHi, &deLo, &deHi, &tilt, &lpf }) s->clear();
        hp.clear(); dcIn.clear(); dcOut.clear(); bip.clear();
        env.fill (0.0); acc.fill (0.0); lvl.fill (0.0);
        slewY = 0; xtLp = 0; slowdyn = 0; control = 0; widx = 0;
        std::fill (hist.begin(), hist.end(), 0.0);
    }

    // once per control tick
    void update (const Voicing& v, const EngineParams& p, double curve, double dyn,
                 const std::array<double, 4>& trim, double side, double tickDt,
                 const double* firS, const double* firD)
    {
        static constexpr double atk[5] = { 0.040, 0.010, 0.003, 0.005, 0.015 }; // slow low-band detector: never tracks the waveform
        static constexpr double rel[5] = { 0.400, 0.150, 0.080, 0.120, 0.250 };
        for (size_t b = 0; b < 5; ++b)
        {
            const double target = acc[b];
            acc[b] = 0.0;
            env[b] += (target - env[b]) * (1.0 - std::exp (-tickDt / (target > env[b] ? atk[b] : rel[b])));
            lvl[b] = std::tanh (env[b]);
        }
        const double Ll = lvl[0], Lm = lvl[1], Lh = lvl[2], Lt = lvl[3];
        const double Llm = 0.5 * (Ll + Lm), Lhf = 0.7 * Lh + 0.3 * Lm;
        const double tol = side * p.tolerance;
        const double gT = 1.0 + 0.10 * tol, fT = 1.0 + 0.03 * tol;
        const double driveNorm = std::clamp ((p.driveDb + 6.0) / 36.0, 0.0, 1.0);

        eq[0].lowShelf (fs, v[LF_F] * (1.0 + v[DYN_LF_F] * dyn * Ll) * fT, v[LF_Q],
                        (v[LF_G] * curve + trim[0] + v[DYN_LF_G] * dyn * Ll) * gT);
        eq[1].bell (fs, v[LM_F] * fT, v[LM_Q], (v[LM_G] * curve + trim[1] + v[DYN_LM_G] * dyn * Llm) * gT);
        eq[2].bell (fs, v[HM_F] * fT, v[HM_Q], (v[HM_G] * curve + trim[2] + v[DYN_HM_G] * dyn * Lm) * gT);
        eq[3].highShelf (fs, v[HF_F] * (1.0 + v[DYN_HF_F] * dyn * Lh) * fT, v[HF_Q],
                         (v[HF_G] * curve + trim[3] + v[DYN_HF_G] * dyn * Lh) * gT);

        hp.set (fs, v[HPF_F] * fT);
        lpf.lowpass (fs, std::max (2000.0, v[LPF_F] * (1.0 + v[DYN_LPF] * dyn * Lhf) / (1.0 + v[LPF_DRV] * driveNorm)), v[LPF_Q]);
        tilt.highShelf (fs, 3500.0, 0.6, -v[WARM] * driveNorm * (0.5 + 0.5 * Lt));
        detLo.lowpass (fs, v[SPLIT1], 0.7071);
        detHi.highpass (fs, v[SPLIT2], 0.7071);

        // emphasis pair: the de-emphasis is the exact inverse of the emphasis
        empLo.lowShelf (fs, v[EMP_LF], 0.7, v[EMP_LG]);   deLo.lowShelf (fs, v[EMP_LF], 0.7, -v[EMP_LG]);
        empHi.highShelf (fs, v[EMP_HF], 0.7, v[EMP_HG]);  deHi.highShelf (fs, v[EMP_HF], 0.7, -v[EMP_HG]);

        drive = v[DRV] * (1.0 + v[DYN_DRV] * dyn * Lt) * (1.0 + 0.03 * tol);
        bias = v[BIAS] + v[DYN_BIAS] * dyn * Lt;
        shape = v[SHP]; ksc = v[KSC]; amax = v[AMAX]; invKsc = 1.0 / ksc;
        dcOff = spiral (bias, shape, ksc, amax);
        postAmt = v[POST];
        firMix = v[FIR_MIX];
        firWin = std::max (1.0f, v[FIR_WIN]);
        ctrlK = 1.0 / (0.5 * firWin * scale + 1.0);
        dynScale = 8.0 * dyn;   // 0.5 = 4x the original BussColors level dependence, so it is clearly audible
        glueGain = std::pow (10.0, -(v[GLUE] * 2.0 * dyn * lvl[4]) / 20.0);
        for (int k = 0; k < kTaps; ++k) { cs[(size_t) k] = firS[k]; cd[(size_t) k] = firD[k]; }
        slewMax = p.slewOn ? 2.0 * kPi * (p.slewKHz * 1000.0 * v[SLEW_MULT]) / fs : 1.0e9;
        dcOn = p.dcOn;
    }

    inline double process (double x, double xtOther, double xtAmount)
    {
        if (dcOn) x = dcIn.tick (x);
        xtLp += xtK * (xtOther - xtLp);                  // capacitive-style crosstalk: high-passed copy of the other channel
        x += xtAmount * (xtOther - xtLp);

        for (auto& s : eq) x = s.tick (x);

        // level detectors (never in the audio path)
        {
            const double lo = detLo.tick (x), hi = detHi.tick (x), mid = x - lo - hi;
            const double a0 = std::fabs (lo * drive), a1 = std::fabs (mid * drive), a2 = std::fabs (hi * drive), a3 = std::fabs (x * drive);
            if (a0 > acc[0]) acc[0] = a0;
            if (a1 > acc[1]) acc[1] = a1;
            if (a2 > acc[2]) acc[2] = a2;
            if (a3 > acc[3]) acc[3] = a3;
            if (a3 > acc[4]) acc[4] = a3;
        }

        // saturation with emphasis / de-emphasis
        const double u = empHi.tick (empLo.tick (x)) * drive;
        double v = (spiral (u + bias, shape, ksc, amax) - dcOff) * invKsc;
        v *= 1.0 + 0.4 * (bip.factor (u - v) - 1.0);

        const double d = v - slewY;                      // soft analogue slew limiter
        if (std::fabs (d) < 0.1 * slewMax) slewY += d * (1.0 - (d * d) / (3.0 * slewMax * slewMax));
        else slewY += slewMax * std::tanh (d / slewMax);
        v = slewY;

        const double w = deLo.tick (deHi.tick (v));

        // BussColors-style level-dependent impulse
        hist[(size_t) (widx & mask)] = w;
        double y = w;
        slowdyn = std::min (1.5, slowdyn * slowDecay + std::fabs (u));
        control = std::min (100.0, control + (std::fabs (w) - control) * ctrlK);
        if (firMix > 1e-5)
        {
            double A = 0.0, B = 0.0;
            for (int k = 0; k < kTaps; ++k)
            {
                const size_t i0 = (size_t) ((widx - lagI[(size_t) k]) & mask), i1 = (size_t) ((widx - lagI[(size_t) k] - 1) & mask);
                const double h = hist[i0] + lagF[(size_t) k] * (hist[i1] - hist[i0]);
                A += cs[(size_t) k] * h;
                B += cd[(size_t) k] * h;
            }
            const double applyconv = (control / firWin) * (2.5 + slowdyn) * dynScale;
            y += firMix * (A + applyconv * B);
        }
        ++widx;

        y -= postAmt * (y > 0 ? 1.0 : -1.0) * (1.0 - std::cos (std::fabs (y))); // BussColors 1-cos stage
        y = y / drive * glueGain;

        y = lpf.tick (tilt.tick (hp.tick (y)));
        if (dcOn) y = dcOut.tick (y);
        if (! std::isfinite (y)) { reset(); y = 0.0; }
        return y;
    }

private:
    double fs = 44100.0, scale = 1.0, xtK = 0.2, xtLp = 0.0, slewY = 0.0, slewMax = 1e9, slowDecay = 0.999;
    double drive = 1, bias = 0, shape = 1.5, ksc = 1.27, amax = 1.0, invKsc = 1.0 / 1.27, dcOff = 0, postAmt = 0;
    double firMix = 0, firWin = 4, ctrlK = 0.1, dynScale = 1.0, slowdyn = 0, control = 0;
    bool dcOn = true;
    std::array<Svf, 4> eq;
    Svf detLo, detHi, empLo, empHi, deLo, deHi, tilt, lpf;
    OnePoleHp hp;
    OnePoleDc dcIn, dcOut;
    Bip bip;
    std::array<double, 5> env {}, acc {}, lvl {};
    double glueGain = 1.0;
    std::vector<double> hist;
    int mask = 63;
    int64_t widx = 0;
    std::array<int, kTaps> lagI {};
    std::array<double, kTaps> lagF {}, cs {}, cd {};
};

class ConsoleEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        tickSize = std::clamp ((int) (fs * 0.0001), 4, 32);
        tickDt = tickSize / fs;
        vRate = 1.0 - std::exp (-tickDt / 0.004);
        for (auto& c : ch) c.prepare (fs);
        const int m = std::clamp (target.model, 0, numModels - 1);
        cur = models()[(size_t) m].v;
        loadFir (models()[(size_t) m].fir, firS, firD);
        curve = target.curve; dyn = target.dynamics;
        trim = { target.trimLow, target.trimLowMid, target.trimHighMid, target.trimHigh };
        counter = 0;
        refresh();
    }
    void reset() { for (auto& c : ch) c.reset(); counter = 0; }
    void setParams (const EngineParams& p) { target = p; }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (counter == 0) { glide(); refresh(); counter = tickSize; }
            --counter;
            const double xl = L[i], xr = R[i], ct = 0.1 * target.crosstalk;
            L[i] = (float) ch[0].process (xl, xr, ct);
            R[i] = (float) ch[1].process (xr, xl, ct);
        }
    }

private:
    static void loadFir (int idx, std::array<double, 33>& s, std::array<double, 33>& d)
    {
        for (int k = 0; k < 33; ++k) { s[(size_t) k] = idx >= 0 ? kBcIR[idx][0][k] : 0.0; d[(size_t) k] = idx >= 0 ? kBcIR[idx][1][k] : 0.0; }
    }
    void glide()
    {
        const auto& mi = models()[(size_t) std::clamp (target.model, 0, numModels - 1)];
        for (size_t i = 0; i < (size_t) COUNT; ++i) cur[i] += (mi.v[i] - cur[i]) * (float) vRate;
        std::array<double, 33> ts, td;
        loadFir (mi.fir, ts, td);
        for (size_t k = 0; k < 33; ++k) { firS[k] += (ts[k] - firS[k]) * vRate; firD[k] += (td[k] - firD[k]) * vRate; }
        curve += (target.curve - curve) * vRate;
        dyn += (target.dynamics - dyn) * vRate;
        const double tt[4] = { target.trimLow, target.trimLowMid, target.trimHighMid, target.trimHigh };
        for (size_t i = 0; i < 4; ++i) trim[i] += (tt[i] - trim[i]) * vRate;
    }
    void refresh()
    {
        ch[0].update (cur, target, curve, dyn, trim, +1.0, tickDt, firS.data(), firD.data());
        ch[1].update (cur, target, curve, dyn, trim, -1.0, tickDt, firS.data(), firD.data());
    }

    double fs = 44100.0, tickDt = 1e-4, vRate = 0.02, curve = 1, dyn = 0.5;
    int tickSize = 4, counter = 0;
    Voicing cur = models()[0].v;
    std::array<double, 33> firS {}, firD {};
    std::array<double, 4> trim { 0, 0, 0, 0 };
    EngineParams target;
    std::array<ChannelDsp, 2> ch;
};
} // namespace cc
