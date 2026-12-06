#include "PluginProcessor.h"
#include "PluginEditor.h"

SnowglobeProcessor::SnowglobeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SNOWGLOBE", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout SnowglobeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.001f), def, AudioParameterFloatAttributes().withLabel (unit))); };
    f ("size", "Size", 0.0f, 1.0f, 0.82f);
    f ("damp", "Damping", 0.0f, 1.0f, 0.35f);
    f ("shimmer", "Shimmer", 0.0f, 1.0f, 0.35f);
    f ("tone", "Tone", 0.0f, 1.0f, 0.7f);
    f ("width", "Width", 0.0f, 1.0f, 1.0f);
    f ("mix", "Mix", 0.0f, 1.0f, 0.4f);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "freeze", 1 }, "Freeze", false));
    return l;
}

bool SnowglobeProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}

void SnowglobeProcessor::prepareToPlay (double s, int block)
{
    sr = s; reverb.setSampleRate (s); reverb.reset();
    shL.prepare (s); shR.prepare (s);
    fbL.assign ((size_t) block, 0.0f); fbR.assign ((size_t) block, 0.0f);
    lpL = lpR = 0;
}

float SnowglobeProcessor::Shifter::process (float x, float ratio)
{
    const int n = (int) buf.size();
    buf[(size_t) w] = x;
    phase += (1.0f - ratio); // read heads drift relative to the write head
    if (phase < 0) phase += win; if (phase >= win) phase -= win;
    auto tap = [&] (float d)
    {
        float p = (float) w - d - 1.0f; while (p < 0) p += (float) n;
        int i0 = (int) p; int i1 = (i0 + 1) % n; float fr = p - (float) i0;
        return buf[(size_t) i0] + fr * (buf[(size_t) i1] - buf[(size_t) i0]);
    };
    const float d1 = phase, d2 = std::fmod (phase + win * 0.5f, win);
    const float g1 = std::sin (juce::MathConstants<float>::pi * d1 / win), g2 = std::sin (juce::MathConstants<float>::pi * d2 / win);
    if (++w >= n) w = 0;
    return tap (d1) * g1 * g1 + tap (d2) * g2 * g2;
}

void SnowglobeProcessor::shake()
{
    auto set = [&] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); };
    auto cur = [&] (const char* id) { return apvts.getParameter (id)->getValue(); };
    for (auto* id : { "size", "damp", "shimmer", "tone", "width" })
        set (id, cur (id) + (rng.nextFloat() - 0.5f) * 0.6f);
    set ("size", juce::jmax (0.45f, cur ("size")));
    ++shakeCount;
}

void SnowglobeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nch = juce::jmin (2, getTotalNumInputChannels());
    if (nch == 0) return;
    if ((int) fbL.size() < n) { fbL.resize ((size_t) n, 0.0f); fbR.resize ((size_t) n, 0.0f); }

    // footswitch: any note-on (or CC >= 64) toggles freeze
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        const bool press = msg.isNoteOn() || (msg.isController() && msg.getControllerValue() >= 64);
        const bool release = msg.isNoteOff() || (msg.isController() && msg.getControllerValue() < 64);
        if (press && ! lastFreezeNote) { auto* p = apvts.getParameter ("freeze"); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); }
        if (press) lastFreezeNote = true; else if (release) lastFreezeNote = false;
    }

    const float size = apvts.getRawParameterValue ("size")->load();
    const float shimmer = apvts.getRawParameterValue ("shimmer")->load();
    const float tone = apvts.getRawParameterValue ("tone")->load();
    const float mix = apvts.getRawParameterValue ("mix")->load();
    const bool freeze = apvts.getRawParameterValue ("freeze")->load() > 0.5f;

    juce::Reverb::Parameters p;
    p.roomSize = 0.55f + 0.44f * size; p.damping = apvts.getRawParameterValue ("damp")->load();
    p.width = apvts.getRawParameterValue ("width")->load(); p.wetLevel = 1.0f; p.dryLevel = 0.0f; p.freezeMode = freeze ? 1.0f : 0.0f;
    reverb.setParameters (p);

    juce::AudioBuffer<float> wet (2, n);
    const float* inL = buffer.getReadPointer (0); const float* inR = nch > 1 ? buffer.getReadPointer (1) : inL;
    float* wl = wet.getWritePointer (0); float* wr = wet.getWritePointer (1);
    const float fbAmt = shimmer * 0.12f;
    for (int i = 0; i < n; ++i)
    {
        // octave-up copies of the last block's tail go back into the reverb: that's the shimmer
        const float sL = shL.process (fbL[(size_t) i], 2.0f), sR = shR.process (fbR[(size_t) i], 2.0f);
        const float inGain = freeze ? 0.0f : 0.3f;
        // the shimmer backs off as the tail gets loud, so it blooms but never runs away
        fbEnv = juce::jmax (std::abs (fbL[(size_t) i]), fbEnv * 0.9995f);
        const float g = freeze ? 0.0f : fbAmt * juce::jlimit (0.0f, 1.0f, 1.0f - fbEnv * 5.0f);
        wl[i] = inL[i] * inGain + sL * g;
        wr[i] = inR[i] * inGain + sR * g;
    }
    reverb.processStereo (wl, wr, n);

    const float fc = 1500.0f + tone * tone * 16000.0f;
    const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        lpL += a * (wl[i] - lpL); lpR += a * (wr[i] - lpR);
        wl[i] = std::tanh (lpL * 1.2f); wr[i] = std::tanh (lpR * 1.2f);
        fbL[(size_t) i] = wl[i]; fbR[(size_t) i] = wr[i];
        peak = juce::jmax (peak, std::abs (wl[i]));
    }
    wetLevelMeter = peak;

    float* oL = buffer.getWritePointer (0); float* oR = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        oL[i] = oL[i] * (1.0f - mix) + wl[i] * mix * (nch > 1 ? 1.0f : 0.5f) + (nch > 1 ? 0.0f : wr[i] * mix * 0.5f);
        if (oR) oR[i] = oR[i] * (1.0f - mix) + wr[i] * mix;
    }
}

juce::AudioProcessorEditor* SnowglobeProcessor::createEditor() { return new SnowglobeEditor (*this); }
void SnowglobeProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void SnowglobeProcessor::setStateInformation (const void* d, int s)
{ if (auto x = getXmlFromBinary (d, s)) if (x->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SnowglobeProcessor(); }
