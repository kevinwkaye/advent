#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Tantrum: an effect with emotional problems.
// Play too hard and it throws a fit (stutter, tape stop, backwards, or full meltdown),
// then sulks for a bit (quieter and duller) before calming down again.
class TantrumProcessor : public juce::AudioProcessor
{
public:
    enum Mood { Stutter = 0, TapeStop, Backwards, Meltdown, Surprise };
    enum State { Calm = 0, Fit, Sulk };

    TantrumProcessor();
    ~TantrumProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Tantrum"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // read by the editor
    std::atomic<float> envelopeLevel { 0.0f };
    std::atomic<int> uiState { Calm };
    std::atomic<int> uiMood { Stutter };
    std::atomic<int> tantrumCount { 0 };
    std::atomic<float> fitProgress { 0.0f };

private:
    void startFit (double bpm);
    float readHist (int ch, double pos) const;

    juce::AudioBuffer<float> hist;
    int histLen = 1, writePos = 0;
    double sr = 44100.0;

    float env = 0.0f, envRelease = 0.999f;
    int state = Calm, mood = Stutter;
    int fitPos = 0, fitLen = 1, sulkPos = 0, sulkLen = 1, cooldown = 0;
    int trigPos = 0, sliceLen = 1, capture = 1;
    double readPos = 0.0;
    float xfade = 0.0f, xfadeCoef = 0.99f;
    float lp[2] { 0.0f, 0.0f }, hold[2] { 0.0f, 0.0f };
    int holdCounter = 0, tail = 0;
    bool lastProvoke = false;
    juce::Random rng;
};
