#pragma once
#include "PluginProcessor.h"

class RewindLook : public juce::LookAndFeel_V4
{
public:
    RewindLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

// Hold to rewind: press and release both matter, so it's not a normal button.
class HoldButton : public juce::Component
{
public:
    std::function<void (bool)> onChange;
    bool lit = false;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; if (onChange) onChange (true); repaint(); }
    void mouseUp (const juce::MouseEvent&) override { down = false; if (onChange) onChange (false); repaint(); }
private:
    bool down = false;
};

class RewindEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RewindEditor (RewindProcessor&);
    ~RewindEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    float spin = 0; // the clock hands, exposed for the snapshot test

private:
    void drawClock (juce::Graphics&, juce::Point<float>, float r);
    RewindProcessor& proc;
    RewindLook look;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    Knob past, size, density, spray, pitch, scatter, reverse, feedback, tone, width, mix;
    juce::TextButton freezeBtn { "FREEZE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt;
    HoldButton rewindBtn;
    struct Wisp { float x, y, v, ph; };
    std::vector<Wisp> wisps;
    juce::Random rng;
    float t = 0, frost = 0;
    juce::Point<float> clockCentre;
};
