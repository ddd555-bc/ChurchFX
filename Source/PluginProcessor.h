#pragma once

#include <JuceHeader.h>

class ChurchFXAudioProcessor : public juce::AudioProcessor
{
public:
    ChurchFXAudioProcessor();
    ~ChurchFXAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts{ *this, nullptr, "PARAMETERS", createParameterLayout() };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    struct DelayBuffer
    {
        std::vector<float> data;
        int writePos = 0;

        void prepare(int size)
        {
            data.assign((size_t)size, 0.0f);
            writePos = 0;
        }

        void push(float x)
        {
            data[(size_t)writePos] = x;
            if (++writePos >= (int)data.size())
                writePos = 0;
        }

        float read(float delaySamples) const
        {
            const int size = (int)data.size();
            float pos = (float)(writePos - 1) - delaySamples;
            while (pos < 0.0f)
                pos += (float)size;

            int i0 = (int)pos;
            const float frac = pos - (float)i0;
            int i1 = i0 + 1;
            if (i0 >= size) i0 -= size;
            if (i1 >= size) i1 -= size;

            return data[(size_t)i0] * (1.0f - frac) + data[(size_t)i1] * frac;
        }
    };

    using Filter = juce::dsp::IIR::Filter<float>;

    // 10 sarkici (sayiyi degistirirsen .cpp'deki kVoices de degismeli)
    DelayBuffer inDelay;
    DelayBuffer preDelay[2];
    Filter voiceFilter[10];
    Filter crowdLowPass[2];

    double driftPhase[10] = {};
    double vibPhase[10] = {};
    float panGainL[10] = {};
    float panGainR[10] = {};

    juce::Reverb churchReverb;
    std::vector<float> revL, revR;
    std::vector<float> gateBuf;

    float compEnv = 0.0f;
    float gateEnv = 0.0f;
    int silentSamples = 0;
    bool reverbCleared = true;

    std::atomic<float>* mixParam = nullptr;
    juce::SmoothedValue<float> mixSmoothed;

    double currentSampleRate = 44100.0;
    float preDelaySamples = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChurchFXAudioProcessor)
};