#pragma once
#include "ConsoleEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class ConsoleColoursProcessor : public juce::AudioProcessor
{
public:
    ConsoleColoursProcessor();
    ~ConsoleColoursProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ConsoleColours"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setOversampling (int index, int mode);
    int resolveOversampling() const;

    static constexpr int kMaxFactor = 5; // 2^5 = 32x
    // [mode][log2 factor - 1]; mode 0 = IIR (minimum phase), 1 = FIR (linear phase)
    std::unique_ptr<juce::dsp::Oversampling<float>> oversamplers[2][kMaxFactor];
    int activeIndex = -1, activeMode = -1;

    cc::ConsoleEngine engine;
    double baseRate = 44100.0;
    int maxBlock = 512;
    juce::AudioBuffer<float> work, dry;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 32768 };
    juce::SmoothedValue<float> driveSm, outSm, mixSm, widthSm, noiseSm;
    juce::Random rng;
    float noiseLp[2] { 0, 0 };

    std::atomic<float>*pModel, *pDrive, *pCurve, *pDyn, *pTLow, *pTLM, *pTHM, *pTHigh, *pXtalk, *pTol,
        *pSlewOn, *pSlew, *pDc, *pOs, *pOsMode, *pWidth, *pMix, *pOut, *pAuto, *pNoise;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConsoleColoursProcessor)
};
