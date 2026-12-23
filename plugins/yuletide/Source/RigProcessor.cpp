#include "RigProcessor.h"
#include "RigEditor.h"

using namespace juce;

const std::vector<YuletideRigProcessor::Knob>& YuletideRigProcessor::knobs()
{
    static const std::vector<Knob> k {
        { "t_temper",  "Temper",  Tantrum,   "temper" },
        { "t_mix",     "Mix",     Tantrum,   "mix" },
        { "k_fuzz",    "Fuzz",    Krampus,   "fuzz" },
        { "k_octave",  "Octave",  Krampus,   "octave" },
        { "k_tone",    "Tone",    Krampus,   "tone" },
        { "n_rate",    "Rate",    Tinsel,    "rate" },
        { "n_depth",   "Depth",   Tinsel,    "depth" },
        { "n_mix",     "Mix",     Tinsel,    "mix" },
        { "r_past",    "Past",    Rewind,    "past" },
        { "r_pitch",   "Pitch",   Rewind,    "pitch" },
        { "r_clouds",  "Clouds",  Rewind,    "feedback" },
        { "r_mix",     "Mix",     Rewind,    "mix" },
        { "s_size",    "Size",    Snowglobe, "size" },
        { "s_shimmer", "Shimmer", Snowglobe, "shimmer" },
        { "s_mix",     "Mix",     Snowglobe, "mix" },
        { "l_level",   "Loop",    Stocking,  "level" },
    };
    return k;
}

const char* YuletideRigProcessor::slotName (int s)
{
    static const char* n[] { "Tantrum", "Krampus", "Tinsel", "Rewind", "Snowglobe", "Stocking" };
    return n[s];
}
const char* YuletideRigProcessor::slotId (int s)
{
    static const char* n[] { "tantrum", "krampus", "tinsel", "rewind", "snowglobe", "stocking" };
    return n[s];
}
StringArray YuletideRigProcessor::sourceNames() { return { "Off", "LFO 1", "LFO 2", "Expression", "Envelope", "Random" }; }
StringArray YuletideRigProcessor::destNames()
{
    StringArray a;
    for (auto& k : knobs()) a.add (String (slotName (k.slot)) + " " + k.name);
    return a;
}

static AudioProcessorParameter* findSubParam (AudioProcessor& p, const String& id)
{
    for (auto* prm : p.getParameters())
        if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm))
            if (w->paramID == id) return prm;
    jassertfalse; return nullptr;
}

YuletideRigProcessor::YuletideRigProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "YULETIDE", createLayout())
{
    subs = { &tantrum, &krampus, &tinsel, &rewind, &snowglobe, &stocking };
    for (auto& k : knobs())
    {
        knobParams.push_back (apvts.getParameter (k.id));
        subParams.push_back (findSubParam (*subs[(size_t) k.slot], k.subId));
    }
    subMood = findSubParam (tantrum, "mood");
    subTinselMode = findSubParam (tinsel, "mode");
    subReverse = findSubParam (stocking, "reverse");

    // the secret morph: a gentle, glittery version of the whole rig
    auto norm = [this] (const char* id, float v) { for (size_t i = 0; i < knobs().size(); ++i) if (String (knobs()[i].id) == id) return dynamic_cast<RangedAudioParameter*> (subParams[i])->convertTo0to1 (v); return 0.0f; };
    miracle = { norm ("t_temper", -48.0f), norm ("t_mix", 0.0f), norm ("k_fuzz", 0.22f), norm ("k_octave", 0.25f), norm ("k_tone", 0.62f),
                norm ("n_rate", 0.45f), norm ("n_depth", 0.5f), norm ("n_mix", 0.5f),
                norm ("r_past", 2.2f), norm ("r_pitch", 12.0f), norm ("r_clouds", 0.45f), norm ("r_mix", 0.4f),
                norm ("s_size", 0.92f), norm ("s_shimmer", 0.65f), norm ("s_mix", 0.5f), norm ("l_level", 0.0f) };
    for (auto& e : effective) e = 0.0f;
    applyPreset (0);
}

AudioProcessorValueTreeState::ParameterLayout YuletideRigProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    // knobs mirror the real plugin's parameter, so the text reads in its own units
    for (auto& k : knobs())
    {
        auto* sp = dynamic_cast<RangedAudioParameter*> (findSubParam (*std::array<AudioProcessor*, NumSlots> { &tantrum, &krampus, &tinsel, &rewind, &snowglobe, &stocking }[(size_t) k.slot], k.subId));
        const float def = sp->getDefaultValue();
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { k.id, 1 }, String (slotName (k.slot)) + " " + k.name, NormalisableRange<float> (0.0f, 1.0f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([sp] (float v, int) { return sp->getText (v, 12) + (sp->getLabel().isNotEmpty() ? " " + sp->getLabel() : String()); })));
    }
    const bool defOn[NumSlots] { false, true, true, true, true, true };
    for (int s = 0; s < NumSlots; ++s)
        l.add (std::make_unique<AudioParameterBool> (ParameterID { String (slotId (s)) + "_on", 1 }, String (slotName (s)) + " On", defOn[s]));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "t_mood", 1 }, "Tantrum Mood", StringArray { "Stutter", "Tape Stop", "Backwards", "Meltdown", "Surprise Me" }, 4));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "n_mode", 1 }, "Tinsel Mode", StringArray { "Chorus", "Vibrato" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "l_reverse", 1 }, "Loop Reverse", false));
    NormalisableRange<float> rate (0.02f, 10.0f, 0.001f); rate.setSkewForCentre (0.6f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfo1", 1 }, "LFO 1 Rate", rate, 0.25f, AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfo2", 1 }, "LFO 2 Rate", rate, 1.5f, AudioParameterFloatAttributes().withLabel ("Hz")));
    for (int m = 0; m < NumMods; ++m)
    {
        const String n (m + 1);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "m" + n + "_src", 1 }, "Mod " + n + " Source", sourceNames(), 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "m" + n + "_dst", 1 }, "Mod " + n + " Destination", destNames(), 0));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "m" + n + "_amt", 1 }, "Mod " + n + " Amount", NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fs_target", 1 }, "Footswitch", StringArray { "Looper (Stocking)", "Freeze / Rewind", "Naughty (Krampus)", "Tangle (Tinsel)", "Provoke (Tantrum)" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "order", 1 }, "Looper Position", StringArray { "Looper last", "Looper first" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 12.0f, 0.01f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "miracle", 1 }, "Inside You", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    return l;
}

bool YuletideRigProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo()
        && (l.getMainInputChannelSet() == AudioChannelSet::stereo() || l.getMainInputChannelSet() == AudioChannelSet::mono());
}

void YuletideRigProcessor::prepareToPlay (double s, int block)
{
    sr = s;
    for (auto* p : subs) { p->setPlayConfigDetails (2, 2, s, block); p->prepareToPlay (s, block); }
    for (int i = 0; i < NumSlots; ++i)
    {
        dryCopy[(size_t) i].setSize (2, block);
        blend[(size_t) i].reset (s, 0.03);
        const bool on = apvts.getRawParameterValue (String (slotId (i)) + "_on")->load() > 0.5f;
        blend[(size_t) i].setCurrentAndTargetValue (on ? 1.0f : 0.0f);
    }
    outGain.reset (s, 0.05);
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));
}

bool YuletideRigProcessor::tryUnlock (const String& guess)
{
    String g; for (auto c : guess.toUpperCase()) if (CharacterFunctions::isLetter (c)) g += c;
    if (g == phrase) { unlocked = true; return true; }
    return false;
}

void YuletideRigProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    inLevel = jmax (inLevel.load() * 0.9f, buffer.getMagnitude (0, n));

    // --- MIDI: expression feeds the matrix, everything else is the footswitch for one pedal
    const int fs = (int) apvts.getRawParameterValue ("fs_target")->load();
    static const int fsSlot[] { Stocking, Rewind, Krampus, Tinsel, Tantrum };
    for (auto& b : subMidi) b.clear();
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isController() && (msg.getControllerNumber() == 4 || msg.getControllerNumber() == 11)) { expression = msg.getControllerValue() / 127.0f; continue; }
        if (msg.isNoteOnOrOff() || msg.isController())
        {
            subMidi[(size_t) fsSlot[jlimit (0, 4, fs)]].addEvent (msg, m.samplePosition);
            if (msg.isNoteOn() || (msg.isController() && msg.getControllerValue() >= 64)) stompFlash = 12;
        }
    }

    // --- mod sources (block rate is plenty for knobs)
    const double dt = n / sr;
    lfo1 += dt * apvts.getRawParameterValue ("lfo1")->load(); lfo1 -= std::floor (lfo1);
    const double prev2 = lfo2;
    lfo2 += dt * apvts.getRawParameterValue ("lfo2")->load(); lfo2 -= std::floor (lfo2);
    if (lfo2 < prev2) randomValue = rng.nextFloat() * 2.0f - 1.0f;
    const float pk = buffer.getMagnitude (0, n);
    env = pk > env ? env + (pk - env) * 0.6f : env * (float) std::exp (-dt / 0.18);
    float src[NumSources];
    src[SrcOff] = 0; src[SrcLfo1] = (float) std::sin (lfo1 * MathConstants<double>::twoPi);
    src[SrcLfo2] = (float) (lfo2 < 0.5 ? lfo2 * 4.0 - 1.0 : 3.0 - lfo2 * 4.0);
    src[SrcExpression] = expression; src[SrcEnvelope] = jmin (1.0f, env * 3.0f); src[SrcRandom] = randomValue;
    for (int i = 0; i < NumSources; ++i) srcValue[i] = src[i];

    const float mir = unlocked ? apvts.getRawParameterValue ("miracle")->load() : 0.0f;
    std::vector<float> eff (knobs().size());
    for (size_t i = 0; i < eff.size(); ++i)
        eff[i] = knobParams[i]->getValue() + (miracle[i] - knobParams[i]->getValue()) * mir;
    for (int m = 0; m < NumMods; ++m)
    {
        const String id ("m" + String (m + 1));
        const int s = (int) apvts.getRawParameterValue (id + "_src")->load();
        if (s == SrcOff) continue;
        const int d = (int) apvts.getRawParameterValue (id + "_dst")->load();
        eff[(size_t) d] += apvts.getRawParameterValue (id + "_amt")->load() * src[s];
    }
    for (size_t i = 0; i < eff.size(); ++i)
    {
        const float v = jlimit (0.0f, 1.0f, eff[i]);
        if (std::abs (subParams[i]->getValue() - v) > 1.0e-5f) subParams[i]->setValue (v);
        effective[i] = v;
    }
    subMood->setValue (apvts.getParameter ("t_mood")->getValue());
    subTinselMode->setValue (apvts.getParameter ("n_mode")->getValue());
    subReverse->setValue (apvts.getParameter ("l_reverse")->getValue());

    // --- the board
    const bool looperFirst = apvts.getRawParameterValue ("order")->load() > 0.5f;
    static const int orderA[] { Tantrum, Krampus, Tinsel, Rewind, Snowglobe, Stocking };
    static const int orderB[] { Stocking, Tantrum, Krampus, Tinsel, Rewind, Snowglobe };
    for (int k = 0; k < NumSlots; ++k)
    {
        const int s = looperFirst ? orderB[k] : orderA[k];
        auto& b = blend[(size_t) s];
        bool on = apvts.getRawParameterValue (String (slotId (s)) + "_on")->load() > 0.5f;
        if (mir > 0.01f && (s == Tinsel || s == Rewind || s == Snowglobe)) on = true;
        if (s == Tantrum && mir > 0.5f) on = false;
        b.setTargetValue (on ? 1.0f : 0.0f);
        if (! b.isSmoothing() && b.getCurrentValue() < 1.0e-4f) continue;   // fully off: skip, saves the Pi some work

        auto* p = subs[(size_t) s];
        p->setPlayHead (getPlayHead());
        auto& dry = dryCopy[(size_t) s];
        dry.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);
        p->processBlock (buffer, subMidi[(size_t) s]);
        if (b.isSmoothing() || b.getCurrentValue() < 0.9999f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = b.getNextValue();
                for (int c = 0; c < 2; ++c)
                {
                    const float d = dry.getSample (c, i);
                    buffer.setSample (c, i, d + g * (buffer.getSample (c, i) - d));
                }
            }
        }
    }

    outGain.setTargetValue (Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));
    outGain.applyGain (buffer, n);
    for (int c = 0; c < 2; ++c)
    {
        auto* x = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) if (! std::isfinite (x[i])) x[i] = 0.0f;
    }
    outLevel = jmax (outLevel.load() * 0.9f, buffer.getMagnitude (0, n));
    midi.clear();
}

// ---------------------------------------------------------------- presets
namespace
{
struct P { const char* name; std::vector<std::pair<const char*, float>> v; };
const std::vector<P>& presets()
{
    static const std::vector<P> p {
        { "The Whole Month", { {"tantrum_on",0},{"krampus_on",1},{"tinsel_on",1},{"rewind_on",1},{"snowglobe_on",1},{"stocking_on",1},
            {"k_fuzz",0.5f},{"k_octave",0.3f},{"k_tone",0.55f},{"n_rate",0.9f},{"n_depth",0.4f},{"n_mix",0.4f},
            {"r_past",1.5f},{"r_pitch",12},{"r_clouds",0.25f},{"r_mix",0.22f},{"s_size",0.8f},{"s_shimmer",0.35f},{"s_mix",0.3f},
            {"m1_src",1},{"m1_dst",13},{"m1_amt",0.25f},{"m2_src",3},{"m2_dst",2},{"m2_amt",0.5f},{"lfo1",0.2f} } },
        { "Krampus Is Coming", { {"tantrum_on",0},{"krampus_on",1},{"tinsel_on",0},{"rewind_on",0},{"snowglobe_on",1},{"stocking_on",1},
            {"k_fuzz",0.75f},{"k_octave",0.15f},{"k_tone",0.5f},{"s_size",0.4f},{"s_shimmer",0},{"s_mix",0.12f},
            {"m1_src",3},{"m1_dst",2},{"m1_amt",0.7f} } },
        { "Sleighride at 3AM", { {"tantrum_on",0},{"krampus_on",0},{"tinsel_on",1},{"rewind_on",0},{"snowglobe_on",1},{"stocking_on",1},
            {"n_mode",1},{"n_rate",0.35f},{"n_depth",0.35f},{"n_mix",1},{"s_size",0.8f},{"s_shimmer",0.4f},{"s_mix",0.38f},
            {"m1_src",2},{"m1_dst",6},{"m1_amt",0.2f},{"lfo2",0.07f} } },
        { "Tantrum in the Grotto", { {"tantrum_on",1},{"krampus_on",0},{"tinsel_on",1},{"rewind_on",0},{"snowglobe_on",0},{"stocking_on",1},
            {"t_temper",-17},{"t_mood",4},{"t_mix",1},{"n_mode",0},{"n_rate",1.2f},{"n_depth",0.3f},{"n_mix",0.35f} } },
        { "Ice Cave", { {"tantrum_on",0},{"krampus_on",0},{"tinsel_on",1},{"rewind_on",1},{"snowglobe_on",1},{"stocking_on",1},
            {"n_rate",0.2f},{"n_depth",0.5f},{"n_mix",0.4f},{"r_past",3},{"r_pitch",12},{"r_clouds",0.5f},{"r_mix",0.5f},
            {"s_size",0.95f},{"s_shimmer",0.6f},{"s_mix",0.55f},{"m1_src",5},{"m1_dst",8},{"m1_amt",0.25f},{"lfo2",0.3f} } },
        { "Boxing Day Hangover", { {"tantrum_on",1},{"krampus_on",0},{"tinsel_on",1},{"rewind_on",1},{"snowglobe_on",0},{"stocking_on",1},
            {"t_temper",-20},{"t_mood",1},{"t_mix",1},{"n_mode",1},{"n_rate",0.3f},{"n_depth",0.8f},{"n_mix",1},
            {"r_pitch",-12},{"r_mix",0.3f},{"r_past",0.8f},{"m1_src",1},{"m1_dst",5},{"m1_amt",0.3f},{"lfo1",0.11f} } },
        { "Brussels Sprout Fuzz", { {"tantrum_on",1},{"krampus_on",1},{"tinsel_on",0},{"rewind_on",0},{"snowglobe_on",0},{"stocking_on",1},
            {"t_temper",-8},{"t_mood",0},{"t_mix",1},{"k_fuzz",1},{"k_octave",0.8f},{"k_tone",0.3f},
            {"m1_src",4},{"m1_dst",4},{"m1_amt",0.5f} } },
        { "Midnight Mass", { {"tantrum_on",0},{"krampus_on",0},{"tinsel_on",1},{"rewind_on",1},{"snowglobe_on",1},{"stocking_on",1},
            {"n_rate",0.25f},{"n_depth",0.3f},{"n_mix",0.3f},{"r_past",6},{"r_pitch",0},{"r_clouds",0.6f},{"r_mix",0.4f},
            {"s_size",1},{"s_shimmer",0.7f},{"s_mix",0.6f},{"m1_src",1},{"m1_dst",14},{"m1_amt",0.15f},{"lfo1",0.05f} } },
        { "It Was You All Along", { {"tantrum_on",0},{"krampus_on",1},{"tinsel_on",1},{"rewind_on",1},{"snowglobe_on",1},{"stocking_on",1},
            {"miracle",1},{"m1_src",1},{"m1_dst",13},{"m1_amt",0.2f},{"lfo1",0.08f} } },
    };
    return p;
}
}

int YuletideRigProcessor::getNumPrograms() { return (int) presets().size(); }
const String YuletideRigProcessor::getProgramName (int i)
{
    if (i == (int) presets().size() - 1 && ! unlocked) return "??? (still wrapped)";
    return presets()[(size_t) jlimit (0, getNumPrograms() - 1, i)].name;
}
void YuletideRigProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= getNumPrograms()) return;
    if (i == getNumPrograms() - 1 && ! unlocked) return;
    currentProgram = i; applyPreset (i);
}
void YuletideRigProcessor::applyPreset (int index)
{
    // start from defaults so presets only list what they change
    for (auto* prm : getParameters()) prm->setValueNotifyingHost (prm->getDefaultValue());
    for (int m = 0; m < NumMods; ++m) apvts.getParameter ("m" + String (m + 1) + "_src")->setValueNotifyingHost (0.0f);
    for (auto& [id, val] : presets()[(size_t) index].v)
    {
        auto* prm = apvts.getParameter (id); if (! prm) { jassertfalse; continue; }
        float norm = prm->convertTo0to1 (val);
        for (size_t i = 0; i < knobs().size(); ++i)
            if (String (knobs()[i].id) == id) norm = dynamic_cast<RangedAudioParameter*> (subParams[i])->convertTo0to1 (val);
        prm->setValueNotifyingHost (norm);
    }
}

void YuletideRigProcessor::getStateInformation (MemoryBlock& d)
{
    auto st = apvts.copyState(); st.setProperty ("unlocked", unlocked.load(), nullptr); st.setProperty ("program", currentProgram, nullptr);
    if (auto x = st.createXml()) copyXmlToBinary (*x, d);
}
void YuletideRigProcessor::setStateInformation (const void* d, int s)
{
    if (auto x = getXmlFromBinary (d, s))
        if (x->hasTagName (apvts.state.getType()))
        {
            auto t = ValueTree::fromXml (*x);
            unlocked = (bool) t.getProperty ("unlocked", false); currentProgram = (int) t.getProperty ("program", 0);
            apvts.replaceState (t);
        }
}

AudioProcessorEditor* YuletideRigProcessor::createEditor() { return new YuletideRigEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new YuletideRigProcessor(); }
