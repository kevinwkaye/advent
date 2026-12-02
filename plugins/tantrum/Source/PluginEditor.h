#pragma once
#include "PluginProcessor.h"

class TantrumLook : public juce::LookAndFeel_V4
{
public:
    TantrumLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
};

class TantrumEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TantrumEditor (TantrumProcessor&);
    ~TantrumEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void timerCallback() override;

private:
    void drawFace (juce::Graphics&, juce::Rectangle<float>);

    TantrumProcessor& proc;
    TantrumLook look;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    Knob temper, length, sulk, cooldown, mix;
    juce::ComboBox mood;
    juce::Label moodLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> moodAtt;
    juce::TextButton provoke { "PROVOKE" };

    int shownState = -1, lineIdx = 0;
    float rage = 0.0f, meter = 0.0f, shake = 0.0f;
    juce::String line;
    juce::Random rng;
};
