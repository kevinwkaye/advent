#pragma once
#include "PluginProcessor.h"

class TinselLook : public juce::LookAndFeel_V4
{
public:
    TinselLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class TinselEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TinselEditor (TinselProcessor&);
    ~TinselEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    TinselProcessor& proc;
    TinselLook look;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    Knob rate, depth, wow, flutter, age, mix;
    juce::Slider expSlider; juce::Label expLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> expAtt;
    juce::ComboBox target;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt;
    juce::TextButton modeBtn { "CHORUS" }, tangleBtn { "TANGLE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> modeAtt;
    juce::Rectangle<float> tape;
    float reelAngle = 0, sway = 0, t = 0;
};
