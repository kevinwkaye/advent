#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Tinsel: a wobbly tape chorus / vibrato. Wow, flutter, age, and a footswitch that tangles the tape.
class TinselProcessor : public juce::AudioProcessor
{
public:
    TinselProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tinsel"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> wobbleMeter { 0.0f };  // current modulation, -1..1, for the reels
    std::atomic<float> tapeSpeed { 1.0f };    // 1 = normal, 0 = stopped
    std::atomic<bool> tangleHeld { false };    // footswitch / button

private:
    std::vector<float> bufL, bufR;
    int w = 0;
    double sr = 44100.0;
    float lfoPhase = 0, flPhase1 = 0, flPhase2 = 0;
    float wowState = 0, wowTarget = 0; int wowCount = 0;
    float flNoise = 0;
    float extraDelay = 0, speed = 1;          // tangle
    float lpL = 0, lpR = 0, hpL = 0, hpR = 0;
    juce::SmoothedValue<float> depthS, mixS, expS;
    juce::Random rng;
    float read (const std::vector<float>& b, float d) const;
};
