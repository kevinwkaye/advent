// Offline test: it really plays the past, freeze holds it, pitch shifts it, and the rewind rewinds.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

static const double sr = 48000;
struct Rig
{
    RewindProcessor p; double t = 0; const int block = 256;
    std::vector<std::pair<double, juce::MidiMessage>> ev;
    std::function<double (double)> input = [] (double) { return 0.0; };
    juce::AudioBuffer<float> rec { 2, (int) (sr * 12) };
    Rig() { p.setPlayConfigDetails (2, 2, sr, 256); p.prepareToPlay (sr, 256); rec.clear(); }
    void set (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    void cc (double at, int n, int v) { ev.push_back ({ at, juce::MidiMessage::controllerEvent (1, n, v) }); }
    void runTo (double end)
    {
        while (t < end - 1e-9)
        {
            const int s0 = (int) std::llround (t * sr), n = block;
            juce::AudioBuffer<float> b (2, n); juce::MidiBuffer m;
            for (int i = 0; i < n; ++i) { const float v = (float) input ((s0 + i) / sr); b.setSample (0, i, v); b.setSample (1, i, v); }
            for (auto& [at, msg] : ev) { const int s = (int) std::llround (at * sr); if (s >= s0 && s < s0 + n) m.addEvent (msg, s - s0); }
            p.processBlock (b, m);
            if (s0 + n <= rec.getNumSamples()) for (int c = 0; c < 2; ++c) rec.copyFrom (c, s0, b, c, 0, n);
            t = (s0 + n) / sr;
        }
    }
    double tone (double from, double to, double f)
    {
        const int a = (int) (from * sr), n = (int) ((to - from) * sr); const double w = 2 * juce::MathConstants<double>::pi * f / sr, cw = 2 * std::cos (w); double s1 = 0, s2 = 0;
        for (int i = a; i < a + n; ++i) { const double s0 = rec.getSample (0, i) + rec.getSample (1, i) + cw * s1 - s2; s2 = s1; s1 = s0; }
        return std::sqrt (s1 * s1 + s2 * s2 - cw * s1 * s2) / n;
    }
    bool finite() { for (int c = 0; c < 2; ++c) for (int i = 0; i < (int) (t * sr) && i < rec.getNumSamples(); ++i) if (! std::isfinite (rec.getSample (c, i))) return false; return true; }
};
static double sine (double t, double f) { return 0.4 * std::sin (2 * juce::MathConstants<double>::pi * f * t); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    auto check = [&] (bool ok, const juce::String& what) { std::cout << (ok ? "  ok   " : "  FAIL ") << what << "\n"; if (! ok) ++fails; };

    {   // 1. it plays the past: a second after the input stops, you still hear it; later, you don't
        Rig r; r.set ("mix", 1); r.set ("spray", 0); r.set ("reverse", 0); r.set ("past", 1.0f);
        r.input = [] (double t) { return t < 2.0 ? sine (t, 440) : 0.0; };
        r.runTo (4.5);
        const double echo = r.tone (2.25, 2.8, 440), gone = r.tone (3.6, 4.4, 440);
        std::cout << "  440 Hz a moment after input stops " << echo << ", much later " << gone << "\n";
        check (echo > 0.05 && gone < echo * 0.05, "plays the past, then lets go");
        check (r.finite(), "no NaNs");
    }
    {   // 2. freeze holds it forever, toggled by a footswitch tap
        Rig r; r.set ("mix", 1); r.set ("past", 1.0f);
        r.input = [] (double t) { return t < 2.0 ? sine (t, 440) : 0.0; };
        r.cc (1.5, 80, 127); r.cc (1.55, 80, 0);
        r.runTo (6.5);
        const bool frozen = r.p.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
        const double held = r.tone (5.5, 6.4, 440);
        std::cout << "  440 Hz four seconds after input stopped, frozen: " << held << "\n";
        check (frozen && held > 0.05, "a tap freezes time and it holds");
    }
    {   // 3. pitch up an octave
        Rig r; r.set ("mix", 1); r.set ("pitch", 12); r.set ("reverse", 0);
        r.input = [] (double t) { return sine (t, 440); };
        r.runTo (3.0);
        const double hi = r.tone (2.0, 2.9, 880), lo = r.tone (2.0, 2.9, 440);
        std::cout << "  pitch +12: 880 Hz " << hi << ", 440 Hz " << lo << "\n";
        check (hi > 4 * lo, "pitch shift goes up an octave");
    }
    {   // 4. hold the switch: rewind; release: it springs back. Expression sets Past.
        Rig r; r.set ("mix", 0.7f);
        r.input = [] (double t) { return sine (t, 330) * (0.5 + 0.5 * std::sin (t * 2)); };
        r.cc (3.0, 80, 127); r.cc (4.5, 80, 0);
        r.runTo (4.4);
        const float during = r.p.rewindAmount.load();
        const bool notFrozen = r.p.apvts.getRawParameterValue ("freeze")->load() < 0.5f;
        r.runTo (7.5);
        const float after = r.p.rewindAmount.load();
        std::cout << "  rewind while held " << during << " s, two seconds after release " << after << " s\n";
        check (during > 0.8 && after < during * 0.3 && notFrozen, "hold rewinds, doesn't freeze, and springs back");
        r.cc (7.6, 11, 0); r.runTo (7.8);
        check (r.p.apvts.getRawParameterValue ("past")->load() < 0.05f, "expression pedal sets Past");
        check (r.finite(), "no NaNs while rewinding");
    }
    {   // 5. the worst settings still behave
        Rig r; r.set ("mix", 1); r.set ("feedback", 0.85f); r.set ("density", 80); r.set ("size", 500); r.set ("scatter", 1); r.set ("pitch", -12);
        r.input = [] (double t) { return t < 1 ? sine (t, 220) : 0.0; };
        r.runTo (8.0);
        double pk = 0; for (int i = 0; i < (int) (8 * sr); ++i) pk = std::max (pk, (double) std::abs (r.rec.getSample (0, i)));
        std::cout << "  max clouds peak " << pk << "\n";
        check (r.finite() && pk < 2.0, "maximum clouds stay sane");
    }
    if (argc > 2)
    {
        Rig r; r.input = [] (double t) { return sine (t, 196) * std::pow (std::max (0.0, std::sin (t * 3.0)), 2.0) + sine (t, 294) * 0.5 * std::pow (std::max (0.0, std::sin (t * 2.1 + 1)), 3.0); };
        r.set ("density", 30); r.set ("spray", 0.5f); r.set ("past", 2.5f);
        r.runTo (7.9);
        std::unique_ptr<juce::AudioProcessorEditor> ed (r.p.createEditor());
        auto* e = dynamic_cast<RewindEditor*> (ed.get());
        for (int k = 0; k < 20; ++k) e->timerCallback();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png; auto f = out.getChildFile ("rewind_ui.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
        std::cout << "ui snapshot written\n";
    }
    std::cout << (fails ? "FAILED " : "all good ") << fails << "\n";
    return fails;
}
