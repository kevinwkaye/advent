// Offline test for the Yuletide Rig: every preset, the footswitch routing, the secret, and UI snapshots.
#include "../Source/RigProcessor.h"
#include "../Source/RigEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

static void pluckSignal (juce::AudioBuffer<float>& b, double sr)
{
    const double notes[] { 110.0, 146.8, 196.0, 246.9, 329.6, 220.0, 164.8, 130.8 };
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr; const int k = (int) (t / 0.5); const double ph = t - k * 0.5;
        const double f = notes[k % 8];
        const float s = (float) ((k % 4 == 3 ? 0.8 : 0.3) * std::exp (-ph * 5) * (std::sin (juce::MathConstants<double>::twoPi * f * t) + 0.3 * std::sin (juce::MathConstants<double>::twoPi * 2 * f * t)));
        b.setSample (0, i, s); b.setSample (1, i, s);
    }
}

static void snap (juce::AudioProcessorEditor& ed, const juce::File& f)
{
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
    juce::PNGImageFormat png; f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 4 && juce::String (argv[1]) == "--clip")
    {
        // --clip in.wav program out.wav : render a demo through a preset (secret unlocked)
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (argv[2])));
        if (! r) return 2;
        const double csr = r->sampleRate; const int blk = 256; const int tail = (int) (csr * 4);
        juce::AudioBuffer<float> all (2, (int) r->lengthInSamples + tail); all.clear();
        r->read (&all, 0, (int) r->lengthInSamples, 0, true, true);
        YuletideRigProcessor p; p.setPlayConfigDetails (2, 2, csr, blk); p.prepareToPlay (csr, blk);
        p.tryUnlock (YuletideRigProcessor::phrase); p.setCurrentProgram (juce::String (argv[3]).getIntValue());
        for (int pos = 0; pos < all.getNumSamples(); pos += blk)
        {
            const int n = std::min (blk, all.getNumSamples() - pos);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, n); juce::MidiBuffer m; p.processBlock (b, m);
        }
        juce::WavAudioFormat wav; juce::File f (argv[4]); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), csr, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
        std::cout << "clip " << p.getProgramName (p.getCurrentProgram()) << " peak " << all.getMagnitude (0, all.getNumSamples()) << "\n";
        return 0;
    }
    const double sr = 48000.0; const int block = 256; const int len = (int) (sr * 6);
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    juce::AudioBuffer<float> src (2, len); pluckSignal (src, sr);

    for (int prog = 0; prog < 9; ++prog)
    {
        YuletideRigProcessor p;
        p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        if (prog == 8) { if (p.tryUnlock ("nope")) { std::cout << "unlocked by the wrong words!\n"; ++fails; }
                         p.setCurrentProgram (8); if (p.getCurrentProgram() == 8) { std::cout << "secret preset loaded while locked\n"; ++fails; }
                         if (! p.tryUnlock ("The best tone was inside you, all along!")) { std::cout << "phrase didn't unlock\n"; ++fails; } }
        p.setCurrentProgram (prog);
        juce::AudioBuffer<float> all (src);
        double peak = 0; bool nan = false;
        for (int pos = 0; pos < len; pos += block)
        {
            const int n = std::min (block, len - pos);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, n);
            juce::MidiBuffer midi;
            // expression sweeps up during the middle
            if (pos % (block * 16) == 0) midi.addEvent (juce::MidiMessage::controllerEvent (1, 11, (int) (127.0 * pos / len)), 0);
            p.processBlock (b, midi);
        }
        for (int i = 0; i < len; ++i) { const float v = all.getSample (0, i); if (! std::isfinite (v)) nan = true; peak = std::max (peak, (double) std::abs (v)); }
        double diff = 0; for (int i = 0; i < len; ++i) diff += std::abs (all.getSample (0, i) - src.getSample (0, i));
        std::cout << prog << " " << p.getProgramName (prog) << " peak=" << peak << " diff=" << diff / len << (nan ? " NAN" : "") << "\n";
        if (nan || peak > 4.0 || peak < 0.02 || diff / len < 1e-4) ++fails;
        juce::WavAudioFormat wav; auto f = out.getChildFile ("rig_" + juce::String (prog) + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 16, {}, 0)); if (w) w->writeFromAudioSampleBuffer (all, 0, len);
    }

    // footswitch → looper: tap at 0.5 s (record), tap at 2.5 s (play); input stops at 2.5 s; loop should keep sounding
    {
        YuletideRigProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        for (auto id : { "tantrum_on", "krampus_on", "tinsel_on", "rewind_on", "snowglobe_on" }) p.apvts.getParameter (id)->setValueNotifyingHost (0.0f);
        juce::AudioBuffer<float> all (src);
        for (int i = (int) (2.5 * sr); i < len; ++i) { all.setSample (0, i, 0); all.setSample (1, i, 0); }
        for (int pos = 0; pos < len; pos += block)
        {
            const int n = std::min (block, len - pos);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, n);
            juce::MidiBuffer midi;
            for (double t : { 0.5, 2.5 })
            {
                const int at = (int) (t * sr) + 7;
                if (at >= pos && at < pos + n) { midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), at - pos); }
                if (at + 2000 >= pos && at + 2000 < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, 60), at + 2000 - pos);
            }
            p.processBlock (b, midi);
        }
        double late = 0; for (int i = (int) (3.5 * sr); i < (int) (4.5 * sr); ++i) late = std::max (late, (double) std::abs (all.getSample (0, i)));
        std::cout << "looper state=" << p.stocking.state.load() << " late=" << late << "\n";
        if (p.stocking.state.load() != StockingProcessor::Playing || late < 0.05) { std::cout << "  footswitch didn't reach the looper\n"; ++fails; }
    }

    if (argc > 2)
    {
        YuletideRigProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        p.setCurrentProgram (0);
        juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m;
        for (int k = 0; k < 40; ++k) { for (int i = 0; i < block; ++i) { b.setSample (0, i, 0.3f * std::sin (i * 0.05f)); b.setSample (1, i, 0.3f * std::sin (i * 0.05f)); } p.processBlock (b, m); }
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            snap (*ed, out.getChildFile ("yuletide_ui.png"));
        }
        p.tryUnlock ("THE BEST TONE WAS INSIDE YOU ALL ALONG"); p.setCurrentProgram (8);
        for (int k = 0; k < 10; ++k) p.processBlock (b, m);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        snap (*ed, out.getChildFile ("yuletide_ui_unlocked.png"));
        juce::MemoryBlock st; p.getStateInformation (st);
        YuletideRigProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        if (! q.isUnlocked() || q.getCurrentProgram() != 8) { std::cout << "unlock not saved in state\n"; ++fails; }
    }
    std::cout << (fails ? "FAILED " : "all good ") << fails << "\n";
    return fails;
}
