#include "PluginProcessor.h"
#include "PluginEditor.h"

StockingProcessor::StockingProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STOCKING", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout StockingProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "level", 1 }, "Loop Level", NormalisableRange<float> (-30.0f, 6.0f, 0.01f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, "Dub Fade", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "monitor", 1 }, "Hear Input", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "reverse", 1 }, "Reverse", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "half", 1 }, "Half Speed", false));
    return l;
}

bool StockingProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet(), i = b.getMainInputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && (i == juce::AudioChannelSet::mono() || i == juce::AudioChannelSet::stereo());
}

void StockingProcessor::prepareToPlay (double s, int)
{
    const bool keep = std::abs (s - sr) < 1 && maxLen > 0; // don't throw a loop away just because the host re-prepared
    sr = s;
    maxLen = (int) (s * maxSeconds());
    if (! keep)
    {
        for (int c = 0; c < 2; ++c) { loop[c].assign ((size_t) maxLen, 0.0f); undo[c].assign ((size_t) maxLen, 0.0f); }
        doClear();
    }
    levelS.reset (s, 0.03);
    levelS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("level")->load()));
}

juce::String StockingProcessor::describeMapping (int m)
{
    if (m < 0) return "not set";
    return ((m >> 8) == 1 ? "Note " : "CC ") + juce::String (m & 255);
}

void StockingProcessor::endRecording()
{
    if (recPos < (int) (sr * 0.15)) { doClear(); return; } // a stumble, not a loop
    loopLen = recPos;
    // a short crossfade so the seam doesn't click: blend the last few ms into the first few
    const int xf = juce::jmin (loopLen / 4, (int) (sr * 0.006));
    for (int c = 0; c < 2; ++c)
    {
        auto& L = loop[c];
        for (int i = 0; i < xf; ++i)
        {
            const float a = (float) i / (float) xf;
            L[(size_t) i] = L[(size_t) i] * a + L[(size_t) (loopLen - xf + i)] * (1.0f - a);
        }
    }
    loopLen -= xf; // the tail has been folded into the head
    pos = 0; layers = 1; state = Playing;
    loopSeconds = (float) (loopLen / sr);
}

void StockingProcessor::startDub()
{
    for (int c = 0; c < 2; ++c) std::copy (loop[c].begin(), loop[c].begin() + loopLen, undo[c].begin());
    undoLen = loopLen; undoValid = true; canRedo = false;
    layers = layers + 1;
    state = Overdubbing;
}

void StockingProcessor::doMain (int)
{
    switch (state.load())
    {
        case Empty:       recPos = 0; loopLen = 0; pos = 0; layers = 0; undoValid = false; canRedo = false; state = Recording; break;
        case Recording:   endRecording(); break;
        case Playing:     startDub(); break;
        case Overdubbing: state = Playing; break;
        case Stopped:     pos = apvts.getRawParameterValue ("reverse")->load() > 0.5f ? loopLen - 1 : 0; state = Playing; break;
        default: break;
    }
}

void StockingProcessor::doStop()
{
    if (state == Recording) endRecording();
    if (state == Playing || state == Overdubbing) state = Stopped;
}

void StockingProcessor::doUndo()
{
    if (! undoValid || state == Recording || state == Empty) return;
    for (int c = 0; c < 2; ++c) std::swap (loop[c], undo[c]);
    std::swap (loopLen, undoLen);
    const bool redoNow = ! canRedo.load();
    canRedo = redoNow;
    layers = juce::jmax (1, layers.load() + (redoNow ? -1 : 1));
    if (state == Overdubbing) state = Playing;
    if (pos >= loopLen) pos = 0;
    loopSeconds = (float) (loopLen / sr);
}

void StockingProcessor::doClear()
{
    state = Empty; loopLen = 0; recPos = 0; pos = 0; layers = 0; undoValid = false; canRedo = false; loopSeconds = 0;
}

void StockingProcessor::press (int action, int sample)
{
    ++flash;
    if (action != Main)
    {
        if (action == Stop) doStop(); else if (action == Undo) doUndo(); else if (action == Clear) doClear();
        return;
    }
    const long t = now + sample;
    mainDownAt = t; mainHeldCleared = false;
    // double tap: stop. If the first tap started an overdub, take it back out again.
    if (t - lastMainTap < (long) (sr * 0.4) && (stateBeforeTap == Playing || stateBeforeTap == Overdubbing))
    {
        const bool revert = dubStartedByTap && state == Overdubbing;
        doStop();
        if (revert) { doUndo(); undoValid = false; canRedo = false; }
        lastMainTap = -1000000; dubStartedByTap = false;
        return;
    }
    stateBeforeTap = state;
    doMain (sample);
    dubStartedByTap = stateBeforeTap == Playing && state == Overdubbing;
    lastMainTap = t;
}

void StockingProcessor::release (int action, int)
{
    if (action == Main) mainDownAt = -1;
}

void StockingProcessor::handleMidi (const juce::MidiMessage& m, int sample)
{
    if (m.isController() && (m.getControllerNumber() == 4 || m.getControllerNumber() == 11))
    {   // expression pedal: loop volume, so you can swell the loop in and out
        apvts.getParameter ("level")->setValueNotifyingHost (m.getControllerValue() / 127.0f);
        return;
    }
    int key = -1; bool isPress = false, isRelease = false;
    if (m.isNoteOn()) { key = (1 << 8) | m.getNoteNumber(); isPress = true; }
    else if (m.isNoteOff()) { key = (1 << 8) | m.getNoteNumber(); isRelease = true; }
    else if (m.isController() && m.getControllerNumber() < 120)
    { key = (2 << 8) | m.getControllerNumber(); isPress = m.getControllerValue() >= 64; isRelease = ! isPress; }
    if (key < 0) return;
    if (isPress && learnTarget >= 0)
    {
        const int a = learnTarget.exchange (-1);
        for (auto& mm : mapping) if (mm == key) mm = -1; // a switch only does one thing
        mapping[a] = key; ++flash;
        return;
    }
    int action = Main;
    for (int a = 0; a < NumActions; ++a) if (mapping[a] == key) action = a;
    if (isPress) press (action, sample); else if (isRelease) release (action, sample);
}

void StockingProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nin = juce::jmin (2, getTotalNumInputChannels()), nout = juce::jmin (2, getTotalNumOutputChannels());
    if (maxLen == 0 || nout == 0) return;

    // button presses from the editor land at the start of the block
    for (int a = 0; a < NumActions; ++a)
    {
        for (int k = pending[a].exchange (0); k > 0; --k) press (a, 0);
        for (int k = pendingUp[a].exchange (0); k > 0; --k) release (a, 0);
    }

    const bool monitor = apvts.getRawParameterValue ("monitor")->load() > 0.5f;
    const bool reverse = apvts.getRawParameterValue ("reverse")->load() > 0.5f;
    const bool half = apvts.getRawParameterValue ("half")->load() > 0.5f;
    const float fb = 1.0f - apvts.getRawParameterValue ("fade")->load() * 0.5f;
    levelS.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("level")->load()));
    const double step = (reverse ? -1.0 : 1.0) * (half ? 0.5 : 1.0);

    auto it = midi.begin();
    float inPk = 0, loopPk = 0;
    const float* inL = nin > 0 ? buffer.getReadPointer (0) : nullptr;
    const float* inR = nin > 1 ? buffer.getReadPointer (1) : inL;
    float* outL = buffer.getWritePointer (0); float* outR = nout > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < n; ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i) { handleMidi ((*it).getMessage(), i); ++it; }
        if (mainDownAt >= 0 && ! mainHeldCleared && now + i - mainDownAt > (long) sr)
        { doClear(); mainHeldCleared = true; ++flash; }   // hold for a second: empty the stocking

        const float xl = inL ? inL[i] : 0.0f, xr = inR ? inR[i] : 0.0f;
        inPk = juce::jmax (inPk, std::abs (xl), std::abs (xr));
        float yl = 0, yr = 0;
        const int st = state.load();
        if (st == Recording)
        {
            loop[0][(size_t) recPos] = xl; loop[1][(size_t) recPos] = xr;
            if (++recPos >= maxLen) endRecording();
        }
        else if ((st == Playing || st == Overdubbing) && loopLen > 0)
        {
            const int i0 = (int) pos, i1 = (i0 + 1) % loopLen; const float fr = (float) (pos - i0);
            const float lv = levelS.getNextValue();
            yl = (loop[0][(size_t) i0] * (1 - fr) + loop[0][(size_t) i1] * fr) * lv;
            yr = (loop[1][(size_t) i0] * (1 - fr) + loop[1][(size_t) i1] * fr) * lv;
            if (st == Overdubbing)
            {
                loop[0][(size_t) i0] = loop[0][(size_t) i0] * fb + xl;
                loop[1][(size_t) i0] = loop[1][(size_t) i0] * fb + xr;
            }
            pos += step;
            if (pos >= loopLen) pos -= loopLen;
            if (pos < 0) pos += loopLen;
            loopPk = juce::jmax (loopPk, std::abs (yl), std::abs (yr));
        }
        else levelS.getNextValue();
        const float ol = (monitor ? xl : 0.0f) + yl, orr = (monitor ? xr : 0.0f) + yr;
        if (outR) { outL[i] = ol; outR[i] = orr; } else outL[i] = (ol + orr) * 0.5f;
    }
    while (it != midi.end()) { handleMidi ((*it).getMessage(), n - 1); ++it; }
    now += n;
    for (int c = nout; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    inLevel = inPk; loopLevelMeter = loopPk;
    const int st = state.load();
    position = st == Recording ? (float) (recPos / sr) : (loopLen > 0 ? (float) (pos / loopLen) : 0.0f);
    if (st == Recording) loopSeconds = (float) (recPos / sr);
    midi.clear();
}

juce::AudioProcessorEditor* StockingProcessor::createEditor() { return new StockingEditor (*this); }

void StockingProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto st = apvts.copyState();
    for (int a = 0; a < NumActions; ++a) st.setProperty ("map" + juce::String (a), mapping[a].load(), nullptr);
    if (auto x = st.createXml()) copyXmlToBinary (*x, d);
}

void StockingProcessor::setStateInformation (const void* d, int s)
{
    if (auto x = getXmlFromBinary (d, s))
        if (x->hasTagName (apvts.state.getType()))
        {
            auto st = juce::ValueTree::fromXml (*x);
            for (int a = 0; a < NumActions; ++a) mapping[a] = (int) st.getProperty ("map" + juce::String (a), -1);
            apvts.replaceState (st);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StockingProcessor(); }
