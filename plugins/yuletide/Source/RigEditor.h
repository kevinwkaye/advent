#pragma once
#include "RigProcessor.h"

class RigLook : public juce::LookAndFeel_V4
{
public:
    RigLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    bool golden = false;
};

// A knob with a little ring showing where the mod matrix has pushed it.
class RigKnob : public juce::Component
{
public:
    RigKnob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, std::function<float()> eff, juce::Colour);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::Label label;
    std::function<float()> effective;
    juce::Colour colour;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Pedal : public juce::Component
{
public:
    Pedal (YuletideRigProcessor&, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::OwnedArray<RigKnob> knobs;
    juce::TextButton stomp;
    juce::ComboBox choice;
    juce::ToggleButton toggle;
    int slot;
    bool showChoice = false, showToggle = false;
    juce::Colour body, ink;
private:
    YuletideRigProcessor& proc;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stompAtt, toggleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> choiceAtt;
};

class YuletideRigEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit YuletideRigEditor (YuletideRigProcessor&);
    ~YuletideRigEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresets();
    void setUnlockedLook();

    YuletideRigProcessor& proc;
    RigLook look;
    juce::OwnedArray<Pedal> pedals;
    juce::ComboBox preset, fsTarget, order;
    juce::OwnedArray<juce::ComboBox> modSrc, modDst;
    juce::OwnedArray<juce::Slider> modAmt;
    std::unique_ptr<RigKnob> lfo1, lfo2, output, miracle;
    juce::TextEditor password;
    juce::Label tagLabel;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtts;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtts;
    int lastProgram = -1, shake = 0;
    float twinkle = 0;
    bool wasUnlocked = false;
};
