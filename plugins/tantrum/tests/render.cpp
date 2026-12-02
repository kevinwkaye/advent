// Offline smoke test: runs a plucked-ish test signal through Tantrum in each mood and writes WAVs.
#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int block = 256; const int len = (int) (sr * 6);
    juce::File outDir (argc > 1 ? argv[1] : ".");
    int failures = 0;
    for (int mood = 0; mood < 4; ++mood)
    {
        TantrumProcessor p;
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
        if (auto* prm = p.apvts.getParameter ("mood")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) mood));
        juce::AudioBuffer<float> all (2, len);
        // quiet notes, then a loud hit every 1.5s
        for (int i = 0; i < len; ++i)
        {
            const double t = i / sr; const double ph = std::fmod (t, 0.5); const bool loud = std::fmod (t, 1.5) < 0.5;
            const float amp = (float) ((loud ? 0.9 : 0.08) * std::exp (-ph * 6.0));
            const float s = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * (1 + std::floor (t * 2)) * t);
            all.setSample (0, i, s); all.setSample (1, i, s);
        }
        juce::MidiBuffer midi; double maxAbs = 0; bool nan = false;
        for (int pos = 0; pos < len; pos += block)
        {
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos));
            p.processBlock (b, midi);
        }
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < len; ++i) { const float v = all.getSample (ch, i); if (! std::isfinite (v)) nan = true; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
        std::cout << "mood " << mood << ": tantrums=" << p.tantrumCount.load() << " peak=" << maxAbs << (nan ? " NAN!" : "") << "\n";
        if (nan || p.tantrumCount.load() < 3 || maxAbs > 2.0) ++failures;
        juce::WavAudioFormat wav;
        auto f = outDir.getChildFile ("tantrum_mood" + juce::String (mood) + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 16, {}, 0));
        if (w) w->writeFromAudioSampleBuffer (all, 0, len);
    }
    // snapshots of the face in each state
    if (argc > 2)
    {
        TantrumProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        for (int st = 0; st < 3; ++st)
        {
            p.uiState = st; p.envelopeLevel = st == 1 ? 0.8f : 0.05f;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            for (int k = 0; k < 20; ++k) dynamic_cast<TantrumEditor*> (ed.get())->timerCallback();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            juce::PNGImageFormat png; auto f = outDir.getChildFile ("tantrum_ui" + juce::String (st) + ".png"); f.deleteFile();
            juce::FileOutputStream os (f); png.writeImageToStream (img, os);
        }
    }
    return failures;
}
