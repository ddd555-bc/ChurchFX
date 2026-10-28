#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr int kVoices = 10;   // PluginProcessor.h'daki 10 ile ayni olmali

    // Her sarkici icin: gecikme (ms), yavas kayma hizi (Hz) ve derinligi (ms),
    // vibrato hizi (Hz) ve derinligi (ms), stereo konum (-1 sol, +1 sag),
    // ses seviyesi, ton rengi (Hz ve dB)
    const float kDelayMs[kVoices] = { 14.0f, 19.0f, 25.0f, 31.0f, 22.0f, 38.0f, 44.0f, 28.0f, 51.0f, 34.0f };
    const float kDriftHz[kVoices] = { 0.31f, 0.47f, 0.23f, 0.61f, 0.37f, 0.53f, 0.29f, 0.43f, 0.19f, 0.57f };
    const float kDriftMs[kVoices] = { 2.6f, 3.1f, 2.2f, 3.4f, 2.8f, 3.0f, 2.4f, 3.3f, 2.0f, 3.2f };
    const float kVibHz[kVoices] = { 4.7f, 5.4f, 6.1f, 5.0f, 5.8f, 4.5f, 6.4f, 5.2f, 5.9f, 4.9f };
    const float kVibMs[kVoices] = { 0.18f, 0.21f, 0.15f, 0.23f, 0.17f, 0.20f, 0.24f, 0.14f, 0.20f, 0.22f };
    const float kPan[kVoices] = { -0.85f, 0.70f, -0.45f, 0.90f, -0.15f, 0.30f, -0.65f, 0.55f, -0.30f, 0.15f };
    const float kGain[kVoices] = { 1.00f, 0.90f, 0.95f, 0.85f, 1.00f, 0.80f, 0.90f, 0.85f, 0.75f, 0.80f };
    const float kPeakHz[kVoices] = { 520.0f, 780.0f, 1100.0f, 1450.0f, 640.0f, 1900.0f, 900.0f, 1250.0f, 2300.0f, 700.0f };
    const float kPeakDb[kVoices] = { 3.0f, -2.0f, 3.0f, 2.0f, -3.0f, 3.0f, 2.0f, -2.0f, 3.0f, -3.0f };

    // ---- seviyeler ----
    constexpr float kVoiceGain = 0.55f;   // koro seviyesi (eskisi 0.30, koro one alindi)
    constexpr float kDryReduce = 0.35f;   // Mix artinca orijinal sesin ne kadar kisilacagi
    constexpr float kReverbReturn = 0.80f;   // kilise reverb'i seviyesi

    // ---- koro kompresoru ----
    constexpr float kCompThresholdDb = -24.0f;   // bunun ustu sikistirilir
    constexpr float kCompRatio = 3.0f;     // 3:1 dengeli oran
    constexpr float kCompAttackSec = 0.020f;   // 20 ms: hecelerin basi korunur
    constexpr float kCompReleaseSec = 0.250f;   // 250 ms: yumusak geri donus
    constexpr float kCompMakeupDb = 8.0f;     // sikistirmadan sonra seviye telafisi

    // ---- reverb kesme (gate) ----
    constexpr float kGateAttackSec = 0.003f;    // ses gelince reverb acilma hizi
    constexpr float kGateReleaseSec = 0.015f;    // ses bitince reverb kapanma hizi (kucuk = daha sert kesim)
    constexpr float kGateOpenLevel = 0.004f;    // yaklasik -48 dB: bunun ustunde reverb tam acik
}

ChurchFXAudioProcessor::ChurchFXAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    )
#endif
{
    mixParam = apvts.getRawParameterValue("mix");
}

ChurchFXAudioProcessor::~ChurchFXAudioProcessor()
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ChurchFXAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "mix", 1 },
        "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.5f));

    return layout;
}

const juce::String ChurchFXAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool ChurchFXAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool ChurchFXAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool ChurchFXAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double ChurchFXAudioProcessor::getTailLengthSeconds() const
{
    return 0.1;   // reverb kuyrugu kesildigi icin cok kisa
}

int ChurchFXAudioProcessor::getNumPrograms()
{
    return 1;
}

int ChurchFXAudioProcessor::getCurrentProgram()
{
    return 0;
}

void ChurchFXAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String ChurchFXAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void ChurchFXAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void ChurchFXAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    const int bufferSize = (int)(sampleRate * 0.12) + 8;
    inDelay.prepare(bufferSize);

    preDelaySamples = (float)(0.03 * sampleRate);   // 30 ms pre-delay

    using Coeff = juce::dsp::IIR::Coefficients<float>;

    for (int v = 0; v < kVoices; ++v)
    {
        voiceFilter[v].coefficients = Coeff::makePeakFilter(sampleRate, kPeakHz[v], 1.2f,
            juce::Decibels::decibelsToGain(kPeakDb[v]));
        voiceFilter[v].reset();

        driftPhase[v] = (double)v * 0.9;
        vibPhase[v] = (double)v * 1.7;

        const float angle = (kPan[v] + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        panGainL[v] = std::cos(angle);
        panGainR[v] = std::sin(angle);
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        preDelay[ch].prepare(bufferSize);
        crowdLowPass[ch].coefficients = Coeff::makeLowPass(sampleRate, 7000.0f);
        crowdLowPass[ch].reset();
    }

    churchReverb.setSampleRate(sampleRate);
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.92f;
    rp.damping = 0.45f;
    rp.wetLevel = 0.33f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    churchReverb.setParameters(rp);
    churchReverb.reset();

    const int maxBlock = juce::jmax(samplesPerBlock, 512);
    revL.assign((size_t)maxBlock, 0.0f);
    revR.assign((size_t)maxBlock, 0.0f);
    gateBuf.assign((size_t)maxBlock, 0.0f);

    compEnv = 0.0f;
    gateEnv = 0.0f;
    silentSamples = 0;
    reverbCleared = true;

    mixSmoothed.reset(sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue(mixParam->load());
}

void ChurchFXAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool ChurchFXAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

#if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
#endif

    return true;
#endif
}
#endif

void ChurchFXAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    const int numCh = juce::jmin(2, totalNumInputChannels);
    const int numSamples = buffer.getNumSamples();

    if (numCh == 0 || numSamples == 0)
        return;

    if ((int)revL.size() < numSamples)
    {
        revL.resize((size_t)numSamples);
        revR.resize((size_t)numSamples);
    }

    if ((int)gateBuf.size() < numSamples)
        gateBuf.resize((size_t)numSamples);

    mixSmoothed.setTargetValue(mixParam->load());

    const float sr = (float)currentSampleRate;
    const double twoPi = juce::MathConstants<double>::twoPi;

    double driftInc[kVoices];
    double vibInc[kVoices];

    for (int v = 0; v < kVoices; ++v)
    {
        driftInc[v] = twoPi * (double)kDriftHz[v] / currentSampleRate;
        vibInc[v] = twoPi * (double)kVibHz[v] / currentSampleRate;
    }

    const float compAttack = 1.0f - std::exp(-1.0f / (kCompAttackSec * sr));
    const float compRelease = 1.0f - std::exp(-1.0f / (kCompReleaseSec * sr));
    const float gateAttack = 1.0f - std::exp(-1.0f / (kGateAttackSec * sr));
    const float gateRelease = 1.0f - std::exp(-1.0f / (kGateReleaseSec * sr));
    const float makeup = juce::Decibels::decibelsToGain(kCompMakeupDb);
    const int silenceLimit = (int)(0.02f * sr);

    float* chL = buffer.getWritePointer(0);
    float* chR = (numCh > 1) ? buffer.getWritePointer(1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = mixSmoothed.getNextValue();

        const float dL = chL[i];
        const float dR = (chR != nullptr) ? chR[i] : dL;

        // ---- reverb kesme: giris seviyesini takip eder ----
        const float inLevel = juce::jmax(std::abs(dL), std::abs(dR));
        gateEnv += (inLevel - gateEnv) * (inLevel > gateEnv ? gateAttack : gateRelease);

        const float gateGain = juce::jlimit(0.0f, 1.0f, gateEnv / kGateOpenLevel);
        gateBuf[(size_t)i] = gateGain;

        if (gateGain < 0.05f)
        {
            if (silentSamples <= silenceLimit)
                ++silentSamples;
        }
        else
        {
            silentSamples = 0;
            reverbCleared = false;
        }

        // giris mono'ya indirilir, tum sarkicilar ayni hattan okur
        inDelay.push((chR != nullptr) ? 0.5f * (dL + dR) : dL);

        float crowdL = 0.0f;
        float crowdR = 0.0f;

        for (int v = 0; v < kVoices; ++v)
        {
            const float delayMs = kDelayMs[v]
                + kDriftMs[v] * (float)std::sin(driftPhase[v])
                + kVibMs[v] * (float)std::sin(vibPhase[v]);

            float s = inDelay.read(delayMs * 0.001f * sr);
            s = voiceFilter[v].processSample(s) * kGain[v] * kVoiceGain;

            crowdL += s * panGainL[v];
            crowdR += s * panGainR[v];

            driftPhase[v] += driftInc[v];
            if (driftPhase[v] >= twoPi) driftPhase[v] -= twoPi;

            vibPhase[v] += vibInc[v];
            if (vibPhase[v] >= twoPi) vibPhase[v] -= twoPi;
        }

        if (chR == nullptr)
        {
            crowdL = (crowdL + crowdR) * 0.7071f;
            crowdR = crowdL;
        }

        crowdL = crowdLowPass[0].processSample(crowdL);
        crowdR = crowdLowPass[1].processSample(crowdR);

        // ---- koro kompresoru (iki kanal birlikte calisir) ----
        const float cLevel = juce::jmax(std::abs(crowdL), std::abs(crowdR));
        compEnv += (cLevel - compEnv) * (cLevel > compEnv ? compAttack : compRelease);

        const float envDb = juce::Decibels::gainToDecibels(compEnv, -100.0f);
        const float overDb = envDb - kCompThresholdDb;
        const float grDb = (overDb > 0.0f) ? overDb * (1.0f - 1.0f / kCompRatio) : 0.0f;
        const float compGain = juce::Decibels::decibelsToGain(-grDb) * makeup;

        // tanh: asiri tepeleri yumusakca sinirlayan guvenlik
        crowdL = std::tanh(crowdL * compGain);
        crowdR = std::tanh(crowdR * compGain);

        // koro miktari: sqrt ile Mix'in ilk yarisinda da duyulur
        const float crowdAmt = std::sqrt(mix);
        const float cL = crowdL * crowdAmt;
        const float cR = crowdR * crowdAmt;
        const float dryGain = 1.0f - kDryReduce * mix;

        chL[i] = dL * dryGain + cL;
        if (chR != nullptr)
            chR[i] = dR * dryGain + cR;

        // kilise reverb'ine gonderilecek ses
        preDelay[0].push(cL + 0.4f * mix * dL);
        preDelay[1].push(cR + 0.4f * mix * dR);

        revL[(size_t)i] = preDelay[0].read(preDelaySamples);
        revR[(size_t)i] = preDelay[1].read(preDelaySamples);
    }

    if (chR != nullptr)
        churchReverb.processStereo(revL.data(), revR.data(), numSamples);
    else
        churchReverb.processMono(revL.data(), numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = gateBuf[(size_t)i] * kReverbReturn;

        chL[i] += revL[(size_t)i] * g;
        if (chR != nullptr)
            chR[i] += revR[(size_t)i] * g;
    }

    // ses bitti ve reverb kapali: icindeki eski yanki da silinir
    if (silentSamples >= silenceLimit && !reverbCleared)
    {
        churchReverb.reset();
        reverbCleared = true;
    }
}

bool ChurchFXAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* ChurchFXAudioProcessor::createEditor()
{
    return new ChurchFXAudioProcessorEditor(*this);
}

void ChurchFXAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void ChurchFXAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChurchFXAudioProcessor();
}