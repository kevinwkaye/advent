#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Rewind: a granular time machine. It's always listening to the last eight seconds,
// and plays you little grains of the past. Freeze stops time; hold the switch to rewind it.
class RewindProcessor : public juce::AudioProcessor
{
public:
    RewindProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Rewind"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static constexpr double historySeconds = 8.0;

    // the editor's Rewind button and the footswitch both come through here
    std::atomic<bool> rewindHeld { false };

    // for the editor
    static constexpr int overviewSize = 256;
    std::atomic<float> overview[overviewSize] {};   // peak per slice of history, circular
    std::atomic<int> overviewHead { 0 };            // the slice being written now
    struct GrainView { float age, len, amp; };      // age in seconds back from now
    static constexpr int maxGrainView = 48;
    GrainView grainView[maxGrainView] {};
    std::atomic<int> grainViewCount { 0 };
    std::atomic<float> rewindAmount { 0 }, outLevel { 0 };

private:
    struct Grain { bool on = false; double pos = 0, rate = 1; int len = 0, age = 0; float pan = 0, amp = 1; };
    void spawnGrain();
    void handleMidi (const juce::MidiMessage&);

    std::vector<float> hist[2];
    int histLen = 0, writePos = 0;
    double sr = 44100.0;
    Grain grains[64];
    double untilNext = 0;
    double rewindOffset = 0, rewindSpeed = 0; // seconds pulled back by the rewind, and how fast
    bool lastPress = false; long pressAt = -1, now = 0; bool holding = false;
    juce::Random rng;
    juce::SmoothedValue<float> timeS, mixS;
    float lpL = 0, lpR = 0;
    int ovCounter = 0; float ovPeak = 0; int ovIndex = 0;
};
