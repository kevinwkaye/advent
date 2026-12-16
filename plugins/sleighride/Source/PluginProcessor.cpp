#include "PluginProcessor.h"
#include "PluginEditor.h"

// name, tagline, wave(0 saw 1 square 2 bell), detune, sub, sherry, cutoff, reso, envAmt, A, D, S, R,
// arp, mode(0 up 1 down 2 up&down 3 random 4 gallop), rate(0 1/8 1/8T 1/16 1/16T 1/32), octaves, gate, jingle, echo, level dB
const SleighPreset SleighrideProcessor::presets[] = {
    { "Sleighride",                  "Dashing through the mix.",                         0, 0.30f, 0.30f, 0.00f, 0.55f, 0.30f, 0.45f, 0.003f, 0.35f, 0.40f, 0.25f, true,  4, 2, 2, 0.55f, 0.45f, 0.25f, -8 },
    { "Mince Pie Pad",               "Warm, sweet, and you've had six.",                 0, 0.55f, 0.20f, 0.10f, 0.38f, 0.15f, 0.20f, 1.20f,  1.50f, 0.80f, 2.50f, false, 0, 2, 1, 0.80f, 0.00f, 0.30f, -10 },
    { "Overcooked Sprouts",          "Boiled since November. Detuned beyond rescue.",    0, 1.00f, 0.00f, 0.25f, 0.70f, 0.45f, 0.30f, 0.010f, 0.60f, 0.60f, 0.40f, false, 0, 2, 1, 0.80f, 0.00f, 0.15f, -10 },
    { "Grandad Found the Sherry",    "Every note a slightly different key. Cheers!",     1, 0.40f, 0.25f, 1.00f, 0.50f, 0.25f, 0.25f, 0.020f, 0.80f, 0.70f, 0.60f, false, 0, 2, 1, 0.80f, 0.10f, 0.35f, -9 },
    { "Rudolph's Nose Bass",         "Glows red. Mostly from the resonance.",            1, 0.10f, 0.90f, 0.00f, 0.32f, 0.75f, 0.55f, 0.002f, 0.30f, 0.50f, 0.12f, false, 0, 2, 1, 0.80f, 0.00f, 0.00f, -7 },
    { "Tinsel Pluck",                "Sheds everywhere. You'll be finding it in July.",  0, 0.25f, 0.10f, 0.00f, 0.42f, 0.35f, 0.80f, 0.001f, 0.22f, 0.00f, 0.30f, true,  0, 2, 3, 0.45f, 0.65f, 0.40f, -8 },
    { "Glockenspiel of Regret",      "Rings out long after the argument ended.",         2, 0.20f, 0.00f, 0.00f, 0.85f, 0.10f, 0.50f, 0.001f, 2.50f, 0.00f, 3.00f, false, 0, 2, 1, 0.80f, 0.25f, 0.35f, -9 },
    { "Office Party Lead",           "Someone's photocopied something. Again.",          1, 0.35f, 0.15f, 0.30f, 0.62f, 0.40f, 0.35f, 0.010f, 0.40f, 0.75f, 0.30f, false, 0, 2, 1, 0.80f, 0.00f, 0.30f, -11 },
    { "Batteries Not Included",      "The toy works for exactly one arpeggio.",          1, 0.05f, 0.00f, 0.55f, 0.48f, 0.55f, 0.60f, 0.001f, 0.12f, 0.00f, 0.08f, true,  3, 4, 2, 0.30f, 0.20f, 0.20f, -9 },
    { "Boxing Day Hangover",         "Slow. Flat. Please stop the jingling.",            0, 0.45f, 0.40f, 0.70f, 0.22f, 0.20f, 0.15f, 0.12f,  2.00f, 0.70f, 1.50f, true,  1, 0, 2, 0.90f, 0.05f, 0.45f, -6 },
    { "Elf on the Shelf Is Watching","It moved. You didn't touch it. It moved.",         2, 0.10f, 0.00f, 0.15f, 0.90f, 0.20f, 0.40f, 0.001f, 0.50f, 0.10f, 0.60f, true,  3, 3, 3, 0.50f, 0.35f, 0.35f, -10 },
    { "Silent Night (Not)",          "Sixteen reindeer on the roof. In hobnail boots.",  0, 0.60f, 0.60f, 0.20f, 0.60f, 0.50f, 0.70f, 0.001f, 0.18f, 0.20f, 0.15f, true,  2, 4, 4, 0.60f, 1.00f, 0.30f, -11 },
};
const int SleighrideProcessor::numPresets = (int) (sizeof (presets) / sizeof (presets[0]));

namespace
{
inline float polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}
inline float saw (double ph, double dt) { return (float) (2.0 * ph - 1.0) - polyBlep (ph, dt); }
inline float square (double ph, double dt)
{
    float v = ph < 0.5 ? 1.0f : -1.0f;
    v += polyBlep (ph, dt);
    v -= polyBlep (std::fmod (ph + 0.5, 1.0), dt);
    return v;
}
// TPT state variable filter, one step; returns low-pass, writes band-pass
inline float svf (float x, float g, float k, float& ic1, float& ic2, float* bp = nullptr)
{
    const float v3 = x - ic2, v1 = (ic1 + g * v3) / (1.0f + g * (g + k)), v2 = ic2 + g * v1;
    ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
    if (bp) *bp = v1;
    return v2;
}
const double rateBeats[] = { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
}

SleighrideProcessor::SleighrideProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SLEIGHRIDE", createLayout())
{
    setCurrentProgram (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout SleighrideProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel (unit))); };
    auto secs = [] (float lo, float hi) { NormalisableRange<float> r (lo, hi, 0.001f); r.setSkewForCentre (lo + (hi - lo) * 0.12f); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "wave", 1 }, "Wave", StringArray { "Saw", "Square", "Bell" }, 0));
    f ("detune", "Detune", { 0.0f, 1.0f, 0.001f }, 0.3f);
    f ("sub", "Sub", { 0.0f, 1.0f, 0.001f }, 0.3f);
    f ("sherry", "Sherry", { 0.0f, 1.0f, 0.001f }, 0.0f);
    f ("cutoff", "Cutoff", { 0.0f, 1.0f, 0.001f }, 0.55f);
    f ("reso", "Resonance", { 0.0f, 1.0f, 0.001f }, 0.3f);
    f ("envamt", "Filter Env", { 0.0f, 1.0f, 0.001f }, 0.45f);
    f ("attack", "Attack", secs (0.001f, 4.0f), 0.003f, "s");
    f ("decay", "Decay", secs (0.01f, 4.0f), 0.35f, "s");
    f ("sustain", "Sustain", { 0.0f, 1.0f, 0.001f }, 0.4f);
    f ("release", "Release", secs (0.01f, 6.0f), 0.25f, "s");
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "arp", 1 }, "Arp", true));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arpmode", 1 }, "Arp Mode", StringArray { "Up", "Down", "Up & Down", "Random", "Gallop" }, 4));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arprate", 1 }, "Arp Rate", StringArray { "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 2));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "arpoct", 1 }, "Arp Octaves", 1, 4, 2));
    f ("arpgate", "Arp Gate", { 0.1f, 1.0f, 0.001f }, 0.55f);
    f ("bpm", "Tempo", { 60.0f, 200.0f, 0.1f }, 120.0f, "bpm");
    f ("jingle", "Jingle", { 0.0f, 1.0f, 0.001f }, 0.45f);
    f ("echo", "Echo", { 0.0f, 1.0f, 0.001f }, 0.25f);
    f ("level", "Level", { -30.0f, 6.0f, 0.01f }, -8.0f, "dB");
    return l;
}

int SleighrideProcessor::getNumPrograms() { return numPresets; }
const juce::String SleighrideProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : ""; }

void SleighrideProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, numPresets)) return;
    program = i;
    const auto& p = presets[i];
    auto set = [&] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("wave", (float) p.wave); set ("detune", p.detune); set ("sub", p.sub); set ("sherry", p.sherry);
    set ("cutoff", p.cutoff); set ("reso", p.reso); set ("envamt", p.envAmt);
    set ("attack", p.a); set ("decay", p.d); set ("sustain", p.s); set ("release", p.r);
    set ("arp", p.arp ? 1.0f : 0.0f); set ("arpmode", (float) p.mode); set ("arprate", (float) p.rate); set ("arpoct", (float) p.oct);
    set ("arpgate", p.gate); set ("jingle", p.jingle); set ("echo", p.echo); set ("level", p.level);
}

bool SleighrideProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    auto o = b.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void SleighrideProcessor::prepareToPlay (double s, int)
{
    sr = s;
    for (auto& v : voices) v = Voice();
    held.clear(); latched.clear(); arpPos = 0; arpIdx = 0;
    bell = Bell();
    dlL.assign ((size_t) (s * 2.2), 0.0f); dlR.assign ((size_t) (s * 2.2), 0.0f); dlPos = 0;
    cutS.reset (s, 0.02); levelS.reset (s, 0.03);
    cutS.setCurrentAndTargetValue (apvts.getRawParameterValue ("cutoff")->load());
    levelS.setCurrentAndTargetValue (apvts.getRawParameterValue ("level")->load());
    keyboard.reset();
}

void SleighrideProcessor::triggerBell (float vel)
{
    const float j = apvts.getRawParameterValue ("jingle")->load();
    if (j <= 0.001f) return;
    // a sleigh bell is a few little balls hitting the shell in quick succession
    const float amp = vel * j;
    bell.env = juce::jmax (bell.env, amp);
    for (int k = 0; k < 3; ++k)
    {
        bell.next[k] = (int) (sr * (0.018 + 0.017 * k + rng.nextFloat() * 0.012));
        bell.nextAmp[k] = amp * (0.65f - 0.17f * (float) k) * (0.8f + rng.nextFloat() * 0.4f);
    }
    ++jingles;
}

float SleighrideProcessor::renderBell()
{
    for (int k = 0; k < 3; ++k)
        if (bell.next[k] >= 0 && bell.next[k]-- == 0) bell.env = juce::jmax (bell.env, bell.nextAmp[k]);
    if (bell.env < 1e-5f) { bell.env = 0; return 0.0f; }
    const float n = (rng.nextFloat() * 2 - 1) * bell.env;
    bell.env *= (float) std::exp (-1.0 / (0.028 * sr));
    auto g = [this] (float fc) { return (float) std::tan (juce::MathConstants<double>::pi * juce::jmin (fc, (float) sr * 0.45f) / sr); };
    float b1 = 0, b2 = 0, b3 = 0;
    svf (n, g (4700), 0.06f, bell.bp1a, bell.bp1b, &b1);
    svf (n, g (6900), 0.05f, bell.bp2a, bell.bp2b, &b2);
    svf (n, g (9300), 0.05f, bell.bp3a, bell.bp3b, &b3);
    return (b1 + b2 * 0.8f + b3 * 0.6f) * 0.55f;
}

void SleighrideProcessor::noteOn (int note, float vel, int offAfter)
{
    Voice* v = nullptr;
    for (auto& x : voices) if (x.stage == 0) { v = &x; break; }
    if (! v) { v = &voices[0]; for (auto& x : voices) if (x.age < v->age) v = &x; }
    v->note = note; v->vel = vel; v->held = true; v->sustained = false; v->stage = 1; v->fEnv = 1.0f;
    v->age = ++ageCounter; v->offIn = offAfter;
    for (auto& p : v->ph) p = rng.nextDouble();
    const float sherry = apvts.getRawParameterValue ("sherry")->load();
    v->drift = (rng.nextFloat() - 0.5f) * sherry * 1.4f; v->driftTarget = v->drift;
    v->wob = rng.nextFloat() * 6.28f;
    v->pan = (rng.nextFloat() - 0.5f) * 0.5f;
    triggerBell (vel);
}

void SleighrideProcessor::noteOff (int note)
{
    for (auto& v : voices)
        if (v.note == note && v.stage > 0 && v.stage < 4 && v.offIn < 0)
        {
            v.held = false;
            if (sustain) v.sustained = true; else v.stage = 4;
        }
}

void SleighrideProcessor::handleMidi (const juce::MidiMessage& m)
{
    const bool arpOn = apvts.getRawParameterValue ("arp")->load() > 0.5f;
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        const bool wasEmpty = held.empty() && latched.empty();
        if (std::find (held.begin(), held.end(), n) == held.end()) held.push_back (n);
        if (arpOn) { if (wasEmpty) { arpPos = 0; arpIdx = 0; arpDir = 1; gallop = 0; } }
        else noteOn (n, m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber();
        held.erase (std::remove (held.begin(), held.end(), n), held.end());
        if (sustain && std::find (latched.begin(), latched.end(), n) == latched.end()) latched.push_back (n);
        noteOff (n);
    }
    else if (m.isPitchWheel()) bend = std::pow (2.0f, (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f / 12.0f);
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), val = m.getControllerValue();
        if (cc == 1) modWheel = val / 127.0f;
        else if (cc == 4 || cc == 11) apvts.getParameter ("cutoff")->setValueNotifyingHost (val / 127.0f);
        else if (cc == 64)
        {
            sustain = val >= 64;
            if (! sustain)
            {
                latched.clear();
                for (auto& v : voices) if (v.sustained) { v.sustained = false; v.stage = 4; }
            }
        }
        else if (cc < 120 && cc != 7 && cc != 10 && cc != 0 && cc != 32)
        {   // any other switch toggles the arp
            const bool press = val >= 64;
            if (press && ! lastSwitch)
            {
                auto* p = apvts.getParameter ("arp"); const bool nowOn = p->getValue() < 0.5f;
                p->setValueNotifyingHost (nowOn ? 1.0f : 0.0f);
                for (auto& v : voices) if (v.stage > 0 && v.stage < 4) v.stage = 4;
                if (! nowOn) for (int n : held) noteOn (n, 0.8f);
                arpPos = 0;
            }
            lastSwitch = press;
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        held.clear(); latched.clear();
        for (auto& v : voices) if (v.stage > 0) v.stage = 4;
    }
}

void SleighrideProcessor::arpTick()
{
    std::vector<int> base (held);
    for (int n : latched) if (std::find (base.begin(), base.end(), n) == base.end()) base.push_back (n);
    const int mode = (int) apvts.getRawParameterValue ("arpmode")->load();
    const int rate = (int) apvts.getRawParameterValue ("arprate")->load();
    const double bpm = hostBpm > 20 ? hostBpm : apvts.getRawParameterValue ("bpm")->load();
    const double step = 60.0 / bpm * rateBeats[juce::jlimit (0, 4, rate)] * sr;
    if (base.empty()) { arpPos = step; return; }
    std::sort (base.begin(), base.end());
    const int oct = (int) apvts.getRawParameterValue ("arpoct")->load();
    std::vector<int> seq;
    for (int o = 0; o < oct; ++o) for (int n : base) if (n + 12 * o < 128) seq.push_back (n + 12 * o);
    const int len = (int) seq.size();
    int idx = 0;
    if (mode == 0 || mode == 4) idx = arpIdx % len;
    else if (mode == 1) idx = len - 1 - (arpIdx % len);
    else if (mode == 2)
    {
        const int span = juce::jmax (1, 2 * len - 2), p = arpIdx % span;
        idx = len == 1 ? 0 : (p < len ? p : span - p);
    }
    else idx = rng.nextInt (len);
    ++arpIdx;
    // gallop: da-da-DUM, da-da-DUM
    double mult = 1.0; float vel = 0.8f;
    if (mode == 4) { const int g = gallop++ % 3; mult = g == 2 ? 2.0 : 1.0; vel = g == 2 ? 1.0f : 0.62f; }
    const float gate = apvts.getRawParameterValue ("arpgate")->load();
    noteOn (seq[(size_t) idx], vel, juce::jmax (8, (int) (step * mult * gate)));
    ++arpSteps;
    arpPos += step * mult;
}

float SleighrideProcessor::renderVoice (Voice& v, float& right)
{
    right = 0;
    if (v.stage == 0) return 0;
    const int wave = (int) apvts.getRawParameterValue ("wave")->load();
    const float detune = apvts.getRawParameterValue ("detune")->load();
    const float subAmt = apvts.getRawParameterValue ("sub")->load();
    const float sherry = apvts.getRawParameterValue ("sherry")->load();
    const float a = apvts.getRawParameterValue ("attack")->load(), d = apvts.getRawParameterValue ("decay")->load();
    const float s = apvts.getRawParameterValue ("sustain")->load(), r = apvts.getRawParameterValue ("release")->load();

    // envelope
    if (v.offIn > 0 && --v.offIn == 0) { v.held = false; v.stage = 4; }
    switch (v.stage)
    {
        case 1: v.env += 1.0f / (float) (juce::jmax (0.001f, a) * sr); if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 2; } break;
        case 2: v.env = s + (v.env - s) * (float) std::exp (-4.0 / (d * sr)); if (std::abs (v.env - s) < 1e-4f) v.stage = 3; break;
        case 3: v.env = s; if (s < 1e-4f) v.stage = 4; break;
        case 4: v.env *= (float) std::exp (-5.0 / (r * sr)); if (v.env < 1e-4f) { v.stage = 0; v.env = 0; v.note = -1; return 0; } break;
        default: break;
    }
    v.fEnv *= (float) std::exp (-3.0 / (juce::jmax (0.02f, d) * sr));

    // the sherry: pitch wanders, and wobbles, more the more you pour
    if (sherry > 0)
    {
        if (rng.nextInt ((int) sr / 3 + 1) == 0) v.driftTarget = (rng.nextFloat() - 0.5f) * sherry * 1.6f;
        v.drift += (v.driftTarget - v.drift) * (float) (2.0 / sr);
    }
    v.wob += (float) (juce::MathConstants<double>::twoPi * (0.4 + sherry * 0.9) / sr);
    if (v.wob > 6.2832f) v.wob -= 6.2832f;
    const float vib = modWheel * 0.35f * std::sin (v.wob * 9.0f);
    const float semis = (float) (v.note - 69) + v.drift + std::sin (v.wob) * sherry * 0.4f + vib;
    const double f = 440.0 * std::pow (2.0, semis / 12.0) * bend;
    const double cents = detune * 38.0;
    const double fs[3] = { f, f * std::pow (2.0, cents / 1200.0), f * std::pow (2.0, -cents / 1200.0) };
    float l = 0, rr = 0, c = 0;
    if (wave == 2)
    {   // bell: FM, the brightness falls away with the filter envelope
        const double dt = f / sr;
        v.fmPh += dt * 3.5; if (v.fmPh >= 1) v.fmPh -= 1;
        const float idx = 0.6f + 5.0f * v.fEnv * (0.3f + apvts.getRawParameterValue ("envamt")->load());
        const float mod = std::sin ((float) (juce::MathConstants<double>::twoPi * v.fmPh)) * idx;
        for (int k = 0; k < 3; ++k) { v.ph[k] += fs[k] * (k == 0 ? 1.0 : 1.0 + detune * 0.004) / sr; v.ph[k] -= std::floor (v.ph[k]); }
        c = std::sin ((float) (juce::MathConstants<double>::twoPi * v.ph[0]) + mod);
        const float side = detune * 0.6f;
        l = std::sin ((float) (juce::MathConstants<double>::twoPi * v.ph[1]) + mod * 0.8f) * side;
        rr = std::sin ((float) (juce::MathConstants<double>::twoPi * v.ph[2]) + mod * 0.8f) * side;
    }
    else
    {
        float o[3];
        for (int k = 0; k < 3; ++k)
        {
            const double dt = fs[k] / sr;
            v.ph[k] += dt; if (v.ph[k] >= 1) v.ph[k] -= 1;
            o[k] = wave == 0 ? saw (v.ph[k], dt) : square (v.ph[k], dt) * 0.8f;
        }
        const float side = juce::jmin (1.0f, detune * 2.0f) * 0.75f;
        c = o[0]; l = o[1] * side; rr = o[2] * side;
    }
    // sub: a sine an octave down
    v.subPh += f * 0.5 / sr; if (v.subPh >= 1) v.subPh -= 1;
    const float sub = std::sin ((float) (juce::MathConstants<double>::twoPi * v.subPh)) * subAmt * 0.9f;
    float L = c + l + rr * 0.2f, R = c + rr + l * 0.2f;
    // filter
    const float cut = cutS.getCurrentValue();
    const float envAmt = apvts.getRawParameterValue ("envamt")->load();
    const float reso = apvts.getRawParameterValue ("reso")->load();
    float fc = 60.0f * std::pow (2.0f, cut * 8.4f + envAmt * v.fEnv * 5.5f) + (float) f * 0.5f;
    fc = juce::jlimit (30.0f, (float) sr * 0.45f, fc);
    const float g = (float) std::tan (juce::MathConstants<double>::pi * fc / sr), k = 2.0f - 1.85f * reso;
    L = svf (L, g, k, v.ic1, v.ic2); R = svf (R, g, k, v.ic1b, v.ic2b);
    L += sub; R += sub;
    const float amp = v.env * (0.35f + 0.65f * v.vel) * 0.32f;
    right = R * amp * (1.0f + v.pan);
    return L * amp * (1.0f - v.pan);
}

void SleighrideProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nch = getTotalNumOutputChannels();
    buffer.clear();
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    hostBpm = 0;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) hostBpm = *b;

    cutS.setTargetValue (apvts.getRawParameterValue ("cutoff")->load());
    levelS.setTargetValue (apvts.getRawParameterValue ("level")->load());
    const float echo = apvts.getRawParameterValue ("echo")->load();
    const double bpm = hostBpm > 20 ? hostBpm : apvts.getRawParameterValue ("bpm")->load();
    const int dly = juce::jlimit (1, (int) dlL.size() - 1, (int) (60.0 / bpm * 0.75 * sr));
    const float fb = 0.25f + echo * 0.35f, aLp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 3500.0f / (float) sr);
    const float aDc = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 15.0f / (float) sr);

    auto it = midi.begin();
    float* L = buffer.getWritePointer (0); float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    float pk = 0;
    for (int i = 0; i < n; ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i) { handleMidi ((*it).getMessage()); ++it; }
        if (apvts.getRawParameterValue ("arp")->load() > 0.5f)
        {
            arpPos -= 1.0;
            if (arpPos <= 0) arpTick();
        }
        cutS.getNextValue();
        float l = 0, r = 0;
        int active = 0;
        for (auto& v : voices) { float vr; l += renderVoice (v, vr); r += vr; if (v.stage) ++active; }
        const float b = renderBell(); l += b; r += b * 0.9f;
        // ping-pong echo, dotted eighths
        const int rp = (dlPos - dly + (int) dlL.size()) % (int) dlL.size();
        const float eL = dlL[(size_t) rp], eR = dlR[(size_t) rp];
        echoLpL += aLp * ((l + r) * 0.5f + eR * fb - echoLpL); echoLpR += aLp * (eL * fb - echoLpR);
        dlL[(size_t) dlPos] = echoLpL; dlR[(size_t) dlPos] = echoLpR;
        dlPos = (dlPos + 1) % (int) dlL.size();
        l += eL * echo; r += eR * echo;
        // DC block and a soft ceiling
        dcL += aDc * (l - dcL); dcR += aDc * (r - dcR); l -= dcL; r -= dcR;
        const float lv = juce::Decibels::decibelsToGain (levelS.getNextValue()) * 2.0f;
        l = std::tanh (l * lv) * 0.9f; r = std::tanh (r * lv) * 0.9f;
        if (R) { L[i] = l; R[i] = r; } else L[i] = (l + r) * 0.5f;
        pk = juce::jmax (pk, std::abs (l), std::abs (r));
        if (i == n - 1) activeVoices = active;
    }
    while (it != midi.end()) { handleMidi ((*it).getMessage()); ++it; }
    outLevel = pk;
    midi.clear();
}

juce::AudioProcessorEditor* SleighrideProcessor::createEditor() { return new SleighrideEditor (*this); }
void SleighrideProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto st = apvts.copyState(); st.setProperty ("program", program.load(), nullptr);
    if (auto x = st.createXml()) copyXmlToBinary (*x, d);
}
void SleighrideProcessor::setStateInformation (const void* d, int s)
{
    if (auto x = getXmlFromBinary (d, s))
        if (x->hasTagName (apvts.state.getType()))
        {
            auto st = juce::ValueTree::fromXml (*x);
            program = (int) st.getProperty ("program", 0);
            apvts.replaceState (st);
        }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SleighrideProcessor(); }
