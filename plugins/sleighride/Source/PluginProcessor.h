#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

// Sleighride: a little poly synth with an arpeggiator, sleigh bells on every note,
// and a preset list that should probably have been checked by someone sober.
struct SleighPreset
{
    const char* name; const char* tagline;
    int wave; float detune, sub, sherry, cutoff, reso, envAmt, a, d, s, r;
    bool arp; int mode, rate, oct; float gate, jingle, echo, level;
};

class SleighrideProcessor : public juce::AudioProcessor
{
public:
    SleighrideProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Sleighride"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const SleighPreset presets[];
    static const int numPresets;
    juce::MidiKeyboardState keyboard;

    // for the editor's sleigh
    std::atomic<int> arpSteps { 0 }, activeVoices { 0 }, jingles { 0 };
    std::atomic<float> outLevel { 0.0f };
    std::atomic<int> program { 0 };

private:
    struct Voice
    {
        int note = -1; bool held = false, sustained = false; float vel = 0;
        double ph[3] {}, fmPh = 0, subPh = 0; float env = 0; int stage = 0; // 0 off, 1 att, 2 dec, 3 sus, 4 rel
        float fEnv = 0, ic1 = 0, ic2 = 0, ic1b = 0, ic2b = 0; long age = 0; int offIn = -1;
        float drift = 0, driftTarget = 0, wob = 0, pan = 0;
    };
    void noteOn (int note, float vel, int offAfter = -1);
    void noteOff (int note);
    void handleMidi (const juce::MidiMessage&);
    void arpTick();
    float renderVoice (Voice&, float& r);

    Voice voices[10];
    std::vector<int> held; // notes held for the arp, in the order played
    bool sustain = false, lastSwitch = false;
    std::vector<int> latched;
    double sr = 44100.0, arpPos = 0; int arpIdx = 0, arpDir = 1, gallop = 0; long ageCounter = 0;
    float bend = 1.0f, modWheel = 0.0f;
    juce::Random rng;
    // sleigh bells
    struct Bell { float env = 0, amp = 0; int next[3] { -1, -1, -1 }; float nextAmp[3] {}; float bp1a = 0, bp1b = 0, bp2a = 0, bp2b = 0, bp3a = 0, bp3b = 0; } bell;
    void triggerBell (float vel);
    float renderBell();
    // ping-pong echo
    std::vector<float> dlL, dlR; int dlPos = 0; float echoLpL = 0, echoLpR = 0;
    juce::SmoothedValue<float> cutS, levelS;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0;
    double hostBpm = 0;
};
