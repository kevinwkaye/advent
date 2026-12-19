#include "PluginProcessor.h"
#include "PluginEditor.h"

RewindProcessor::RewindProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "REWIND", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout RewindProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel (unit))); };
    NormalisableRange<float> past (0.02f, 7.5f, 0.001f); past.setSkewForCentre (1.0f);
    NormalisableRange<float> size (20.0f, 500.0f, 0.1f); size.setSkewForCentre (120.0f);
    NormalisableRange<float> dens (1.0f, 80.0f, 0.01f); dens.setSkewForCentre (15.0f);
    f ("past", "Past", past, 1.0f, "s");
    f ("size", "Grain Size", size, 120.0f, "ms");
    f ("density", "Density", dens, 18.0f, "/s");
    f ("spray", "Spray", { 0.0f, 1.0f, 0.001f }, 0.2f);
    f ("pitch", "Pitch", { -12.0f, 12.0f, 0.01f }, 0.0f, "st");
    f ("scatter", "Octave Scatter", { 0.0f, 1.0f, 0.001f }, 0.0f);
    f ("reverse", "Reverse", { 0.0f, 1.0f, 0.001f }, 0.2f);
    f ("feedback", "Feedback", { 0.0f, 0.85f, 0.001f }, 0.0f);
    f ("tone", "Tone", { 0.0f, 1.0f, 0.001f }, 0.75f);
    f ("width", "Width", { 0.0f, 1.0f, 0.001f }, 0.6f);
    f ("mix", "Mix", { 0.0f, 1.0f, 0.001f }, 0.5f);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "freeze", 1 }, "Freeze", false));
    return l;
}

bool RewindProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet(), i = b.getMainInputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && (i == juce::AudioChannelSet::mono() || i == juce::AudioChannelSet::stereo());
}

void RewindProcessor::prepareToPlay (double s, int)
{
    sr = s;
    histLen = (int) (s * historySeconds);
    for (auto& h : hist) h.assign ((size_t) histLen, 0.0f);
    writePos = 0;
    for (auto& g : grains) g = Grain();
    untilNext = 0; rewindOffset = 0; rewindSpeed = 0;
    for (auto& o : overview) o = 0;
    timeS.reset (s, 0.25); mixS.reset (s, 0.05);
    timeS.setCurrentAndTargetValue (apvts.getRawParameterValue ("past")->load());
    mixS.setCurrentAndTargetValue (apvts.getRawParameterValue ("mix")->load());
}

void RewindProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isController() && (m.getControllerNumber() == 4 || m.getControllerNumber() == 11))
    {   // the expression pedal reaches back in time: heel is now, toe is seconds ago
        apvts.getParameter ("past")->setValueNotifyingHost (m.getControllerValue() / 127.0f);
        return;
    }
    const bool press = m.isNoteOn() || (m.isController() && m.getControllerValue() >= 64);
    const bool release = m.isNoteOff() || (m.isController() && m.getControllerValue() < 64);
    if (press && ! lastPress) { pressAt = now; holding = false; }
    if (release && lastPress)
    {
        if (! holding) { auto* p = apvts.getParameter ("freeze"); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); }
        holding = false; pressAt = -1;
    }
    if (press) lastPress = true; else if (release) lastPress = false;
}

void RewindProcessor::spawnGrain()
{
    Grain* g = nullptr;
    for (auto& x : grains) if (! x.on) { g = &x; break; }
    if (! g) return;
    const float sizeMs = apvts.getRawParameterValue ("size")->load();
    const float pitch = apvts.getRawParameterValue ("pitch")->load();
    const float scatter = apvts.getRawParameterValue ("scatter")->load();
    const float rev = apvts.getRawParameterValue ("reverse")->load();
    const float spray = apvts.getRawParameterValue ("spray")->load();
    const float width = apvts.getRawParameterValue ("width")->load();
    const bool rewinding = rewindSpeed > 0.05;

    double semis = pitch;
    if (rng.nextFloat() < scatter * 0.5f) semis += rng.nextBool() ? 12.0 : -12.0;
    double rate = std::pow (2.0, semis / 12.0);
    bool backwards = rng.nextFloat() < rev;
    if (rewinding) { backwards = true; rate *= 1.0 + rewindSpeed * 0.6; } // a tape rewinding: backwards, and faster
    const int len = juce::jmax (16, (int) (sizeMs * 0.001 * sr));
    // how far back the grain starts: the Past knob, plus the rewind, plus a little spray
    double back = (timeS.getCurrentValue() + rewindOffset + (rng.nextDouble() - 0.5) * spray * 0.6) * sr;
    const double need = len * rate + 64;               // a forward grain mustn't run into "now"
    back = juce::jlimit (need, (double) histLen - need - 64, back);
    double start = writePos - back;
    if (backwards) start += len * rate;                 // reverse grains end where a forward one would start
    while (start < 0) start += histLen;
    g->on = true; g->pos = start; g->rate = backwards ? -rate : rate; g->len = len; g->age = 0;
    g->pan = (rng.nextFloat() * 2 - 1) * width;
    g->amp = 1.0f;
}

void RewindProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nin = juce::jmin (2, getTotalNumInputChannels()), nout = juce::jmin (2, getTotalNumOutputChannels());
    if (histLen == 0 || nout == 0) return;

    for (const auto m : midi) handleMidi (m.getMessage());
    if (pressAt >= 0 && lastPress && ! holding && now - pressAt > (long) (sr * 0.4)) holding = true; // a long press is a rewind

    const bool freeze = apvts.getRawParameterValue ("freeze")->load() > 0.5f;
    const float density = apvts.getRawParameterValue ("density")->load();
    const float fb = apvts.getRawParameterValue ("feedback")->load();
    const float tone = apvts.getRawParameterValue ("tone")->load();
    const float sizeMs = apvts.getRawParameterValue ("size")->load();
    timeS.setTargetValue (apvts.getRawParameterValue ("past")->load());
    mixS.setTargetValue (apvts.getRawParameterValue ("mix")->load());
    const bool rewinding = rewindHeld.load() || holding;
    const float aLp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * (500.0f * std::pow (2.0f, tone * 5.3f)) / (float) sr);
    const float overlap = juce::jmax (1.0f, density * sizeMs * 0.001f);
    const float norm = 1.0f / std::sqrt (overlap);
    const int sliceLen = histLen / overviewSize;

    float* L = buffer.getWritePointer (0); float* R = nout > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* inL = nin > 0 ? buffer.getReadPointer (0) : nullptr; const float* inR = nin > 1 ? buffer.getReadPointer (1) : inL;
    float pk = 0;
    for (int i = 0; i < n; ++i)
    {
        timeS.getNextValue(); const float mix = mixS.getNextValue();
        // the rewind: pull the read point back, faster and faster, then let it spring home
        if (rewinding) rewindSpeed = juce::jmin (3.0, rewindSpeed + 2.5 / sr);
        else rewindSpeed = juce::jmax (0.0, rewindSpeed - 6.0 / sr);
        const double maxBack = histLen / sr - timeS.getCurrentValue() - sizeMs * 0.004 - 0.1;
        if (rewinding) rewindOffset = juce::jmin (juce::jmax (0.0, maxBack), rewindOffset + rewindSpeed / sr);
        else rewindOffset *= 1.0 - 1.0 / (1.2 * sr);

        untilNext -= 1.0;
        if (untilNext <= 0)
        {
            spawnGrain();
            const double d = rewinding ? juce::jmax (density, 40.0f) : density;
            untilNext += sr / d * (0.7 + 0.6 * rng.nextDouble());
        }
        float wl = 0, wr = 0;
        for (auto& g : grains)
        {
            if (! g.on) continue;
            const float ph = (float) g.age / (float) g.len;
            const float win = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * ph);
            int i0 = (int) g.pos; const float fr = (float) (g.pos - i0);
            i0 = ((i0 % histLen) + histLen) % histLen; const int i1 = (i0 + 1) % histLen;
            const float sl = hist[0][(size_t) i0] * (1 - fr) + hist[0][(size_t) i1] * fr;
            const float srr = hist[1][(size_t) i0] * (1 - fr) + hist[1][(size_t) i1] * fr;
            const float a = win * g.amp * norm;
            wl += sl * a * (1.0f - juce::jmax (0.0f, g.pan)); wr += srr * a * (1.0f + juce::jmin (0.0f, g.pan));
            g.pos += g.rate; if (g.pos >= histLen) g.pos -= histLen; if (g.pos < 0) g.pos += histLen;
            if (++g.age >= g.len) g.on = false;
        }
        lpL += aLp * (wl - lpL); lpR += aLp * (wr - lpR); wl = lpL * 1.2f; wr = lpR * 1.2f;

        const float xl = inL ? inL[i] : 0.0f, xr = inR ? inR[i] : 0.0f;
        if (! freeze)
        {   // keep listening: write the input (plus a little of the grains, if you want clouds) into the past
            hist[0][(size_t) writePos] = std::tanh (xl + wl * fb);
            hist[1][(size_t) writePos] = std::tanh (xr + wr * fb);
            ovPeak = juce::jmax (ovPeak, std::abs (hist[0][(size_t) writePos]));
            if (++ovCounter >= sliceLen)
            {
                const int h = (overviewHead.load() + 1) % overviewSize;
                overview[h] = ovPeak; overviewHead = h; ovPeak = 0; ovCounter = 0;
            }
            if (++writePos >= histLen) writePos = 0;
        }
        const float ol = xl * (1.0f - mix) + wl * mix, orr = xr * (1.0f - mix) + wr * mix;
        if (R) { L[i] = ol; R[i] = orr; } else L[i] = (ol + orr) * 0.5f;
        pk = juce::jmax (pk, std::abs (ol), std::abs (orr));
    }
    now += n;
    for (int c = nout; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    // what the editor draws
    int k = 0;
    for (auto& g : grains)
    {
        if (! g.on || k >= maxGrainView) continue;
        double back = writePos - g.pos; while (back < 0) back += histLen;
        const float ph = (float) g.age / (float) g.len;
        grainView[k++] = { (float) (back / sr), (float) (g.len / sr), 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * ph) };
    }
    grainViewCount = k;
    rewindAmount = (float) rewindOffset;
    outLevel = pk;
    midi.clear();
}

juce::AudioProcessorEditor* RewindProcessor::createEditor() { return new RewindEditor (*this); }
void RewindProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void RewindProcessor::setStateInformation (const void* d, int s)
{ if (auto x = getXmlFromBinary (d, s)) if (x->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RewindProcessor(); }
