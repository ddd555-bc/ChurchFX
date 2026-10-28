#include "PluginProcessor.h"
#include "PluginEditor.h"

static const juce::Colour kBg(0xff001531);   // arka plan
static const juce::Colour kArchFill(0xff03234a);   // kemer ici, siyah cizgi gorunsun diye biraz acik
static const juce::Colour kInk(0xff000000);   // cizgiler
static const juce::Colour kWhite(0xffffffff);
static const juce::Colour kKnobFace(0xffd8dde6);   // dugme yuzu

//==============================================================================
void LineKnobLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
    float sliderPosProportional, float rotaryStartAngle,
    float rotaryEndAngle, juce::Slider&)
{
    const float cx = (float)x + (float)width * 0.5f;
    const float cy = (float)y + (float)height * 0.5f;
    const float r = (float)juce::jmin(width, height) * 0.5f - 14.0f;   // yay disari tasmasin

    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // dugme yuzu
    g.setColour(kKnobFace);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

    // dis halka
    g.setColour(kInk);
    g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 2.5f);

    // ic halka
    const float ri = r * 0.68f;
    g.setColour(kInk.withAlpha(0.55f));
    g.drawEllipse(cx - ri, cy - ri, ri * 2.0f, ri * 2.0f, 1.4f);

    // acik iz (siyah yay bunun uzerinde gorunur)
    const float rt = r + 7.0f;
    juce::Path track;
    track.addCentredArc(cx, cy, rt, rt, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(kKnobFace.withAlpha(0.9f));
    g.strokePath(track, juce::PathStrokeType(7.0f));

    // siyah deger yayi
    juce::Path value;
    value.addCentredArc(cx, cy, rt, rt, 0.0f, rotaryStartAngle, angle, true);
    g.setColour(kInk);
    g.strokePath(value, juce::PathStrokeType(3.5f));

    // gosterge cizgisi
    const float x1 = cx + std::sin(angle) * (ri * 0.30f);
    const float y1 = cy - std::cos(angle) * (ri * 0.30f);
    const float x2 = cx + std::sin(angle) * (r * 0.92f);
    const float y2 = cy - std::cos(angle) * (r * 0.92f);
    g.setColour(kInk);
    g.drawLine(x1, y1, x2, y2, 3.5f);
}

//==============================================================================
ChurchFXAudioProcessorEditor::ChurchFXAudioProcessorEditor(ChurchFXAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    mixSlider.setLookAndFeel(&lineLookAndFeel);
    mixSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    mixSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    mixSlider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
        juce::MathConstants<float>::pi * 2.75f,
        true);
    mixSlider.setDoubleClickReturnValue(true, 0.5);
    addAndMakeVisible(mixSlider);

    setSize(300, 380);
    startTimerHz(30);
}

ChurchFXAudioProcessorEditor::~ChurchFXAudioProcessorEditor()
{
    stopTimer();
    mixSlider.setLookAndFeel(nullptr);
}

void ChurchFXAudioProcessorEditor::timerCallback()
{
    phase += 0.15f;
    repaint();
}

void ChurchFXAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBg);

    const float mix = (float)mixSlider.getValue();
    const float cx = 150.0f;
    const float baseY = 350.0f;

    // ---- hafif yildizlar ----
    for (int i = 0; i < 45; ++i)
    {
        const float sx = std::fmod(37.0f + (float)i * 71.3f, 296.0f) + 2.0f;
        const float sy = std::fmod(11.0f + (float)i * 53.7f, 356.0f) + 8.0f;

        if (sy < 38.0f)
            continue;   // baslik yazisinin ustune yildiz koyma

        const float tw = 0.5f + 0.5f * std::sin(phase * (0.30f + 0.05f * (float)(i % 7)) + (float)i * 1.7f);
        const float alpha = 0.12f + 0.50f * tw * ((i % 3 == 0) ? 1.0f : 0.7f);
        const float size = (i % 5 == 0) ? 2.4f : 1.6f;

        g.setColour(kWhite.withAlpha(alpha));
        g.fillEllipse(sx - size * 0.5f, sy - size * 0.5f, size, size);
    }

    // ---- baslik ----
    g.setColour(kWhite);
    g.setFont(juce::FontOptions(18.0f));
    g.drawText("churchfx by ddd555", juce::Rectangle<int>(0, 10, 300, 26), juce::Justification::centred);

    // ---- gotik kemerler (siyah cizgi, hafif acik ic dolgu) ----
    auto drawArch = [&](float halfW, float springY, float apexY)
        {
            const float ctrlY = apexY + (springY - apexY) * 0.45f;

            juce::Path p;
            p.startNewSubPath(cx - halfW, baseY);
            p.lineTo(cx - halfW, springY);
            p.quadraticTo(cx - halfW, ctrlY, cx, apexY);
            p.quadraticTo(cx + halfW, ctrlY, cx + halfW, springY);
            p.lineTo(cx + halfW, baseY);
            p.closeSubPath();

            g.setColour(kArchFill);
            g.fillPath(p);

            g.setColour(kInk);
            g.strokePath(p, juce::PathStrokeType(2.2f));
        };

    drawArch(110.0f, 210.0f, 60.0f);
    drawArch(88.0f, 215.0f, 85.0f);
    drawArch(66.0f, 222.0f, 112.0f);

    // ---- yukari yukselen beyaz noktalar: sarkicilar ----
    for (int v = 0; v < 10; ++v)
    {
        const float dx = cx + ((float)v - 4.5f) * 13.0f;
        const float rise = std::fmod(phase * 6.0f + (float)v * 31.0f, 210.0f);
        const float dy = 340.0f - rise;
        const float a = mix * 0.65f * (1.0f - rise / 210.0f);

        g.setColour(kWhite.withAlpha(juce::jlimit(0.0f, 1.0f, a)));
        g.fillEllipse(dx - 2.0f, dy - 2.0f, 4.0f, 4.0f);
    }

    // ---- MIX yazisi ----
    const juce::String label = "MIX  " + juce::String(juce::roundToInt(mix * 100.0f)) + " %";
    g.setColour(kWhite);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText(label, juce::Rectangle<int>(80, 324, 140, 20), juce::Justification::centred);
}

void ChurchFXAudioProcessorEditor::resized()
{
    // merkez (150, 260) ayni kaldi, kutu buyutuldu ki yay kirpilmasin
    mixSlider.setBounds(94, 204, 112, 112);
}