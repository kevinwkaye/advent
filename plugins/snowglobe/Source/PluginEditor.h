#pragma once
#include "PluginProcessor.h"

class GlobeLook : public juce::LookAndFeel_V4
{
public:
    GlobeLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class SnowglobeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SnowglobeEditor (SnowglobeProcessor&);
    ~SnowglobeEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void timerCallback() override;
    void doShake (float strength);

private:
    struct Flake { float x, y, vx, vy, r; };
    SnowglobeProcessor& proc;
    GlobeLook look;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    Knob size, damp, shimmer, tone, width, mix;
    juce::TextButton freezeBtn { "FREEZE" }, shakeBtn { "SHAKE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt;
    std::vector<Flake> flakes;
    juce::Rectangle<float> globe;
    juce::Point<float> lastDrag;
    int seenShakes = 0;
    float glow = 0;
    juce::Random rng;
};
