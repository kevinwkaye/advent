// Offline smoke test: chorus, vibrato, aged tape, a tangle (tape stop + catch-up), and the EXP pedal over MIDI.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

static double rms (const juce::AudioBuffer<float>& b, double sr, double t0, double t1)
{
    double s = 0; int n = 0;
    for (int i = (int) (t0 * sr); i < (int) (t1 * sr); ++i, ++n) s += b.getSample (0, i) * b.getSample (0, i);
    return std::sqrt (s / juce::jmax (1, n));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000; const int block = 256, len = (int) (sr * 8);
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    const char* names[] = { "chorus", "vibrato", "aged", "tangle", "exp" };
    for (int cfg = 0; cfg < 5; ++cfg)
    {
        TinselProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        auto set = [&] (const char* id, float v) { p.apvts.getParameter (id)->setValueNotifyingHost (v); };
        if (cfg == 1) { set ("mode", 1.0f); set ("depth", 1.0f); }
        if (cfg == 3) set ("mode", 1.0f); // vibrato: no dry path, so the stop is audible in the numbers
        if (cfg == 2) { set ("age", 1.0f); set ("wow", 1.0f); set ("flutter", 1.0f); }
        juce::AudioBuffer<float> in (2, len), all (2, len);
        for (int i = 0; i < len; ++i)
        {   // plucked chord, re-struck every second
            const double t = i / sr, tt = std::fmod (t, 1.0); double v = 0;
            for (double f : { 196.0, 246.94, 293.66, 392.0 }) v += std::sin (2 * juce::MathConstants<double>::pi * f * t) * std::exp (-tt * 2.5);
            in.setSample (0, i, (float) (v * 0.18)); in.setSample (1, i, (float) (v * 0.18));
        }
        all.makeCopyOf (in);
        bool nan = false; double peak = 0;
        for (int pos = 0; pos < len; pos += block)
        {
            juce::MidiBuffer midi;
            if (cfg == 3 && pos == (int) (sr * 2) / block * block) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            if (cfg == 3 && pos == (int) (sr * 3) / block * block) midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            if (cfg == 4) midi.addEvent (juce::MidiMessage::controllerEvent (1, 11, (int) (127.0 * pos / len)), 0);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos)); p.processBlock (b, midi);
        }
        for (int i = 0; i < len; ++i) { const float v = all.getSample (0, i); if (! std::isfinite (v)) nan = true; peak = std::max (peak, (double) std::abs (v)); }
        double diff = 0; for (int i = (int) sr; i < len; ++i) diff += std::abs (all.getSample (0, i) - in.getSample (0, i));
        diff /= (len - sr);
        std::cout << names[cfg] << " peak=" << peak << " meanDiffFromDry=" << diff << (nan ? " NAN" : "");
        if (nan || peak > 1.2) ++fails;
        if (diff < 0.005) { std::cout << " (no audible effect!)"; ++fails; }
        if (cfg == 3)
        {
            const double stopped = rms (all, sr, 2.7, 3.0), before = rms (all, sr, 1.7, 2.0), after = rms (all, sr, 5.7, 6.0);
            std::cout << " before=" << before << " stopped=" << stopped << " after=" << after;
            if (stopped > before * 0.2) { std::cout << " (tape did not stop)"; ++fails; }
            if (after < before * 0.5) { std::cout << " (did not recover)"; ++fails; }
            if (p.tapeSpeed.load() < 0.99f || p.tapeSpeed.load() > 1.01f) { std::cout << " (speed stuck at " << p.tapeSpeed.load() << ")"; ++fails; }
        }
        if (cfg == 4) std::cout << " exp=" << p.apvts.getRawParameterValue ("exp")->load();
        std::cout << "\n";
        juce::WavAudioFormat wav; auto f = out.getChildFile (juce::String ("tinsel_") + names[cfg] + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 16, {}, 0)); if (w) w->writeFromAudioSampleBuffer (all, 0, len);
    }
    if (argc > 2)
    {
        TinselProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* e = dynamic_cast<TinselEditor*> (ed.get()); for (int k = 0; k < 30; ++k) e->timerCallback();
        p.tapeSpeed = 0.4f; e->timerCallback();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png; auto f = out.getChildFile ("tinsel_ui.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
    }
    return fails;
}
