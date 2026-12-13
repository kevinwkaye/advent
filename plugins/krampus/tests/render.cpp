// Offline smoke test: checks the octave-up and sub actually appear, nothing blows up, and renders the face at two moods.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

static double goertzel (const juce::AudioBuffer<float>& b, double sr, double f, int from, int len)
{
    const double w = 2 * juce::MathConstants<double>::pi * f / sr, cw = 2 * std::cos (w); double s0 = 0, s1 = 0, s2 = 0;
    for (int i = from; i < from + len; ++i) { s0 = b.getSample (0, i) + cw * s1 - s2; s2 = s1; s1 = s0; }
    return std::sqrt (s1 * s1 + s2 * s2 - cw * s1 * s2) / len;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000; const int block = 480, len = (int) (sr * 3); const double f0 = 110.0;
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    struct Cfg { const char* name; float oct, sub, gate; bool naughty; };
    Cfg cfgs[] = { { "plain", 0, 0, 0, false }, { "octave", 1, 0, 0, false }, { "sub", 0, 1, 0, false }, { "naughty", 0.6f, 0.6f, 0.3f, true } };
    double base[3] = { 0, 0, 0 };
    for (auto& c : cfgs)
    {
        KrampusProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        set ("octave", c.oct); set ("sub", c.sub); set ("gate", c.gate); set ("naughty", c.naughty ? 1.0f : 0.0f); set ("tone", 0.8f);
        juce::AudioBuffer<float> all (2, len);
        for (int i = 0; i < len; ++i)
        {   // a plucked A string, re-struck every 1.5 s, then silence for the last half second
            const double t = i / sr, tt = std::fmod (t, 1.5);
            const float v = t < 2.5 ? (float) (0.4 * std::exp (-tt * 1.2) * (std::sin (2 * juce::MathConstants<double>::pi * f0 * t) + 0.3 * std::sin (2 * juce::MathConstants<double>::pi * 2 * f0 * t + 0.4))) : 0.0f;
            all.setSample (0, i, v); all.setSample (1, i, v);
        }
        bool nan = false; double peak = 0;
        for (int pos = 0; pos < len; pos += block)
        {
            juce::MidiBuffer midi;
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos)); p.processBlock (b, midi);
        }
        for (int i = 0; i < len; ++i) { const float v = all.getSample (0, i); if (! std::isfinite (v)) nan = true; peak = std::max (peak, (double) std::abs (v)); }
        const int from = (int) (sr * 0.3), n = (int) (sr * 0.8);
        const double h1 = goertzel (all, sr, f0, from, n), h2 = goertzel (all, sr, 2 * f0, from, n), hs = goertzel (all, sr, f0 / 2, from, n);
        double tail = 0; for (int i = len - (int) (sr * 0.3); i < len; ++i) tail = std::max (tail, (double) std::abs (all.getSample (0, i)));
        std::cout << c.name << " peak=" << peak << " f/2=" << hs << " f=" << h1 << " 2f=" << h2 << " silentTail=" << tail << (nan ? " NAN" : "") << "\n";
        if (nan || peak > 1.5 || peak < 0.05) ++fails;
        if (std::string (c.name) == "plain") { base[0] = hs; base[1] = h1; base[2] = h2; }
        if (std::string (c.name) == "octave" && h2 / (h1 + 1e-9) < 1.5 * base[2] / (base[1] + 1e-9)) { std::cout << "  octave up missing\n"; ++fails; }
        if (std::string (c.name) == "sub" && hs < 3 * base[0] + 1e-4) { std::cout << "  sub missing\n"; ++fails; }
        if (std::string (c.name) == "naughty" && tail > 0.02) { std::cout << "  gate didn't close\n"; ++fails; }
        juce::WavAudioFormat wav; auto f = out.getChildFile (juce::String ("krampus_") + c.name + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 16, {}, 0)); if (w) w->writeFromAudioSampleBuffer (all, 0, len);
    }
    if (argc > 2)
    {
        KrampusProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* e = dynamic_cast<KrampusEditor*> (ed.get());
        for (float target : { 0.1f, 1.0f })
        {
            p.outLevel = target; p.apvts.getParameter ("fuzz")->setValueNotifyingHost (target);
            for (int k = 0; k < 60; ++k) e->timerCallback();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            juce::PNGImageFormat png; auto f = out.getChildFile (target > 0.5f ? "krampus_ui_angry.png" : "krampus_ui_calm.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
            std::cout << "anger " << e->anger << "\n";
        }
    }
    return fails;
}
