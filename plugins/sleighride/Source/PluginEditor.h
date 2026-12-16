#pragma once
#include "PluginProcessor.h"

class SleighLook : public juce::LookAndFeel_V4
{
public:
    SleighLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

class SleighrideEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SleighrideEditor (SleighrideProcessor&);
    ~SleighrideEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    float sleighX = 0.15f; // exposed for the snapshot test

private:
    void drawSky (juce::Graphics&, juce::Rectangle<float>);
    void drawSleigh (juce::Graphics&, float x, float y, float u);
    void refreshPreset();
    SleighrideProcessor& proc;
    SleighLook look;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; int colour = 0; };
    Knob detune, sub, sherry, cutoff, reso, envamt, jingle, echo, level, attack, decay, sustain, release, arpoct, arpgate, bpm;
    struct Combo { juce::ComboBox c; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> a; };
    Combo wave, arpmode, arprate;
    juce::TextButton arpBtn { "ARP" }, prevBtn { "<" }, nextBtn { ">" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> arpAtt;
    juce::ComboBox presetBox;
    juce::MidiKeyboardComponent keys;
    struct Flake { float x, y, v, r; };
    std::vector<Flake> snow;
    struct Spark { float x, y, vx, vy, life; };
    std::vector<Spark> sparks;
    juce::Random rng;
    float t = 0, legPhase = 0, bob = 0, nose = 0;
    int lastSteps = 0, lastJingles = 0, shownProgram = -1;
    juce::Rectangle<float> skyArea;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;
};
