#include "PluginProcessor.h"
#include "PluginEditor.h"

KrampusProcessor::KrampusProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KRAMPUS", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout KrampusProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel (unit))); };
    f ("fuzz", "Fuzz", { 0.0f, 1.0f, 0.001f }, 0.6f);
    f ("octave", "Octave Up", { 0.0f, 1.0f, 0.001f }, 0.45f);
    f ("sub", "Sub", { 0.0f, 1.0f, 0.001f }, 0.25f);
    f ("tone", "Tone", { 0.0f, 1.0f, 0.001f }, 0.55f);
    f ("gate", "Gate", { 0.0f, 1.0f, 0.001f }, 0.2f);
    f ("level", "Level", { -30.0f, 6.0f, 0.01f }, -6.0f, "dB");
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "naughty", 1 }, "Naughty", false));
    return l;
}

bool KrampusProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}

void KrampusProcessor::prepareToPlay (double s, int block)
{
    sr = s;
    os = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    os->initProcessing ((size_t) block);
    osr = s * 4.0;
    setLatencySamples ((int) std::round (os->getLatencyInSamples()));
    for (auto& c : ch) c = Chan();
    fuzzS.reset (s, 0.03); levelS.reset (s, 0.03);
    fuzzS.setCurrentAndTargetValue (apvts.getRawParameterValue ("fuzz")->load());
    levelS.setCurrentAndTargetValue (apvts.getRawParameterValue ("level")->load());
}

void KrampusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nch = juce::jmin (2, getTotalNumInputChannels());
    if (nch == 0 || ! os) return;

    // MIDI: CC 4 / 11 (expression) sweeps Fuzz; any note, or any other CC >= 64, toggles Naughty
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        if (msg.isController() && (msg.getControllerNumber() == 4 || msg.getControllerNumber() == 11))
        { apvts.getParameter ("fuzz")->setValueNotifyingHost (msg.getControllerValue() / 127.0f); continue; }
        const bool press = msg.isNoteOn() || (msg.isController() && msg.getControllerValue() >= 64);
        const bool release = msg.isNoteOff() || (msg.isController() && msg.getControllerValue() < 64);
        if (press && ! lastPress) { auto* p = apvts.getParameter ("naughty"); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); }
        if (press) lastPress = true; else if (release) lastPress = false;
    }

    float inPk = 0; for (int c = 0; c < nch; ++c) inPk = juce::jmax (inPk, buffer.getMagnitude (c, 0, n));
    inLevel = inPk;

    const bool naughty = apvts.getRawParameterValue ("naughty")->load() > 0.5f;
    const float oct = apvts.getRawParameterValue ("octave")->load();
    const float sub = apvts.getRawParameterValue ("sub")->load() * (naughty ? 1.4f : 1.0f);
    const float tone = apvts.getRawParameterValue ("tone")->load();
    const float gate = apvts.getRawParameterValue ("gate")->load();
    fuzzS.setTargetValue (apvts.getRawParameterValue ("fuzz")->load());
    levelS.setTargetValue (apvts.getRawParameterValue ("level")->load());

    juce::dsp::AudioBlock<float> blk (buffer.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
    auto up = os->processSamplesUp (blk);
    const int un = (int) up.getNumSamples();
    const float twoPi = juce::MathConstants<float>::twoPi;
    auto coef = [&] (float fc) { return 1.0f - std::exp (-twoPi * fc / (float) osr); };
    const float aHp = coef (60.0f), aDc = coef (12.0f), aSubIn = coef (220.0f), aSubOut = coef (320.0f), aEnv = coef (12.0f);
    const float aTone = coef (700.0f + tone * tone * 9000.0f);
    const float gateThr = gate * gate * 0.05f;

    // the fuzz amount is smoothed at the base rate, so step it once per base sample
    std::vector<float> fz ((size_t) n), lv ((size_t) n);
    for (int i = 0; i < n; ++i) { fz[(size_t) i] = fuzzS.getNextValue(); lv[(size_t) i] = juce::Decibels::decibelsToGain (levelS.getNextValue()); }

    float outPk = 0;
    for (int c = 0; c < nch; ++c)
    {
        auto& s = ch[c]; float* d = up.getChannelPointer ((size_t) c);
        for (int i = 0; i < un; ++i)
        {
            const float f = fz[(size_t) (i / 4)];
            const float drive = juce::Decibels::decibelsToGain (6.0f + f * 46.0f + (naughty ? 8.0f : 0.0f));
            float x = d[i];
            // tighten the bottom before the fuzz
            s.hpIn += aHp * (x - s.hpIn); x -= s.hpIn;
            s.env += aEnv * (std::abs (x) - s.env);
            // octave up: full-wave rectify, then remove the DC it creates
            const float rect = std::abs (x) * 1.6f;
            s.dcY += aDc * (rect - s.dcY);
            const float octUp = rect - s.dcY;
            float y = x * (1.0f - oct) + octUp * oct;
            // asymmetric clip: the evil part
            y *= drive;
            y = std::tanh (y + 0.25f) - std::tanh (0.25f);
            y = juce::jlimit (-0.9f, 0.9f, y * 1.2f);
            // sub: a flip-flop clocked by zero crossings of a filtered copy, shaped by the input's envelope
            s.lpSub += aSubIn * (x - s.lpSub);
            const float sg = s.lpSub >= 0 ? 1.0f : -1.0f;
            if (sg > 0 && s.lastSign < 0) s.flip = -s.flip;
            s.lastSign = sg;
            float sq = s.flip * juce::jmin (1.0f, s.env * 12.0f);
            s.subLp1 += aSubOut * (sq - s.subLp1); s.subLp2 += aSubOut * (s.subLp1 - s.subLp2);
            y += s.subLp2 * sub * 0.9f;
            // tone
            s.tone += aTone * (y - s.tone); y = s.tone;
            // gate: a sputtery, dying-battery gate
            s.gateEnv += (s.env > gateThr ? 0.002f : 0.0005f) * ((s.env > gateThr ? 1.0f : 0.0f) - s.gateEnv);
            if (gate > 0.001f) y *= s.gateEnv;
            d[i] = y;
        }
    }
    os->processSamplesDown (blk);
    for (int c = 0; c < nch; ++c)
    {
        float* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) { d[i] = juce::jlimit (-1.5f, 1.5f, d[i] * lv[(size_t) i]); outPk = juce::jmax (outPk, std::abs (d[i])); }
    }
    for (int c = nch; c < getTotalNumOutputChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);
    outLevel = outPk;
}

juce::AudioProcessorEditor* KrampusProcessor::createEditor() { return new KrampusEditor (*this); }
void KrampusProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void KrampusProcessor::setStateInformation (const void* d, int s)
{ if (auto x = getXmlFromBinary (d, s)) if (x->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KrampusProcessor(); }
