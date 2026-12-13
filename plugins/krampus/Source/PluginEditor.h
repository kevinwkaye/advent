#pragma once
#include "PluginProcessor.h"

class KrampusLook : public juce::LookAndFeel_V4
{
public:
    KrampusLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class KrampusEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KrampusEditor (KrampusProcessor&);
    ~KrampusEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    float anger = 0; // 0..1, exposed for the snapshot test

private:
    void drawFace (juce::Graphics&, juce::Rectangle<float>);
    KrampusProcessor& proc;
    KrampusLook look;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    Knob fuzz, octave, sub, tone, gate, level;
    juce::TextButton naughtyBtn { "NAUGHTY" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> naughtyAtt;
    struct Ash { float x, y, v, r; };
    std::vector<Ash> ash;
    juce::Random rng;
    float t = 0;
    juce::Rectangle<float> faceArea;
};
