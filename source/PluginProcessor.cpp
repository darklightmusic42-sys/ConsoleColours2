#include "PluginProcessor.h"
#include "AutoGain.h"

using APVTS = juce::AudioProcessorValueTreeState;
using namespace juce;

static StringArray modelNames()
{
    StringArray s;
    for (auto& m : cc::models()) s.add (m.name);
    return s;
}

APVTS::ParameterLayout ConsoleColoursProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto dbText = [] (float v, int) { return String (v, 1) + " dB"; };
    auto pcText = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };
    auto id = [] (const char* s) { return ParameterID (s, 1); };

    p.push_back (std::make_unique<AudioParameterChoice> (id ("model"), "Console", modelNames(), 0));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("drive"), "Input Drive", NormalisableRange<float> (-12.f, 36.f, 0.1f), 6.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("curve"), "Console Curve", NormalisableRange<float> (0.f, 1.5f, 0.001f), 1.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (pcText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("dyn"), "Dynamic Interaction", NormalisableRange<float> (0.f, 1.f, 0.001f), 0.5f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (pcText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("tlow"), "Trim Low", NormalisableRange<float> (-9.f, 9.f, 0.1f), 0.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("tlm"), "Trim Low-Mid", NormalisableRange<float> (-9.f, 9.f, 0.1f), 0.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("thm"), "Trim High-Mid", NormalisableRange<float> (-9.f, 9.f, 0.1f), 0.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("thigh"), "Trim High", NormalisableRange<float> (-9.f, 9.f, 0.1f), 0.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("xtalk"), "Crosstalk", NormalisableRange<float> (0.f, 1.f, 0.001f), 0.25f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (pcText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("tol"), "Channel Tolerance", NormalisableRange<float> (0.f, 1.f, 0.001f), 0.25f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (pcText)));
    p.push_back (std::make_unique<AudioParameterBool> (id ("slewon"), "Analog Slew", true));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("slew"), "Slew Rate",
                                                         NormalisableRange<float> (0.5f, 20.f, 0.01f, 0.5f), 4.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                                                             return String (v, 1) + " kHz  (" + String (v * 0.0628f, 2) + " V/us)"; })));
    p.push_back (std::make_unique<AudioParameterBool> (id ("dc"), "DC Filter", true));
    p.push_back (std::make_unique<AudioParameterChoice> (id ("os"), "Oversampling", StringArray { "Auto", "Off", "2x", "4x", "8x", "16x", "32x" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (id ("osmode"), "Oversampling Mode",
                                                          StringArray { "Minimum Phase (IIR)", "Linear Phase (FIR)" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("width"), "Width", NormalisableRange<float> (0.f, 2.f, 0.001f), 1.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (pcText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("mix"), "Mix", NormalisableRange<float> (0.f, 1.f, 0.001f), 1.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (pcText)));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("out"), "Output", NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterBool> (id ("auto"), "Auto Gain", true));
    p.push_back (std::make_unique<AudioParameterFloat> (id ("noise"), "Noise Floor", NormalisableRange<float> (-120.f, -60.f, 0.1f), -120.f,
                                                         AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= -119.9f ? String ("Off") : String (v, 1) + " dB"; })));
    return { p.begin(), p.end() };
}

ConsoleColoursProcessor::ConsoleColoursProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const char* s) { return apvts.getRawParameterValue (s); };
    pModel = get ("model"); pDrive = get ("drive"); pCurve = get ("curve"); pDyn = get ("dyn");
    pTLow = get ("tlow"); pTLM = get ("tlm"); pTHM = get ("thm"); pTHigh = get ("thigh");
    pXtalk = get ("xtalk"); pTol = get ("tol"); pSlewOn = get ("slewon"); pSlew = get ("slew"); pDc = get ("dc");
    pOs = get ("os"); pOsMode = get ("osmode"); pWidth = get ("width"); pMix = get ("mix"); pOut = get ("out");
    pAuto = get ("auto"); pNoise = get ("noise");
}

bool ConsoleColoursProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == AudioChannelSet::stereo() || o == AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void ConsoleColoursProcessor::prepareToPlay (double sr, int block)
{
    baseRate = sr;
    maxBlock = block;
    work.setSize (2, block);
    dry.setSize (2, block);

    for (int m = 0; m < 2; ++m)
        for (int f = 0; f < kMaxFactor; ++f)
        {
            oversamplers[m][f] = std::make_unique<dsp::Oversampling<float>> (
                2, (size_t) (f + 1),
                m == 0 ? dsp::Oversampling<float>::filterHalfBandPolyphaseIIR : dsp::Oversampling<float>::filterHalfBandFIREquiripple,
                true, m == 0 /* integer latency for IIR */);
            oversamplers[m][f]->initProcessing ((size_t) block);
        }

    dsp::ProcessSpec spec { sr, (uint32) block, 2 };
    dryDelay.prepare (spec);
    dryDelay.reset();

    for (auto* s : { &driveSm, &outSm, &mixSm, &widthSm, &noiseSm }) s->reset (sr, 0.02);
    driveSm.setCurrentAndTargetValue (Decibels::decibelsToGain (pDrive->load()));
    outSm.setCurrentAndTargetValue (1.0f);
    mixSm.setCurrentAndTargetValue (pMix->load());
    widthSm.setCurrentAndTargetValue (pWidth->load());
    noiseSm.setCurrentAndTargetValue (0.0f);

    activeIndex = activeMode = -1;
    setOversampling (resolveOversampling(), (int) pOsMode->load());
}

int ConsoleColoursProcessor::resolveOversampling() const
{
    const int choice = (int) pOs->load();               // 0 = Auto, 1 = Off, 2 = 2x ... 6 = 32x
    if (choice > 0) return choice - 1;
    return baseRate <= 50000.0 ? 2 : (baseRate <= 100000.0 ? 1 : 0);   // Auto: aim for an internal rate of ~176-192 kHz
}

void ConsoleColoursProcessor::setOversampling (int index, int mode)
{
    if (index == activeIndex && mode == activeMode) return;
    activeIndex = index;
    activeMode = mode;

    int latency = 0;
    double rate = baseRate;
    if (index > 0)
    {
        auto& os = *oversamplers[mode][index - 1];
        os.reset();
        latency = (int) std::lround (os.getLatencyInSamples());
        rate = baseRate * (double) (1 << index);
    }
    engine.prepare (rate);
    dryDelay.reset();
    dryDelay.setDelay ((float) latency);
    setLatencySamples (latency);
}

void ConsoleColoursProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = jmin (2, buffer.getNumChannels());
    if (n > maxBlock) return; // host exceeded the declared block size

    setOversampling (resolveOversampling(), (int) pOsMode->load());

    // gather input (mono is duplicated to both engine channels)
    work.copyFrom (0, 0, buffer, 0, 0, n);
    work.copyFrom (1, 0, buffer, numCh > 1 ? 1 : 0, 0, n);

    // dry path, delayed by the oversampler latency
    for (int c = 0; c < 2; ++c)
    {
        auto* d = dry.getWritePointer (c);
        auto* w = work.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            dryDelay.pushSample (c, w[i]);
            d[i] = dryDelay.popSample (c);
        }
    }

    // engine parameters
    cc::EngineParams ep;
    ep.model = (int) pModel->load();
    ep.driveDb = pDrive->load(); ep.curve = pCurve->load(); ep.dynamics = pDyn->load();
    ep.trimLow = pTLow->load(); ep.trimLowMid = pTLM->load(); ep.trimHighMid = pTHM->load(); ep.trimHigh = pTHigh->load();
    ep.crosstalk = pXtalk->load(); ep.tolerance = pTol->load();
    ep.slewOn = pSlewOn->load() > 0.5f; ep.slewKHz = pSlew->load(); ep.dcOn = pDc->load() > 0.5f;
    engine.setParams (ep);

    // input drive
    const float driveDb = pDrive->load();
    driveSm.setTargetValue (Decibels::decibelsToGain (driveDb));
    for (int i = 0; i < n; ++i)
    {
        const float g = driveSm.getNextValue();
        work.getWritePointer (0)[i] *= g;
        work.getWritePointer (1)[i] *= g;
    }

    // saturation engine, oversampled if requested
    if (activeIndex == 0)
        engine.process (work.getWritePointer (0), work.getWritePointer (1), n);
    else
    {
        auto& os = *oversamplers[activeMode][activeIndex - 1];
        dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 2, (size_t) n);
        auto up = os.processSamplesUp (block);
        engine.process (up.getChannelPointer (0), up.getChannelPointer (1), (int) up.getNumSamples());
        os.processSamplesDown (block);
    }

    // output gain: user trim + auto gain (offsets most of the drive)
    float autoDb = 0.0f;
    if (pAuto->load() > 0.5f)   // measured per-model loudness compensation, interpolated over drive
    {
        const int m = jlimit (0, cc::numModels - 1, ep.model);
        const float pos = jlimit (0.0f, (float) (cc::kAutoGainPoints - 1) - 0.001f, (driveDb - cc::kAutoGainDrive[0]) / 6.0f);
        const int i0 = (int) pos;
        autoDb = cc::kAutoGainDb[m][i0] + (pos - (float) i0) * (cc::kAutoGainDb[m][i0 + 1] - cc::kAutoGainDb[m][i0]);
    }
    outSm.setTargetValue (Decibels::decibelsToGain (pOut->load() + autoDb));
    mixSm.setTargetValue (pMix->load());
    widthSm.setTargetValue (pWidth->load());
    const float nz = pNoise->load();
    noiseSm.setTargetValue (nz <= -119.9f ? 0.0f : Decibels::decibelsToGain (nz));

    auto* wl = work.getWritePointer (0);
    auto* wr = work.getWritePointer (1);
    auto* dl = dry.getReadPointer (0);
    auto* dr = dry.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float g = outSm.getNextValue(), mx = mixSm.getNextValue();
        const float wd = widthSm.getNextValue(), nl = noiseSm.getNextValue();
        float l = wl[i] * g, r = wr[i] * g;
        const float m = 0.5f * (l + r), s = 0.5f * (l - r) * wd;
        l = m + s; r = m - s;
        l = dl[i] + mx * (l - dl[i]);
        r = dr[i] + mx * (r - dr[i]);
        if (nl > 0.0f)
        {
            noiseLp[0] += 0.5f * ((rng.nextFloat() * 2.f - 1.f) - noiseLp[0]);
            noiseLp[1] += 0.5f * ((rng.nextFloat() * 2.f - 1.f) - noiseLp[1]);
            l += nl * noiseLp[0]; r += nl * noiseLp[1];
        }
        wl[i] = l; wr[i] = r;
    }

    buffer.copyFrom (0, 0, work, 0, 0, n);
    if (numCh > 1) buffer.copyFrom (1, 0, work, 1, 0, n);
}

AudioProcessorEditor* ConsoleColoursProcessor::createEditor() { return new GenericAudioProcessorEditor (*this); }

void ConsoleColoursProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void ConsoleColoursProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ConsoleColoursProcessor(); }
