#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../../tantrum/Source/PluginProcessor.h"
#include "../../krampus/Source/PluginProcessor.h"
#include "../../tinsel/Source/PluginProcessor.h"
#include "../../rewind/Source/PluginProcessor.h"
#include "../../snowglobe/Source/PluginProcessor.h"
#include "../../stocking/Source/PluginProcessor.h"

// Yuletide Rig: the whole month on one board. Six of the advent plugins run inside it,
// in series, each with a stomp switch, plus two LFOs, an envelope follower, a random
// source and the expression pedal feeding a four-slot mod matrix.
class YuletideRigProcessor : public juce::AudioProcessor
{
public:
    enum Slot { Tantrum = 0, Krampus, Tinsel, Rewind, Snowglobe, Stocking, NumSlots };
    enum Source { SrcOff = 0, SrcLfo1, SrcLfo2, SrcExpression, SrcEnvelope, SrcRandom, NumSources };
    enum FsTarget { FsLooper = 0, FsFreeze, FsNaughty, FsTangle, FsTantrum };

    struct Knob { const char* id; const char* name; int slot; const char* subId; };
    static const std::vector<Knob>& knobs();
    static const char* slotName (int s);
    static const char* slotId (int s);
    static juce::StringArray sourceNames();
    static juce::StringArray destNames();
    static constexpr int NumMods = 4;
    static constexpr const char* phrase = "THEBESTTONEWASINSIDEYOUALLALONG";

    YuletideRigProcessor();
    ~YuletideRigProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Yuletide Rig"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessor* sub (int s) { return subs[(size_t) s]; }
    bool tryUnlock (const juce::String& guess);
    bool isUnlocked() const { return unlocked.load(); }

    // live values for the editor
    std::atomic<float> effective[32] {};     // per knob, normalised after modulation
    std::atomic<float> srcValue[NumSources] {};
    std::atomic<float> inLevel { 0 }, outLevel { 0 };
    std::atomic<int> stompFlash { 0 };

    TantrumProcessor tantrum;
    KrampusProcessor krampus;
    TinselProcessor tinsel;
    RewindProcessor rewind;
    SnowglobeProcessor snowglobe;
    StockingProcessor stocking;

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyPreset (int index);

    std::array<juce::AudioProcessor*, NumSlots> subs;
    std::vector<juce::RangedAudioParameter*> knobParams;      // rig side
    std::vector<juce::AudioProcessorParameter*> subParams;    // sub side
    std::vector<float> miracle;                              // secret morph targets
    juce::AudioProcessorParameter* subMood = nullptr;
    juce::AudioProcessorParameter* subTinselMode = nullptr;
    juce::AudioProcessorParameter* subReverse = nullptr;

    std::array<juce::AudioBuffer<float>, NumSlots> dryCopy;
    std::array<juce::LinearSmoothedValue<float>, NumSlots> blend;
    std::array<juce::MidiBuffer, NumSlots> subMidi;
    juce::LinearSmoothedValue<float> outGain;
    double sr = 44100, lfo1 = 0, lfo2 = 0;
    float env = 0, expression = 0, randomValue = 0;
    juce::Random rng;
    std::atomic<bool> unlocked { false };
    int currentProgram = 0;
};
