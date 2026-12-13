#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Krampus: an evil octave fuzz. Octave up, octave down, a gate that chews, and a face that gets angrier.
class KrampusProcessor : public juce::AudioProcessor
{
public:
    KrampusProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Krampus"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> outLevel { 0.0f }; // peak, for the face
    std::atomic<float> inLevel { 0.0f };

private:
    struct Chan
    {
        float hpIn = 0, hpInX = 0, dcY = 0, dcX = 0, lpSub = 0, subLp1 = 0, subLp2 = 0, env = 0, tone = 0, gateEnv = 0;
        float lastSign = 1, flip = 1;
    };
    Chan ch[2];
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    double sr = 44100.0, osr = 176400.0;
    bool lastPress = false;
    juce::SmoothedValue<float> fuzzS, levelS;
};
