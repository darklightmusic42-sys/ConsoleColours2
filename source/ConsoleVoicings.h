#pragma once
#include <array>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace cc
{
// Every value of a console "voicing".  The engine smooths the whole vector toward
// the selected model, so EQ, saturation and dynamics morph together on a switch.
enum V
{
    LF_F, LF_G, LF_Q,        // low shelf
    LM_F, LM_G, LM_Q,        // low-mid bell
    HM_F, HM_G, HM_Q,        // high-mid bell
    HF_F, HF_G, HF_Q,        // high shelf
    HPF_F,                   // 1st-order low corner (kept low and gentle: no low-end phase smear)
    LPF_F, LPF_Q,            // output-stage high corner
    SPLIT1, SPLIT2,          // level-detector split (detectors only, never in the audio path)
    DRV, BIAS, SHP, KSC, AMAX, // saturator: drive, asymmetry, spiral exponent, scale, clip point
    EMP_LF, EMP_LG,          // saturation emphasis low shelf  (Hz, dB)
    EMP_HF, EMP_HG,          // saturation emphasis high shelf (Hz, dB) -> highs saturate less
    WARM,                    // dB of high-frequency roll-off that grows with drive/level
    POST,                    // BussColors-style 1-cos output stage amount
    FIR_MIX, FIR_WIN,        // BussColors impulse mix and sag window (samples @44.1k)
    DYN_LF_G, DYN_LF_F,      // level -> low shelf gain (dB) / corner ratio
    DYN_LM_G, DYN_HM_G,      // level -> bell gains (dB)
    DYN_HF_G, DYN_HF_F,      // level -> high shelf gain (dB) / corner ratio
    DYN_LPF,                 // level -> output corner ratio
    DYN_BIAS, DYN_DRV,       // level -> saturator bias / drive
    SLEW_MULT,               // model slew multiplier
    LPF_DRV,                 // how much the output corner closes as drive rises (0 = never)
    GLUE,                    // dB of slow, program-dependent VCA-style gain reduction at full level
    COUNT
};

using Voicing = std::array<float, COUNT>;

struct ModelInfo
{
    const char* name;
    Voicing v;
    int fir; // index into kBcIR, or -1
};

inline constexpr int numModels = 14;

inline Voicing flat()
{
    Voicing v {};
    v[LF_F] = 80;   v[LF_Q] = 0.6f;
    v[LM_F] = 300;  v[LM_Q] = 0.7f;
    v[HM_F] = 3000; v[HM_Q] = 0.7f;
    v[HF_F] = 12000; v[HF_Q] = 0.6f;
    v[HPF_F] = 6;   v[LPF_F] = 80000; v[LPF_Q] = 0.7f;
    v[SPLIT1] = 180; v[SPLIT2] = 3500;
    v[DRV] = 1; v[SHP] = 1.5f; v[KSC] = 1.27f; v[AMAX] = 1.0f;
    v[EMP_LF] = 180; v[EMP_HF] = 3500;
    v[WARM] = 2; v[POST] = 0.3f; v[FIR_WIN] = 4;
    v[SLEW_MULT] = 1;
    v[LPF_DRV] = 0.35f;
    return v;
}

inline Voicing make (std::initializer_list<std::pair<V, float>> kv)
{
    Voicing v = flat();
    for (auto& p : kv) v[p.first] = p.second;
    return v;
}

inline Voicing bc (double gainDb, float window)
{
    return make ({ { DRV, (float) std::pow (10.0, gainDb / 14.0) }, { SHP, 1.0f }, { KSC, 1.0f }, { AMAX, 1.5707963f },
                   { POST, 1.0f }, { FIR_MIX, 1.0f }, { FIR_WIN, window },
                   { EMP_HF, 4000 }, { EMP_HG, -1.5f }, { WARM, 1.5f },
                   { DYN_LF_G, -0.6f }, { DYN_HM_G, 0.5f }, { DYN_HF_G, -0.3f }, { DYN_DRV, 0.1f }, { GLUE, 0.8f } });
}

inline Voicing bc2 (double gainDb, float window, std::initializer_list<std::pair<V, float>> over)
{
    Voicing v = bc (gainDb, window);
    for (auto& p : over) v[p.first] = p.second;
    return v;
}

// clang-format off
inline const std::array<ModelInfo, numModels>& models()
{
    static const std::array<ModelInfo, numModels> m = {{
    { "British Class A", make({ // thick low mids, transformer weight that grows with level, wide-bandwidth smooth top
        {LF_F,60},{LF_G,2.0f},{LF_Q,.6f},{LM_F,230},{LM_G,1.8f},{LM_Q,.7f},{HM_F,1800},{HM_G,-.6f},{HM_Q,.7f},
        {HF_F,12000},{HF_G,-1.2f},{HF_Q,.6f},{HPF_F,7},{LPF_F,40000},{LPF_Q,.6f},{SPLIT1,180},{SPLIT2,3500},
        {DRV,1.15f},{BIAS,.09f},{SHP,1.45f},{EMP_LF,150},{EMP_LG,4.0f},{EMP_HF,3500},{EMP_HG,-3.5f},
        {WARM,3.8f},{POST,.35f},{DYN_LF_G,1.4f},{DYN_LF_F,.12f},{DYN_LM_G,1.2f},{DYN_HM_G,-.6f},
        {DYN_HF_G,-1.6f},{DYN_HF_F,-.2f},{DYN_LPF,-.25f},{DYN_BIAS,.04f},{DYN_DRV,.15f},{SLEW_MULT,.9f},
        {LPF_DRV,.40f},{GLUE,.8f} }), -1 },
    { "British VCA", make({     // tight bass, punchy transients, open top, bus glue
        {LF_F,80},{LF_G,-.8f},{LF_Q,.6f},{LM_F,300},{LM_G,-1.5f},{LM_Q,.7f},{HM_F,3500},{HM_G,2.0f},{HM_Q,.9f},
        {HF_F,12000},{HF_G,.8f},{HF_Q,.6f},{HPF_F,14},{LPF_F,80000},{LPF_Q,.6f},{SPLIT1,150},{SPLIT2,4000},
        {DRV,1.0f},{BIAS,.01f},{SHP,1.55f},{EMP_LF,150},{EMP_LG,-2.0f},{EMP_HF,4000},{EMP_HG,-.8f},
        {WARM,.8f},{POST,.30f},{DYN_LF_G,-1.0f},{DYN_LF_F,.04f},{DYN_LM_G,-.5f},{DYN_HM_G,.8f},
        {DYN_HF_G,.3f},{DYN_HF_F,0},{DYN_LPF,0},{DYN_BIAS,.01f},{DYN_DRV,.08f},{SLEW_MULT,2.0f},
        {LPF_DRV,.05f},{GLUE,2.0f} }), -1 },
    { "American Discrete", make({ // aggressive mids, forward presence, odd+even punch
        {LF_F,70},{LF_G,1.2f},{LF_Q,.8f},{LM_F,400},{LM_G,-.5f},{LM_Q,.8f},{HM_F,3000},{HM_G,3.0f},{HM_Q,.8f},
        {HF_F,12000},{HF_G,1.0f},{HF_Q,.7f},{HPF_F,14},{LPF_F,30000},{LPF_Q,.65f},{SPLIT1,200},{SPLIT2,3000},
        {DRV,1.45f},{BIAS,.09f},{SHP,1.65f},{EMP_LF,200},{EMP_LG,-2.5f},{EMP_HF,3000},{EMP_HG,-3.0f},
        {WARM,3.5f},{POST,.40f},{DYN_LF_G,.5f},{DYN_HM_G,1.5f},{DYN_HF_G,.6f},{DYN_HF_F,-.1f},{DYN_LPF,-.15f},
        {DYN_BIAS,.05f},{DYN_DRV,.20f},{SLEW_MULT,1.2f} }), -1 },
    { "Vintage TG", make({      // dense harmonics, weighty low mids, presence, grit
        {LF_F,50},{LF_G,1.5f},{LF_Q,.6f},{LM_F,180},{LM_G,2.0f},{LM_Q,.8f},{HM_F,5000},{HM_G,2.0f},{HM_Q,1.1f},
        {HF_F,14000},{HF_G,-1.0f},{HF_Q,.6f},{HPF_F,12},{LPF_F,18000},{LPF_Q,.8f},{SPLIT1,220},{SPLIT2,4500},
        {DRV,1.4f},{BIAS,.07f},{SHP,1.6f},{EMP_LF,220},{EMP_LG,.6f},{EMP_HF,4500},{EMP_HG,-3.5f},
        {WARM,3.0f},{POST,.45f},{DYN_LF_G,1.0f},{DYN_LF_F,.08f},{DYN_LM_G,1.2f},{DYN_HM_G,1.0f},
        {DYN_HF_G,-.8f},{DYN_HF_F,-.15f},{DYN_LPF,-.25f},{DYN_BIAS,.06f},{DYN_DRV,.25f},{SLEW_MULT,.6f} }), -1 },
    { "British Class AB", make({ // open top, balanced mids, smooth saturation
        {LF_F,80},{LF_G,.8f},{LF_Q,.6f},{LM_F,600},{LM_G,-.3f},{LM_Q,.7f},{HM_F,4000},{HM_G,.8f},{HM_Q,.7f},
        {HF_F,14000},{HF_G,2.0f},{HF_Q,.6f},{HPF_F,8},{LPF_F,60000},{LPF_Q,.6f},{SPLIT1,160},{SPLIT2,4000},
        {DRV,1.05f},{BIAS,.02f},{SHP,1.4f},{EMP_LF,160},{EMP_LG,0},{EMP_HF,4000},{EMP_HG,-2.5f},
        {WARM,2.5f},{POST,.25f},{DYN_LF_G,.3f},{DYN_LF_F,.02f},{DYN_HM_G,.3f},{DYN_HF_G,-.3f},{DYN_HF_F,-.03f},
        {DYN_LPF,-.05f},{DYN_BIAS,.01f},{DYN_DRV,.10f},{SLEW_MULT,1.3f} }), -1 },
    { "Tube Console", make({    // soft clipping, rounded transients, dense harmonics, warmth
        {LF_F,80},{LF_G,1.8f},{LF_Q,.55f},{LM_F,250},{LM_G,1.0f},{LM_Q,.6f},{HM_F,2500},{HM_G,-1.0f},{HM_Q,.7f},
        {HF_F,9000},{HF_G,-3.0f},{HF_Q,.5f},{HPF_F,7},{LPF_F,15000},{LPF_Q,.6f},{SPLIT1,200},{SPLIT2,3000},
        {DRV,1.5f},{BIAS,.13f},{SHP,1.2f},{EMP_LF,200},{EMP_LG,1.2f},{EMP_HF,3000},{EMP_HG,-4.0f},
        {WARM,3.5f},{POST,.50f},{DYN_LF_G,1.2f},{DYN_LF_F,.04f},{DYN_LM_G,.8f},{DYN_HM_G,-.4f},
        {DYN_HF_G,-1.5f},{DYN_HF_F,-.1f},{DYN_LPF,-.40f},{DYN_BIAS,.08f},{DYN_DRV,.30f},{SLEW_MULT,.35f} }), -1 },
    // BussColors4 consoles: sine saturator -> level-dependent impulse -> 1-cos stage
    { "BC Dark",  bc (-5.2, 4), 0 },
    { "BC Rock",  bc2 (-6.2, 3, { { HF_F, 12000 }, { HF_G, 1.0f }, { HF_Q, 0.7f }, { HM_F, 18000 }, { HM_G, 2.6f }, { HM_Q, 0.9f },
                                    { EMP_HG, 0.0f }, { WARM, 0.2f }, { LPF_DRV, 0.0f }, { SLEW_MULT, 3.0f },
                                    { DYN_LF_G, -1.0f }, { DYN_HM_G, 0.6f }, { DYN_HF_G, 0.3f }, { DYN_LPF, 0.0f }, { GLUE, 2.5f } }), 1 },
    { "BC Lush",  bc (-2.9, 5), 2 },
    { "BC Vibe",  bc (-1.1, 8), 3 },
    { "BC Holo",  bc (-5.1, 5), 4 },
    { "BC Punch", bc (-3.6, 7), 5 },
    { "BC Steel", bc (-2.3, 7), 6 },
    { "BC Tube",  bc (-2.9, 6), 7 },
    }};
    return m;
}
// clang-format on
} // namespace cc
