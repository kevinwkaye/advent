#pragma once
#include "PluginProcessor.h"

class StockingLook : public juce::LookAndFeel_V4
{
public:
    StockingLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// A big on-screen footswitch: press and release are separate, so holding works like the real thing.
class FootButton : public juce::Component
{
public:
    std::function<void()> onDown, onUp;
    juce::String label, sub; juce::Colour colour { juce::Colours::white }; bool lit = false;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; if (onDown) onDown(); repaint(); }
    void mouseUp (const juce::MouseEvent&) override { down = false; if (onUp) onUp(); repaint(); }
private:
    bool down = false;
};

class StockingEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StockingEditor (StockingProcessor&);
    ~StockingEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    void drawFireplace (juce::Graphics&, juce::Rectangle<float>);
    void drawRing (juce::Graphics&, juce::Point<float>, float r);
    StockingProcessor& proc;
    StockingLook look;
    FootButton foot[StockingProcessor::NumActions];
    juce::TextButton learn[StockingProcessor::NumActions];
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    Knob level, fade;
    juce::TextButton monitorBtn { "Hear input" }, reverseBtn { "Reverse" }, halfBtn { "Half speed" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monitorAtt, reverseAtt, halfAtt;
    float t = 0, glow = 0, fire = 0;
    int lastFlash = 0;
    juce::Random rng;
    juce::Rectangle<float> fireArea;
    juce::Point<float> ringCentre;
};
