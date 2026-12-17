// Offline test of the looper logic, driven entirely by MIDI like the real footswitch,
// plus a UI snapshot.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

static const double sr = 48000;
static double sig (double t, double f) { return 0.3 * std::sin (2 * juce::MathConstants<double>::pi * f * t) * (0.6 + 0.4 * std::sin (t * 3.1)); }

struct Rig
{
    StockingProcessor p;
    double t = 0; const int block = 256;
    std::vector<std::pair<double, juce::MidiMessage>> ev;
    std::function<double (double)> input = [] (double) { return 0.0; };
    juce::AudioBuffer<float> rec { 2, (int) (sr * 20) };
    Rig() { p.setPlayConfigDetails (2, 2, sr, 256); p.prepareToPlay (sr, 256); rec.clear(); }
    void tap (double at, int cc = 80, double hold = 0.05) { ev.push_back ({ at, juce::MidiMessage::controllerEvent (1, cc, 127) }); ev.push_back ({ at + hold, juce::MidiMessage::controllerEvent (1, cc, 0) }); }
    void runTo (double end)
    {
        while (t < end - 1e-9)
        {
            const int s0 = (int) std::llround (t * sr), n = block;
            juce::AudioBuffer<float> b (2, n); juce::MidiBuffer m;
            for (int i = 0; i < n; ++i) { const float v = (float) input ((s0 + i) / sr); b.setSample (0, i, v); b.setSample (1, i, v); }
            for (auto& [at, msg] : ev) { const int s = (int) std::llround (at * sr); if (s >= s0 && s < s0 + n) m.addEvent (msg, s - s0); }
            p.processBlock (b, m);
            for (int c = 0; c < 2; ++c) if (s0 + n <= rec.getNumSamples()) rec.copyFrom (c, s0, b, c, 0, n);
            t = (s0 + n) / sr;
        }
    }
    double tone (double from, double to, double f)
    {
        const int a = (int) (from * sr), n = (int) ((to - from) * sr); const double w = 2 * juce::MathConstants<double>::pi * f / sr, cw = 2 * std::cos (w); double s1 = 0, s2 = 0;
        for (int i = a; i < a + n; ++i) { const double s0 = rec.getSample (0, i) + cw * s1 - s2; s2 = s1; s1 = s0; }
        return std::sqrt (s1 * s1 + s2 * s2 - cw * s1 * s2) / n;
    }
    double peak (double from, double to) { double pk = 0; for (int i = (int) (from * sr); i < (int) (to * sr); ++i) pk = std::max (pk, (double) std::abs (rec.getSample (0, i))); return pk; }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (! ok) ++fails; };
    const char* names[] = { "Empty", "Recording", "Playing", "Overdubbing", "Stopped" };

    Rig r;
    r.p.apvts.getParameter ("monitor")->setValueNotifyingHost (0.0f);
    r.input = [] (double t) { return t < 2.6 ? sig (t, 220) : (t >= 5.0 && t < 7.0 ? sig (t, 330) : 0.0); };
    r.tap (0.5); r.tap (2.5);                     // record 2 s
    r.runTo (2.45); check (r.p.state == StockingProcessor::Recording, "recording after first tap");
    r.runTo (3.0);  check (r.p.state == StockingProcessor::Playing, "playing after second tap");
    std::cout << "  loop length " << r.p.loopSeconds.load() << " s\n";
    check (std::abs (r.p.loopSeconds.load() - 2.0) < 0.01, "loop is about 2 s");
    r.runTo (4.8);
    {   // the loop should reproduce what went in, away from the seam
        const double L = r.p.loopSeconds.load(); double err = 0;
        for (double tt = 3.1; tt < 4.3; tt += 0.0007)
        {
            const double src = 0.5 + std::fmod (tt - 2.5, L);
            err = std::max (err, std::abs (r.rec.getSample (0, (int) std::llround (tt * sr)) - sig (src, 220)));
        }
        std::cout << "  playback error " << err << "\n";
        check (err < 0.02, "playback matches the recording");
    }
    r.tap (5.0); r.tap (7.0);                     // overdub a 330 Hz layer
    r.runTo (6.0); check (r.p.state == StockingProcessor::Overdubbing, "overdubbing");
    r.runTo (9.0);
    const double dub = r.tone (7.2, 8.8, 330);
    std::cout << "  330 Hz after overdub " << dub << " layers " << r.p.layers.load() << "\n";
    check (dub > 0.03 && r.p.layers == 2, "overdub layer is there");

    // learn CC 81 as Undo, then use it
    r.p.learnTarget = StockingProcessor::Undo;
    r.tap (9.05, 81); r.runTo (9.2);
    check (r.p.mapping[StockingProcessor::Undo] == ((2 << 8) | 81), "learnt CC 81 as Undo");
    r.tap (9.3, 81); r.runTo (11.0);
    const double undone = r.tone (9.5, 10.9, 330);
    std::cout << "  330 Hz after undo " << undone << "\n";
    check (undone < 0.005 && r.tone (9.5, 10.9, 220) > 0.03, "undo took the layer out, kept the first");
    check (r.p.canRedo.load(), "redo available");

    // double tap stops (and the dub the first tap started is reverted)
    r.tap (12.0); r.tap (12.2); r.runTo (12.5);
    check (r.p.state == StockingProcessor::Stopped, std::string ("double tap stops (state ") + names[r.p.state.load()] + ")");
    r.runTo (13.5);
    check (r.peak (12.6, 13.4) < 1e-4, "silent when stopped");
    r.tap (13.6); r.runTo (14.5);
    check (r.p.state == StockingProcessor::Playing && r.peak (13.8, 14.4) > 0.05, "tap again plays from the top");
    check (r.p.layers == 1, "the stray dub from the double tap was reverted");

    // hold for a second empties it
    r.tap (15.0, 80, 1.3); r.runTo (16.5);
    check (r.p.state == StockingProcessor::Empty, std::string ("hold clears (state ") + names[r.p.state.load()] + ")");

    // reverse and half speed don't blow anything up
    {
        Rig q; q.p.apvts.getParameter ("monitor")->setValueNotifyingHost (0.0f);
        q.input = [] (double t) { return t < 2.0 ? sig (t, 440) : 0.0; };
        q.tap (0.2); q.tap (1.2); q.runTo (1.5);
        q.p.apvts.getParameter ("reverse")->setValueNotifyingHost (1.0f); q.p.apvts.getParameter ("half")->setValueNotifyingHost (1.0f);
        q.runTo (4.0);
        bool finite = true; for (int i = 0; i < (int) (4 * sr); ++i) if (! std::isfinite (q.rec.getSample (0, i))) finite = false;
        const double half = q.tone (2.0, 3.8, 220);
        std::cout << "  half speed 220 Hz " << half << "\n";
        check (finite && half > 0.02, "reverse + half speed plays an octave down");
    }

    if (argc > 2)
    {
        Rig q; q.input = [] (double t) { return sig (t, 196); };
        q.tap (0.1); q.tap (1.1); q.tap (1.5); q.tap (2.0); q.tap (2.6); q.runTo (2.9);
        std::unique_ptr<juce::AudioProcessorEditor> ed (q.p.createEditor());
        q.p.mapping[StockingProcessor::Stop] = (2 << 8) | 81;
        auto* e = dynamic_cast<StockingEditor*> (ed.get());
        for (int k = 0; k < 20; ++k) e->timerCallback();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png; auto f = out.getChildFile ("stocking_ui.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
        std::cout << "ui snapshot: " << names[q.p.state.load()] << ", " << q.p.layers.load() << " layers\n";
    }
    std::cout << (fails ? "FAILED " : "all good ") << fails << "\n";
    return fails;
}
