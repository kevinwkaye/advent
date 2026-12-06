#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Snowglobe: a shimmer reverb you can freeze and shake.
class SnowglobeProcessor : public juce::AudioProcessor
{
public:
    SnowglobeProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Snowglobe"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void shake(); // randomise, gently

    std::atomic<float> wetLevelMeter { 0.0f };
    std::atomic<int> shakeCount { 0 };

private:
    struct Shifter // octave-up pitch shifter: two crossfaded read heads
    {
        std::vector<float> buf; int w = 0; float phase = 0.0f, win = 2048.0f;
        void prepare (double sr) { buf.assign ((size_t) (sr * 0.2), 0.0f); w = 0; phase = 0.0f; win = (float) (sr * 0.06); }
        float process (float x, float ratio);
    };
    juce::Reverb reverb;
    Shifter shL, shR;
    std::vector<float> fbL, fbR; // last block of wet, fed back through the shifter
    float lpL = 0, lpR = 0, fbEnv = 0;
    double sr = 44100.0;
    bool lastFreezeNote = false;
    juce::Random rng;
};
