// rackhost: offline VST3 chain renderer used to make the day 22 EP.
// rackhost --in in.wav|--len SECS --out out.wav [--tail SECS]
//          --plugin X.vst3 [--param "Name or id=value text"]... [--midi f.mid] [--state f.bin]
//          --plugin Y.vst3 ...
// --list X.vst3 prints parameters.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <iostream>
using namespace juce;

struct Slot { String path; StringPairArray params; String midi; std::unique_ptr<AudioPluginInstance> inst; MidiMessageSequence seq; };

static std::unique_ptr<AudioPluginInstance> load (AudioPluginFormatManager& fm, const String& path, double sr, int bs)
{
    OwnedArray<PluginDescription> types;
    VST3PluginFormat fmt; fmt.findAllTypesForFile (types, path);
    if (types.isEmpty()) { std::cerr << "no plugin in " << path << "\n"; return {}; }
    String err; auto p = fm.createPluginInstance (*types[0], sr, bs, err);
    if (! p) std::cerr << "load failed: " << err << "\n";
    return p;
}

static AudioProcessorParameter* findParam (AudioPluginInstance& p, const String& key)
{
    for (auto* prm : p.getParameters())
    {
        if (prm->getName (64).equalsIgnoreCase (key)) return prm;
        if (auto* h = dynamic_cast<HostedAudioProcessorParameter*> (prm))
            if (h->getParameterID().equalsIgnoreCase (key)) return prm;
    }
    return nullptr;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; (void) argc;
    AudioPluginFormatManager fm; fm.addDefaultFormats();
    StringArray a; for (int i = 1; i < argc; ++i) a.add (argv[i]);
    const double sr = 44100; const int bs = 256;

    if (a[0] == "--list")
    {
        auto p = load (fm, a[1], sr, bs); if (! p) return 1;
        for (auto* prm : p->getParameters())
        {
            String id; if (auto* h = dynamic_cast<HostedAudioProcessorParameter*> (prm)) id = h->getParameterID();
            std::cout << id << " | " << prm->getName (64) << " | " << prm->getCurrentValueAsText() << " | steps " << prm->getNumSteps() << "\n";
        }
        if (a[2] == "--presets") for (int i = 0; i < p->getNumPrograms(); ++i) std::cout << "program " << i << ": " << p->getProgramName (i) << "\n";
        return 0;
    }

    String in, out; double len = 0, tail = 0; std::vector<Slot> chain;
    for (int i = 0; i < a.size(); ++i)
    {
        auto k = a[i];
        if (k == "--in") in = a[++i];
        else if (k == "--out") out = a[++i];
        else if (k == "--len") len = a[++i].getDoubleValue();
        else if (k == "--tail") tail = a[++i].getDoubleValue();
        else if (k == "--plugin") { chain.emplace_back(); chain.back().path = a[++i]; }
        else if (k == "--param") { auto s = a[++i]; chain.back().params.set (s.upToLastOccurrenceOf ("=", false, false), s.fromLastOccurrenceOf ("=", false, false)); }
        else if (k == "--program") chain.back().params.set ("__program", a[++i]);
        else if (k == "--midi") chain.back().midi = a[++i];
    }

    AudioBuffer<float> src;
    if (in.isNotEmpty())
    {
        AudioFormatManager afm; afm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> r (afm.createReaderFor (File (in)));
        if (! r) { std::cerr << "can't read " << in << "\n"; return 1; }
        src.setSize (2, (int) r->lengthInSamples); r->read (&src, 0, (int) r->lengthInSamples, 0, true, true);
        if (r->numChannels == 1) src.copyFrom (1, 0, src, 0, 0, src.getNumSamples());
    }
    else src.setSize (2, (int) (len * sr)), src.clear();
    const int total = src.getNumSamples() + (int) (tail * sr);
    AudioBuffer<float> buf (2, total); buf.clear();
    for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, src, c, 0, src.getNumSamples());

    for (auto& s : chain)
    {
        s.inst = load (fm, s.path, sr, bs); if (! s.inst) return 1;
        s.inst->setPlayConfigDetails (2, 2, sr, bs);
        if (s.params.containsKey ("__program")) s.inst->setCurrentProgram (s.params["__program"].getIntValue());
        s.inst->prepareToPlay (sr, bs);
        for (auto& key : s.params.getAllKeys())
        {
            if (key == "__program") continue;
            auto* prm = findParam (*s.inst, key);
            if (! prm) { std::cerr << "no param " << key << " in " << s.path << "\n"; return 1; }
            auto v = s.params[key];
            float nv = v.startsWith ("n:") ? v.substring (2).getFloatValue() : prm->getValueForText (v);
            prm->setValueNotifyingHost (nv);
            std::cerr << s.path.fromLastOccurrenceOf ("/", false, false) << " " << key << " -> " << prm->getCurrentValueAsText() << "\n";
        }
        if (s.midi.isNotEmpty())
        {
            FileInputStream fis { File (s.midi) }; MidiFile mf; if (! mf.readFrom (fis)) { std::cerr << "bad midi\n"; return 1; }
            mf.convertTimestampTicksToSeconds();
            for (int t = 0; t < mf.getNumTracks(); ++t) s.seq.addSequence (*mf.getTrack (t), 0);
            s.seq.updateMatchedPairs();
        }
    }

    AudioBuffer<float> block (2, bs); MidiBuffer mb;
    std::vector<int> nextEv (chain.size(), 0);
    for (int pos = 0; pos < total; pos += bs)
    {
        const int n = jmin (bs, total - pos);
        for (size_t ci = 0; ci < chain.size(); ++ci)
        {
            auto& s = chain[ci];
            block.setSize (2, n, false, false, true);
            for (int c = 0; c < 2; ++c) block.copyFrom (c, 0, buf, c, pos, n);
            mb.clear();
            while (nextEv[ci] < s.seq.getNumEvents())
            {
                auto* e = s.seq.getEventPointer (nextEv[ci]);
                const int smp = (int) std::llround (e->message.getTimeStamp() * sr);
                if (smp >= pos + n) break;
                if (! e->message.isMetaEvent()) mb.addEvent (e->message, jmax (0, smp - pos));
                ++nextEv[ci];
            }
            s.inst->processBlock (block, mb);
            for (int c = 0; c < 2; ++c) buf.copyFrom (c, pos, block, c, 0, n);
        }
    }
    for (auto& s : chain) s.inst->releaseResources();

    File f (out); f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), sr, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (buf, 0, total);
    std::cerr << "wrote " << out << " peak " << Decibels::gainToDecibels (buf.getMagnitude (0, total)) << " dB\n";
    return 0;
}
