#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class LineKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
        float sliderPosProportional, float rotaryStartAngle,
        float rotaryEndAngle, juce::Slider& slider) override;
};

class ChurchFXAudioProcessorEditor : public juce::AudioProcessorEditor,
    private juce::Timer
{
public:
    ChurchFXAudioProcessorEditor(ChurchFXAudioProcessor&);
    ~ChurchFXAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    ChurchFXAudioProcessor& audioProcessor;

    LineKnobLookAndFeel lineLookAndFeel;
    juce::Slider mixSlider;
    juce::AudioProcessorValueTreeState::SliderAttachment mixAttachment{ audioProcessor.apvts, "mix", mixSlider };

    float phase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChurchFXAudioProcessorEditor)
};