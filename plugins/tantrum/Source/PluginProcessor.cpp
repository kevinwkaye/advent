#include "PluginProcessor.h"
#include "PluginEditor.h"

TantrumProcessor::TantrumProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TANTRUM", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout TantrumProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "temper", 1 }, "Temper",
                                                  NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -14.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mood", 1 }, "Mood",
                                                   StringArray { "Stutter", "Tape Stop", "Backwards", "Meltdown", "Surprise Me" }, 4));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "length", 1 }, "Fit Length",
                                                  NormalisableRange<float> (100.0f, 2000.0f, 1.0f, 0.5f), 650.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "sulk", 1 }, "Sulk",
                                                  NormalisableRange<float> (0.0f, 4000.0f, 1.0f, 0.5f), 900.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "cooldown", 1 }, "Cooldown",
                                                  NormalisableRange<float> (0.0f, 3000.0f, 1.0f, 0.5f), 400.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                                                  NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "provoke", 1 }, "Provoke", false));
    return l;
}

bool TantrumProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void TantrumProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    histLen = (int) (sr * 6.0);
    hist.setSize (2, histLen);
    hist.clear();
    writePos = 0;
    env = 0.0f;
    envRelease = (float) std::exp (-1.0 / (0.06 * sr));
    xfadeCoef = (float) std::exp (-1.0 / (0.004 * sr));
    state = Calm;
    xfade = 0.0f;
    cooldown = 0;
    lp[0] = lp[1] = 0.0f;
    uiState = Calm;
}

float TantrumProcessor::readHist (int ch, double pos) const
{
    while (pos < 0.0) pos += histLen;
    while (pos >= histLen) pos -= histLen;
    const int i0 = (int) pos;
    const int i1 = (i0 + 1) % histLen;
    const float f = (float) (pos - i0);
    const float* d = hist.getReadPointer (ch);
    return d[i0] + f * (d[i1] - d[i0]);
}

void TantrumProcessor::startFit (double bpm)
{
    const int sel = (int) apvts.getRawParameterValue ("mood")->load();
    mood = sel == Surprise ? rng.nextInt (4) : sel;
    fitLen = juce::jmax (64, (int) (apvts.getRawParameterValue ("length")->load() * 0.001 * sr));
    sulkLen = juce::jmax (1, (int) (apvts.getRawParameterValue ("sulk")->load() * 0.001 * sr));

    const double beat = 60.0 / juce::jlimit (40.0, 300.0, bpm);
    sliceLen = juce::jmax (256, (int) (beat * 0.25 * sr)); // a 16th note
    capture = mood == Backwards ? fitLen / 2 : juce::jmin (sliceLen, fitLen / 2);

    trigPos = writePos;
    readPos = (double) writePos;
    fitPos = 0;
    holdCounter = 0;
    state = Fit;
    ++tantrumCount;
    uiMood = mood;
    uiState = Fit;
}

void TantrumProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, getTotalNumInputChannels());
    const int n = buffer.getNumSamples();
    for (int ch = numCh; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);
    if (numCh == 0) return;

    const float thr = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("temper")->load());
    const float mix = apvts.getRawParameterValue ("mix")->load();
    const int coolLen = (int) (apvts.getRawParameterValue ("cooldown")->load() * 0.001 * sr);
    const bool provoke = apvts.getRawParameterValue ("provoke")->load() > 0.5f;
    const bool provokeEdge = provoke && ! lastProvoke;
    lastProvoke = provoke;

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = *b;

    // MIDI note-ons (a footswitch, say) provoke a fit at their exact sample
    std::vector<int> midiHits;
    for (const auto m : midi)
        if (m.getMessage().isNoteOn() || (m.getMessage().isController() && m.getMessage().getControllerValue() >= 64))
            midiHits.push_back (m.samplePosition);
    size_t midiIdx = 0;

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    float peakEnv = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float inL = L[i];
        const float inR = R ? R[i] : inL;

        const float peak = juce::jmax (std::abs (inL), std::abs (inR));
        env = peak > env ? peak : env * envRelease;
        peakEnv = juce::jmax (peakEnv, env);

        hist.setSample (0, writePos, inL);
        hist.setSample (1, writePos, inR);

        bool hit = (i == 0 && provokeEdge);
        while (midiIdx < midiHits.size() && midiHits[midiIdx] <= i) { hit = true; ++midiIdx; }
        if (state != Fit && cooldown <= 0 && env > thr) hit = true;
        if (hit && state != Fit) { startFit (bpm); tail = 0; }

        float wetL = inL, wetR = inR;
        if (state == Fit || tail > 0)
        {
            const float t = juce::jmin (1.0f, (float) fitPos / (float) fitLen);
            switch (mood)
            {
                case Stutter:
                case Meltdown:
                {
                    if (fitPos < capture) break; // let the hit through, recording it
                    int slice = capture;
                    if (mood == Meltdown)
                        slice = juce::jmax (96, (int) (capture * (1.0f - 0.92f * t * t)));
                    const int phase = (fitPos - capture) % slice;
                    const float edge = juce::jmin (1.0f, juce::jmin ((float) phase, (float) (slice - phase)) / 48.0f);
                    wetL = readHist (0, trigPos + phase) * edge;
                    wetR = readHist (1, trigPos + phase) * edge;
                    if (mood == Meltdown)
                    {
                        const int holdN = 1 + (int) (t * 14.0f);
                        if (holdCounter++ % holdN == 0) { hold[0] = wetL; hold[1] = wetR; }
                        const float steps = 4.0f + (1.0f - t) * 60.0f;
                        const float drive = 1.0f + t * 6.0f;
                        wetL = std::tanh (std::round (hold[0] * drive * steps) / steps);
                        wetR = std::tanh (std::round (hold[1] * drive * steps) / steps);
                    }
                    break;
                }
                case TapeStop:
                {
                    const double rate = std::pow (1.0 - (double) t, 1.6);
                    const float fade = (float) juce::jmin (1.0, rate * 5.0);
                    wetL = readHist (0, readPos) * fade;
                    wetR = readHist (1, readPos) * fade;
                    readPos += rate;
                    break;
                }
                case Backwards:
                {
                    if (fitPos < capture) break;
                    const double p = (double) trigPos + capture - (fitPos - capture);
                    wetL = readHist (0, p);
                    wetR = readHist (1, p);
                    break;
                }
                default: break;
            }
            fitProgress = t;
            if (state == Fit)
            {
                if (++fitPos >= fitLen)
                {
                    state = Sulk;
                    sulkPos = 0;
                    tail = (int) (0.03 * sr);
                    uiState = Sulk;
                }
            }
            else
            {
                --tail;
            }
        }

        // smooth in and out of the fit so nothing clicks
        const float target = state == Fit ? 1.0f : 0.0f;
        xfade = target + (xfade - target) * xfadeCoef;
        float outL = inL + (wetL - inL) * xfade * mix;
        float outR = inR + (wetR - inR) * xfade * mix;

        if (state == Sulk)
        {
            const float s = (float) sulkPos / (float) sulkLen;
            const float gain = 0.4f + 0.6f * s * s;
            const float cutoff = 600.0f + 17000.0f * s * s;
            const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (float) sr);
            lp[0] += a * (outL - lp[0]);
            lp[1] += a * (outR - lp[1]);
            const float sulkMix = 1.0f - s;
            outL = (outL + (lp[0] - outL) * sulkMix * mix) * (1.0f + (gain - 1.0f) * mix);
            outR = (outR + (lp[1] - outR) * sulkMix * mix) * (1.0f + (gain - 1.0f) * mix);
            if (++sulkPos >= sulkLen)
            {
                state = Calm;
                cooldown = coolLen;
                uiState = Calm;
            }
        }
        else
        {
            lp[0] = outL; lp[1] = outR;
            if (state == Calm && cooldown > 0) --cooldown;
        }

        L[i] = outL;
        if (R) R[i] = outR;
        if (++writePos >= histLen) writePos = 0;
    }

    envelopeLevel = peakEnv;
}

juce::AudioProcessorEditor* TantrumProcessor::createEditor() { return new TantrumEditor (*this); }

void TantrumProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TantrumProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TantrumProcessor(); }
