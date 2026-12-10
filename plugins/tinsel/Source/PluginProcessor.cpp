#include "PluginProcessor.h"
#include "PluginEditor.h"

TinselProcessor::TinselProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TINSEL", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout TinselProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel (unit))); };
    NormalisableRange<float> rate (0.1f, 8.0f, 0.001f); rate.setSkewForCentre (1.2f);
    f ("rate", "Rate", rate, 0.9f, "Hz");
    f ("depth", "Depth", { 0.0f, 1.0f, 0.001f }, 0.45f);
    f ("wow", "Wow", { 0.0f, 1.0f, 0.001f }, 0.3f);
    f ("flutter", "Flutter", { 0.0f, 1.0f, 0.001f }, 0.2f);
    f ("age", "Age", { 0.0f, 1.0f, 0.001f }, 0.3f);
    f ("mix", "Mix", { 0.0f, 1.0f, 0.001f }, 0.5f);
    f ("exp", "Expression", { 0.0f, 1.0f, 0.001f }, 1.0f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Chorus", "Vibrato" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "target", 1 }, "Expression target", StringArray { "Depth", "Rate", "Depth + Rate", "Mix" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "tangle", 1 }, "Tangle", false));
    return l;
}

bool TinselProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}

void TinselProcessor::prepareToPlay (double s, int)
{
    sr = s;
    bufL.assign ((size_t) (s * 2.2), 0.0f); bufR.assign ((size_t) (s * 2.2), 0.0f); w = 0;
    depthS.reset (s, 0.05); mixS.reset (s, 0.05); expS.reset (s, 0.03);
    depthS.setCurrentAndTargetValue (apvts.getRawParameterValue ("depth")->load());
    mixS.setCurrentAndTargetValue (apvts.getRawParameterValue ("mix")->load());
    expS.setCurrentAndTargetValue (apvts.getRawParameterValue ("exp")->load());
    extraDelay = 0; speed = 1; lpL = lpR = hpL = hpR = 0;
}

float TinselProcessor::read (const std::vector<float>& b, float d) const
{
    const int n = (int) b.size();
    float p = (float) w - d; while (p < 0) p += (float) n;
    const int i1 = (int) p, i0 = (i1 - 1 + n) % n, i2 = (i1 + 1) % n, i3 = (i1 + 2) % n;
    const float t = p - (float) i1, y0 = b[(size_t) i0], y1 = b[(size_t) i1], y2 = b[(size_t) i2], y3 = b[(size_t) i3];
    // cubic hermite: smooth enough for slow pitch modulation
    const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + y1;
}

void TinselProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nch = juce::jmin (2, getTotalNumInputChannels());
    if (nch == 0 || bufL.empty()) return;

    // MIDI: CC 4 / CC 11 = expression pedal; notes or any other CC >= 64 = tangle (momentary)
    for (const auto m : midi)
    {
        auto msg = m.getMessage();
        if (msg.isController() && (msg.getControllerNumber() == 4 || msg.getControllerNumber() == 11))
            apvts.getParameter ("exp")->setValueNotifyingHost (msg.getControllerValue() / 127.0f);
        else if (msg.isNoteOn()) apvts.getParameter ("tangle")->setValueNotifyingHost (1.0f);
        else if (msg.isNoteOff()) apvts.getParameter ("tangle")->setValueNotifyingHost (0.0f);
        else if (msg.isController()) apvts.getParameter ("tangle")->setValueNotifyingHost (msg.getControllerValue() >= 64 ? 1.0f : 0.0f);
    }

    const bool vib = apvts.getRawParameterValue ("mode")->load() > 0.5f;
    const int target = (int) apvts.getRawParameterValue ("target")->load();
    const float rate0 = apvts.getRawParameterValue ("rate")->load();
    const float wow = apvts.getRawParameterValue ("wow")->load(), flutter = apvts.getRawParameterValue ("flutter")->load();
    const float age = apvts.getRawParameterValue ("age")->load();
    const bool held = apvts.getRawParameterValue ("tangle")->load() > 0.5f || tangleHeld.load();
    depthS.setTargetValue (apvts.getRawParameterValue ("depth")->load());
    mixS.setTargetValue (vib ? 1.0f : apvts.getRawParameterValue ("mix")->load());
    expS.setTargetValue (apvts.getRawParameterValue ("exp")->load());

    const float baseMs = vib ? 4.0f : 9.0f, maxModMs = vib ? 3.2f : 6.0f;
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float fc = 18000.0f - age * 13500.0f, a = 1.0f - std::exp (-twoPi * fc / (float) sr);
    const float hpA = 1.0f - std::exp (-twoPi * (20.0f + age * 120.0f) / (float) sr);
    const float drive = 1.0f + age * 3.0f, hiss = age * age * 0.0035f;
    const float maxExtra = (float) bufL.size() - (float) sr * 0.05f;
    float* L = buffer.getWritePointer (0); float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    float lastMod = 0;

    for (int i = 0; i < n; ++i)
    {
        const float e = expS.getNextValue();
        float depth = depthS.getNextValue(), mix = mixS.getNextValue(), rate = rate0;
        if (target == 0 || target == 2) depth *= e;
        if (target == 1 || target == 2) rate *= 0.25f + 1.5f * e;
        if (target == 3 && ! vib) mix *= e;

        // LFO + wow (slow wandering) + flutter (fast, a bit irregular)
        lfoPhase += rate / (float) sr; if (lfoPhase >= 1) lfoPhase -= 1;
        if (--wowCount <= 0) { wowTarget = rng.nextFloat() * 2 - 1; wowCount = (int) (sr * (0.4 + rng.nextFloat() * 0.8)); }
        wowState += (wowTarget - wowState) * (float) (1.5 / sr);
        flPhase1 += 7.3f / (float) sr; if (flPhase1 >= 1) flPhase1 -= 1;
        flPhase2 += 11.9f / (float) sr; if (flPhase2 >= 1) flPhase2 -= 1;
        flNoise += ((rng.nextFloat() * 2 - 1) - flNoise) * 0.002f;
        const float fl = 0.6f * std::sin (twoPi * flPhase1) + 0.3f * std::sin (twoPi * flPhase2) + 2.0f * flNoise;
        const float lfoL = std::sin (twoPi * lfoPhase), lfoR = vib ? lfoL : std::sin (twoPi * lfoPhase + juce::MathConstants<float>::halfPi);
        const float common = wow * wowState * 1.6f + flutter * fl * 0.12f;
        const float modL = juce::jlimit (-1.0f, 1.0f, depth * lfoL + common), modR = juce::jlimit (-1.0f, 1.0f, depth * lfoR + common);
        lastMod = modL;

        // tangle: the tape slows to a stop while held, then spins back up and catches up
        const float targetSpeed = held ? 0.0f : (extraDelay > 1.0f ? 1.0f + juce::jmin (1.5f, 0.4f + extraDelay / (0.25f * (float) sr)) : 1.0f);
        speed += (targetSpeed - speed) * (held ? 4.0f : 6.0f) / (float) sr;
        extraDelay = juce::jlimit (0.0f, maxExtra, extraDelay + (1.0f - speed));
        if (! held && extraDelay <= 1.0f && speed > 1.0f) { speed = 1.0f + (speed - 1.0f) * 0.999f; extraDelay = 0; }
        const float stopGain = juce::jlimit (0.0f, 1.0f, speed * 3.0f);

        const float inL = L[i], inR = R ? R[i] : inL;
        bufL[(size_t) w] = inL; bufR[(size_t) w] = inR;
        const float dL = (baseMs + maxModMs * 0.5f * (1.0f + modL)) * 0.001f * (float) sr + extraDelay;
        const float dR = (baseMs + maxModMs * 0.5f * (1.0f + modR)) * 0.001f * (float) sr + extraDelay;
        float wl = read (bufL, dL), wr = read (bufR, dR);
        if (++w >= (int) bufL.size()) w = 0;

        // age: tape saturation, darker top, thinner bottom, a little hiss
        wl = std::tanh (wl * drive) / drive * (1.0f + age * 0.6f); wr = std::tanh (wr * drive) / drive * (1.0f + age * 0.6f);
        lpL += a * (wl - lpL); lpR += a * (wr - lpR);
        hpL += hpA * (lpL - hpL); hpR += hpA * (lpR - hpR);
        wl = (lpL - hpL) * stopGain + hiss * (rng.nextFloat() * 2 - 1);
        wr = (lpR - hpR) * stopGain + hiss * (rng.nextFloat() * 2 - 1);

        const float dry = vib ? 0.0f : 1.0f - mix * 0.5f;   // chorus keeps the dry signal loud
        L[i] = inL * dry + wl * mix;
        if (R) R[i] = inR * dry + wr * mix;
        else L[i] = inL * dry + 0.5f * (wl + wr) * mix;
    }
    wobbleMeter = lastMod;
    tapeSpeed = speed;
}

juce::AudioProcessorEditor* TinselProcessor::createEditor() { return new TinselEditor (*this); }
void TinselProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void TinselProcessor::setStateInformation (const void* d, int s)
{ if (auto x = getXmlFromBinary (d, s)) if (x->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TinselProcessor(); }
