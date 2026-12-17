#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Stocking: a footswitch looper for the Pi rig. One switch does almost everything:
// tap to record, tap to play, tap to overdub, double-tap to stop, hold to empty the stocking.
class StockingProcessor : public juce::AudioProcessor
{
public:
    enum State { Empty = 0, Recording, Playing, Overdubbing, Stopped };
    enum Action { Main = 0, Stop, Undo, Clear, NumActions };

    StockingProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Stocking"; }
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

    // the editor's buttons go through here, so they behave exactly like the footswitch
    void requestPress (int action) { pending[action].fetch_add (1); }
    void requestRelease (int action) { pendingUp[action].fetch_add (1); }
    std::atomic<int> learnTarget { -1 };
    std::atomic<int> mapping[NumActions] { { -1 }, { -1 }, { -1 }, { -1 } }; // (type << 8) | number; type 1 note, 2 CC
    static juce::String describeMapping (int);

    // for the editor
    std::atomic<int> state { Empty }, layers { 0 }, flash { 0 };
    std::atomic<float> position { 0 }, loopSeconds { 0 }, inLevel { 0 }, loopLevelMeter { 0 };
    std::atomic<bool> canRedo { false };
    double maxSeconds() const { return 120.0; }

private:
    void press (int action, int sample);
    void release (int action, int sample);
    void doMain (int sample);
    void doStop();
    void doUndo();
    void doClear();
    void startDub();
    void endRecording();
    void handleMidi (const juce::MidiMessage&, int sample);

    std::vector<float> loop[2], undo[2];
    int loopLen = 0, recPos = 0, maxLen = 0, undoLen = 0;
    double pos = 0;
    bool undoValid = false;
    double sr = 44100.0;
    long now = 0;                       // running sample clock
    long mainDownAt = -1, lastMainTap = -1000000;
    bool mainHeldCleared = false;
    int stateBeforeTap = Empty;
    bool dubStartedByTap = false;
    std::atomic<int> pending[NumActions] {}, pendingUp[NumActions] {};
    juce::SmoothedValue<float> levelS;
    float dubGain = 1.0f;
};
