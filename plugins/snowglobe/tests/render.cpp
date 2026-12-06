// Offline smoke test: shimmer 0 / 1, then freeze; checks for NaNs, runaway feedback, and that the tail exists.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000; const int block = 512, len = (int) (sr * 10);
    juce::File out (argc > 1 ? argv[1] : ".");
    int fails = 0;
    for (int cfg = 0; cfg < 4; ++cfg)
    {
        SnowglobeProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        p.apvts.getParameter ("mix")->setValueNotifyingHost (1.0f);
        if (cfg < 3) { p.apvts.getParameter ("shimmer")->setValueNotifyingHost (cfg == 0 ? 0.0f : 1.0f); p.apvts.getParameter ("size")->setValueNotifyingHost (1.0f); }
        juce::AudioBuffer<float> all (2, len); all.clear();
        for (int i = 0; i < (int) (sr * 1.5); ++i) { const double t = i / sr; const float v = (float) (0.6 * std::exp (-std::fmod (t, 0.5) * 5) * std::sin (2 * juce::MathConstants<double>::pi * 220 * (1 + std::floor (t * 2) * 0.25) * t)); all.setSample (0, i, v); all.setSample (1, i, v); }
        juce::MidiBuffer midi; double peak = 0, tailRms = 0; bool nan = false;
        for (int pos = 0; pos < len; pos += block)
        {
            if (cfg == 2 && pos >= (int) (sr * 2) && pos < (int) (sr * 2) + block) p.apvts.getParameter ("freeze")->setValueNotifyingHost (1.0f);
            juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos)); p.processBlock (b, midi);
        }
        for (int i = 0; i < len; ++i) { float v = all.getSample (0, i); if (! std::isfinite (v)) nan = true; peak = std::max (peak, (double) std::abs (v)); if (i > len - (int) sr) tailRms += v * v; }
        tailRms = std::sqrt (tailRms / sr);
        std::cout << "cfg " << cfg << " peak=" << peak << " tailRms(9-10s)=" << tailRms << (nan ? " NAN" : "") << "\n";
        if (nan || peak > 1.5) ++fails;
        if (cfg == 3 && tailRms > 0.01) { std::cout << "default tail never decays\n"; ++fails; }
        if (cfg == 2 && tailRms < 0.01) { std::cout << "freeze did not hold\n"; ++fails; }
        juce::WavAudioFormat wav; auto f = out.getChildFile ("snowglobe_" + juce::String (cfg) + ".wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 16, {}, 0)); if (w) w->writeFromAudioSampleBuffer (all, 0, len);
    }
    if (argc > 2)
    {
        SnowglobeProcessor p; p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* e = dynamic_cast<SnowglobeEditor*> (ed.get()); for (int k = 0; k < 60; ++k) e->timerCallback();
        e->doShake (1.0f); for (int k = 0; k < 6; ++k) e->timerCallback();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png; auto f = out.getChildFile ("snowglobe_ui.png"); f.deleteFile(); juce::FileOutputStream os (f); png.writeImageToStream (img, os);
    }
    return fails;
}
