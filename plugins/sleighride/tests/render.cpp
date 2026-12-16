// Offline smoke test: every preset renders, stays finite and in range, and goes quiet after release;
// the arp steps at the right speed, sustain latches it, a spare switch toggles it.
// Also writes a demo clip per preset (for the door page) and two UI snapshots.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

struct Ev { double t; juce::MidiMessage m; };

static juce::AudioBuffer<float> run (SleighrideProcessor& p, double sr, int len, std::vector<Ev> evs, int block = 256)
{
    std::sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    juce::AudioBuffer<float> all (2, len); all.clear();
    size_t e = 0;
    for (int pos = 0; pos < len; pos += block)
    {
        const int n = juce::jmin (block, len - pos);
        juce::MidiBuffer midi;
        while (e < evs.size() && (int) (evs[e].t * sr) < pos + n) { midi.addEvent (evs[e].m, juce::jmax (0, (int) (evs[e].t * sr) - pos)); ++e; }
        juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, n); p.processBlock (b, midi);
    }
    return all;
}

static void chord (std::vector<Ev>& ev, double t0, double dur, std::initializer_list<int> notes, float vel = 0.8f)
{
    for (int n : notes) { ev.push_back ({ t0, juce::MidiMessage::noteOn (1, n, vel) }); ev.push_back ({ t0 + dur, juce::MidiMessage::noteOff (1, n) }); }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000;
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    auto fail = [&] (const juce::String& s) { std::cout << "  FAIL " << s << "\n"; ++fails; };

    // 1. every preset: a chord for 3 s, then 5 s to die away
    for (int pi = 0; pi < SleighrideProcessor::numPresets; ++pi)
    {
        SleighrideProcessor p; p.setPlayConfigDetails (0, 2, sr, 256); p.setCurrentProgram (pi); p.prepareToPlay (sr, 256);
        std::vector<Ev> ev; chord (ev, 0.05, 3.0, { 60, 64, 67 });
        auto b = run (p, sr, (int) (sr * 8), ev);
        double peak = 0, tail = 0; bool nan = false;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i)
        { const float v = b.getSample (c, i); if (! std::isfinite (v)) nan = true; peak = std::max (peak, (double) std::abs (v)); if (i > b.getNumSamples() - (int) (sr * 0.25)) tail = std::max (tail, (double) std::abs (v)); }
        std::cout << SleighrideProcessor::presets[pi].name << ": peak " << peak << " tail " << tail << " steps " << p.arpSteps.load() << "\n";
        if (nan) fail ("NaN"); if (peak > 0.95 || peak < 0.08) fail ("level out of range"); if (tail > 0.02) fail ("didn't go quiet");
    }

    // 2. arp timing: gallop at 1/16, 120 bpm: three steps every half beat-pair (0.5 s) -> ~18 in 3 s
    {
        SleighrideProcessor p; p.setPlayConfigDetails (0, 2, sr, 256); p.setCurrentProgram (0); p.prepareToPlay (sr, 256);
        std::vector<Ev> ev; chord (ev, 0.0, 3.0, { 60, 64, 67 });
        run (p, sr, (int) (sr * 3.0), ev);
        std::cout << "gallop steps in 3 s: " << p.arpSteps.load() << "\n";
        if (std::abs (p.arpSteps.load() - 18) > 1) fail ("arp timing");
    }
    // 3. sustain latches the arp; a spare switch turns it off
    {
        SleighrideProcessor p; p.setPlayConfigDetails (0, 2, sr, 256); p.setCurrentProgram (5); p.prepareToPlay (sr, 256);
        std::vector<Ev> ev; chord (ev, 0.0, 0.5, { 60, 64 });
        ev.push_back ({ 0.2, juce::MidiMessage::controllerEvent (1, 64, 127) });
        run (p, sr, (int) (sr * 2.0), ev);
        const int a = p.arpSteps.load();
        run (p, sr, (int) (sr * 1.0), { { 0.0, juce::MidiMessage::controllerEvent (1, 64, 0) } });
        const int b = p.arpSteps.load();
        run (p, sr, (int) (sr * 1.0), {});
        const int c = p.arpSteps.load();
        std::cout << "latch: steps " << a << " -> " << b << " -> " << c << "\n";
        if (a < 12) fail ("latch didn't hold the arp"); if (c - b > 1) fail ("arp kept going after sustain up");
        const bool before = p.apvts.getRawParameterValue ("arp")->load() > 0.5f;
        run (p, sr, 2048, { { 0.0, juce::MidiMessage::controllerEvent (1, 80, 127) }, { 0.01, juce::MidiMessage::controllerEvent (1, 80, 0) } });
        const bool after = p.apvts.getRawParameterValue ("arp")->load() > 0.5f;
        if (before == after) fail ("footswitch didn't toggle the arp");
        run (p, sr, 2048, { { 0.0, juce::MidiMessage::controllerEvent (1, 11, 0) } });
        if (p.apvts.getRawParameterValue ("cutoff")->load() > 0.01f) fail ("expression didn't move cutoff");
    }

    // 4. demo clips for the door page
    for (int pi = 0; pi < SleighrideProcessor::numPresets; ++pi)
    {
        SleighrideProcessor p; p.setPlayConfigDetails (0, 2, sr, 256); p.setCurrentProgram (pi); p.prepareToPlay (sr, 256);
        const juce::String name (SleighrideProcessor::presets[pi].name);
        std::vector<Ev> ev;
        if (name.contains ("Bass"))
        {
            const int line[] = { 36, 36, 48, 36, 43, 46, 36, 48, 33, 33, 45, 33, 41, 43, 45, 41 };
            for (int i = 0; i < 32; ++i) chord (ev, 0.05 + i * 0.1875, 0.15, { line[i % 16] }, i % 4 == 0 ? 1.0f : 0.7f);
        }
        else if (name.contains ("Lead") || name.contains ("Glock"))
        {   // a little tune of our own
            const int mel[] = { 76, 79, 81, 79, 76, 74, 72, 74, 76, 76, 74, 72, 71, 72, 74, 67 };
            const double len[] = { .25, .25, .5, .25, .25, .5, .25, .25, .5, .25, .25, .25, .25, .5, .5, 1.0 };
            double t = 0.05; for (int i = 0; i < 16; ++i) { chord (ev, t, len[i] * 0.9, { mel[i] }); t += len[i]; }
            chord (ev, 0.05, 2.0, { 48, 60 }, 0.5f); chord (ev, 2.05, 2.5, { 43, 55 }, 0.5f);
        }
        else
        {
            chord (ev, 0.05, 1.45, { 60, 64, 67 }); chord (ev, 1.55, 1.45, { 57, 60, 64 }); chord (ev, 3.05, 1.45, { 53, 57, 60, 65 }); chord (ev, 4.55, 1.45, { 55, 59, 62, 67 });
        }
        auto b = run (p, sr, (int) (sr * 7.5), ev);
        b.applyGainRamp (b.getNumSamples() - (int) (sr * 0.4), (int) (sr * 0.4), 1.0f, 0.0f);
        juce::WavAudioFormat wav; auto f = out.getChildFile ("preset" + juce::String (pi).paddedLeft ('0', 2) + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 16, {}, 0)); if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    if (argc > 2)
    {
        SleighrideProcessor p; p.setPlayConfigDetails (0, 2, sr, 256); p.prepareToPlay (sr, 256);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* e = dynamic_cast<SleighrideEditor*> (ed.get());
        e->sleighX = 0.42f;
        std::vector<Ev> ev; chord (ev, 0.0, 2.0, { 60, 64, 67 });
        juce::MidiBuffer m; for (auto& x : ev) if (x.t == 0.0) m.addEvent (x.m, 0);
        juce::AudioBuffer<float> b (2, 256);
        for (int k = 0; k < 40; ++k) { if (k == 0) p.processBlock (b, m); else { juce::MidiBuffer none; for (int j = 0; j < 8; ++j) p.processBlock (b, none); } e->timerCallback(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png; auto f = out.getChildFile ("sleighride_ui.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
        std::cout << "ui snapshot written, sleigh at " << e->sleighX << "\n";
    }
    std::cout << (fails ? "FAILED " : "ok ") << fails << "\n";
    return fails;
}
