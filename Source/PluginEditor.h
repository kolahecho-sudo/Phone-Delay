#pragma once
#include "PluginProcessor.h"

// Свой вид крутилок: тёмная ручка + оранжевая дуга значения
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
};

class PhoneDelayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PhoneDelayEditor (PhoneDelayProcessor&);
    ~PhoneDelayEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (Knob& k, const juce::String& paramId, const juce::String& text, const juce::String& suffix);
    void drawPhone (juce::Graphics&, juce::Rectangle<float> r);
    void timerCallback() override { repaint (phoneArea); }
    float param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

    PhoneDelayProcessor& proc;
    KnobLookAndFeel knobLook;
    juce::Rectangle<int> phoneArea { 20, 55, 200, 330 };

    Knob lowCut, highCut, grit, phoneMix, time, feedback, delayMix, output;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhoneDelayEditor)
};
