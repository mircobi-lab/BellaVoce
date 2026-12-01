#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace bellavoce
{
const char* blockIds[numBlocks] = { "res", "spec", "br", "gr", "inf", "vib" };
namespace
{
const char* globalIds[14] = { "in", "out", "mix", "pitch", "resmod", "resmodamt", "specmod", "specmodamt",
                              "lfoshape", "lfohz", "lfosync", "lfodiv", "vibsync", "vibdiv" };
juce::StringArray toArray (const std::vector<const char*>& v) { juce::StringArray a; for (auto* s : v) a.add (juce::String::fromUTF8 (s)); return a; }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.f)) + "%"; })
                                              .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.f; });
    auto db = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });
    for (int b = 0; b < numBlocks; ++b)
    {
        const String id = blockIds[b], name = String (blockName (b)).toLowerCase();
        l.add (std::make_unique<AudioParameterBool> (ParameterID { id + "_on", 1 }, name + " on", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "_amt", 1 }, name + " amount", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "_sty", 1 }, name + " style", toArray (styleNames (b)), 0));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "in", 1 }, "Input", NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output", NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.f, 1.f), 1.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch", NormalisableRange<float> (-12.f, 12.f, 0.01f), 0.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 2) + " st"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "resmod", 1 }, "Resonance mod", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "resmodamt", 1 }, "Resonance mod amount", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "specmod", 1 }, "Spectral mod", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "specmodamt", 1 }, "Spectral mod amount", NormalisableRange<float> (0.f, 1.f), 0.5f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfoshape", 1 }, "LFO shape", StringArray { "SINE", "TRI", "S&H" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfohz", 1 }, "LFO rate", NormalisableRange<float> (0.05f, 10.f, 0.f, 0.4f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "lfosync", 1 }, "LFO sync", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfodiv", 1 }, "LFO division", toArray (divisionNames()), 3));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "vibsync", 1 }, "Vibrato sync", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "vibdiv", 1 }, "Vibrato division", toArray (divisionNames()), 6));
    return l;
}

namespace
{
using APVTS = juce::AudioProcessorValueTreeState;
void set (APVTS& s, const juce::String& id, float plain)
{
    if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
}
void clear (APVTS& s)
{
    for (auto* p : s.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) r->setValueNotifyingHost (r->getDefaultValue());
}
void blk (APVTS& s, int b, float amount, int style)
{
    const juce::String id = blockIds[b];
    set (s, id + "_on", 1); set (s, id + "_amt", amount); set (s, id + "_sty", (float) style);
}
}

std::vector<Preset> factoryPresets()
{
    std::vector<Preset> v;
    auto add = [&] (const char* name, std::function<void (APVTS&)> f) { v.push_back ({ name, [f] (APVTS& s) { clear (s); f (s); } }); };
    add ("INIT", [] (APVTS&) {});
    add ("VOCE CALDA",      [] (APVTS& s) { blk (s, Spectral, .6f, 0); blk (s, Vibrato, .3f, 2); blk (s, Breath, .15f, 1); });
    add ("PRIMO PIANO",     [] (APVTS& s) { blk (s, Spectral, .7f, 6); blk (s, Breath, .2f, 2); blk (s, Resonance, .3f, 0); });
    add ("RADIO 1950",      [] (APVTS& s) { blk (s, Spectral, .9f, 4); blk (s, Inflection, .4f, 0); set (s, "out", 3); });
    add ("SUSSURRO",        [] (APVTS& s) { blk (s, Breath, .8f, 0); blk (s, Spectral, .5f, 2); set (s, "out", 4); });
    add ("ROCK GRINTOSO",   [] (APVTS& s) { blk (s, Growl, .6f, 0); blk (s, Spectral, .6f, 1); blk (s, Inflection, .5f, 0); });
    add ("METAL RUGGITO",   [] (APVTS& s) { blk (s, Growl, .8f, 1); blk (s, Resonance, .5f, 0); blk (s, Spectral, .5f, 1); });
    add ("SOUL SCOOP",      [] (APVTS& s) { blk (s, Inflection, .7f, 1); blk (s, Vibrato, .5f, 3); blk (s, Growl, .25f, 2); });
    add ("TENORE LIRICO",   [] (APVTS& s) { blk (s, Vibrato, .6f, 1); blk (s, Resonance, .3f, 1); blk (s, Spectral, .6f, 7); });
    add ("COUNTRY ROAD",    [] (APVTS& s) { blk (s, Inflection, .6f, 4); blk (s, Spectral, .4f, 3); blk (s, Vibrato, .3f, 2); });
    add ("DA LUI A LEI",    [] (APVTS& s) { blk (s, Resonance, 1.f, 6); set (s, "pitch", 4); });
    add ("DA LEI A LUI",    [] (APVTS& s) { blk (s, Resonance, 1.f, 5); set (s, "pitch", -4); });
    add ("GIGANTE",         [] (APVTS& s) { blk (s, Resonance, 1.f, 3); set (s, "pitch", -5); blk (s, Growl, .3f, 2); });
    add ("FOLLETTO",        [] (APVTS& s) { blk (s, Resonance, .9f, 4); set (s, "pitch", 7); });
    add ("OTTAVA SOTTO",    [] (APVTS& s) { blk (s, Inflection, 1.f, 5); set (s, "mix", .5f); });
    add ("VOCE IN MOVIMENTO", [] (APVTS& s) { blk (s, Resonance, .2f, 2); blk (s, Spectral, .7f, 3); set (s, "resmod", 1); set (s, "specmod", 1);
                                              set (s, "lfosync", 1); set (s, "lfodiv", 1); set (s, "lfoshape", 1); set (s, "specmodamt", .8f); });
    add ("FRY LO-FI",       [] (APVTS& s) { blk (s, Growl, .5f, 3); blk (s, Spectral, .5f, 5); });
    add ("TREMOLO D'EPOCA", [] (APVTS& s) { blk (s, Vibrato, .7f, 5); set (s, "vibsync", 1); set (s, "vibdiv", 5); blk (s, Spectral, .4f, 4); });
    return v;
}

juce::File presetFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MBStudio91").getChildFile ("BellaVoce");
    f.createDirectory();
    return f;
}
}

using namespace bellavoce;

BellaVoceProcessor::BellaVoceProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "BellaVoce", createLayout())
{
    for (int b = 0; b < numBlocks; ++b)
    {
        const juce::String id = blockIds[b];
        blk[(size_t) b] = { params.getRawParameterValue (id + "_on"), params.getRawParameterValue (id + "_amt"), params.getRawParameterValue (id + "_sty") };
    }
    for (int k = 0; k < 14; ++k) g[k] = params.getRawParameterValue (globalIds[k]);
    presets = factoryPresets();
}

bool BellaVoceProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()) && out == juce::AudioChannelSet::stereo();
}

void BellaVoceProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.latency());
    inWave.prepare (sampleRate); outWave.prepare (sampleRate);
    loudness.prepare (sampleRate);
    if (std::atomic_load (&player) != nullptr && std::abs (playerSr - sampleRate) > 0.5) { playing = false; needsReload = true; }
    mono.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.f);
    right = mono;
}

Settings BellaVoceProcessor::readSettings()
{
    Settings s;
    for (int b = 0; b < numBlocks; ++b)
    {
        s.on[(size_t) b] = blk[(size_t) b].on->load() > 0.5f;
        s.amount[(size_t) b] = blk[(size_t) b].amt->load();
        s.style[(size_t) b] = juce::roundToInt (blk[(size_t) b].sty->load());
    }
    s.inputDb = g[0]->load(); s.outputDb = g[1]->load(); s.mix = g[2]->load(); s.pitch = g[3]->load();
    s.resMod = g[4]->load() > 0.5f; s.resModAmt = g[5]->load(); s.specMod = g[6]->load() > 0.5f; s.specModAmt = g[7]->load();
    s.lfoShape = juce::roundToInt (g[8]->load()); s.lfoHz = g[9]->load(); s.lfoSync = g[10]->load() > 0.5f; s.lfoDiv = juce::roundToInt (g[11]->load());
    s.vibSync = g[12]->load() > 0.5f; s.vibDiv = juce::roundToInt (g[13]->load());
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) s.bpm = *bpm;
    lastBpm = s.bpm;
    return s;
}

void BellaVoceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels();
    if ((int) mono.size() < n) { mono.resize ((size_t) n); right.resize ((size_t) n); }
    auto file = std::atomic_load (&player);
    if (file != nullptr && playing.load())
    {
        // il file prende il posto dell'ingresso
        const juce::int64 len = file->getNumSamples();
        juce::int64 pos = playPos.load();
        const int fch = file->getNumChannels();
        for (int i = 0; i < n; ++i)
        {
            if (pos >= len)
            {
                if (looping.load()) pos = 0;
                else { playing = false; std::fill (mono.begin() + i, mono.begin() + n, 0.f); break; }
            }
            float x = 0;
            for (int c = 0; c < fch; ++c) x += file->getSample (c, (int) pos);
            mono[(size_t) i] = x / (float) fch;
            ++pos;
        }
        playPos = pos;
    }
    else if (isStandalone() && file != nullptr)
        std::fill (mono.begin(), mono.begin() + n, 0.f);      // file caricato ma fermo: silenzio, niente microfono
    else
        for (int i = 0; i < n; ++i)
        {
            float x = 0;
            for (int c = 0; c < inCh; ++c) x += buffer.getReadPointer (c)[i];
            mono[(size_t) i] = inCh > 1 ? x * 0.5f : x;
        }
    {
        float pk = inPeak.load();
        for (int i = 0; i < n; ++i) { inWave.push (mono[(size_t) i]); pk = std::max (pk, std::abs (mono[(size_t) i])); }
        inPeak = pk;
    }
    engine.setSettings (readSettings());
    engine.process (mono.data(), buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    {
        const float* L = buffer.getReadPointer (0); const float* R = buffer.getReadPointer (1);
        float pk = outPeak.load();
        for (int i = 0; i < n; ++i) { outWave.push (L[i]); pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i]))); }
        outPeak = pk;
        if (loudness.resetRequested.exchange (false)) loudness.reset();
        loudness.process (L, R, n);
    }
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    const juce::SpinLock::ScopedTryLockType lock (meterLock);
    if (lock.isLocked()) lastMeters = engine.meters();
}

Meters BellaVoceProcessor::meters() const
{
    const juce::SpinLock::ScopedLockType lock (meterLock);
    return lastMeters;
}

void BellaVoceProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    current = index;
    presets[(size_t) index].apply (params);
    currentName = presets[(size_t) index].name;
}

const juce::String BellaVoceProcessor::getProgramName (int index)
{
    return index >= 0 && index < (int) presets.size() ? presets[(size_t) index].name : juce::String();
}

void BellaVoceProcessor::replaceAll (const juce::ValueTree& t)
{
    params.replaceState (t.createCopy());
    // replaceState salta i parametri gia' uguali dopo l'arrotondamento (ON/OFF, stili): li riallinea uno per uno
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (auto* v = params.getRawParameterValue (rp->paramID))
                rp->setValueNotifyingHost (rp->convertTo0to1 (v->load()));
}

void BellaVoceProcessor::storeSlot (int slot) { slots[(size_t) slot] = params.copyState(); }

void BellaVoceProcessor::recallSlot (int slot)
{
    storeSlot (activeSlot);                  // quello che si stava ascoltando resta nel suo posto
    activeSlot = slot;
    if (slots[(size_t) slot].isValid()) replaceAll (slots[(size_t) slot]);
}

bool BellaVoceProcessor::savePreset (const juce::File& f)
{
    auto xml = params.copyState().createXml();
    if (xml == nullptr) return false;
    xml->setAttribute ("name", f.getFileNameWithoutExtension());
    currentName = f.getFileNameWithoutExtension().toUpperCase();
    return xml->writeTo (f);
}

bool BellaVoceProcessor::loadPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return false;
    replaceAll (juce::ValueTree::fromXml (*xml));
    currentName = f.getFileNameWithoutExtension().toUpperCase();
    return true;
}

void BellaVoceProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("BELLAVOCE");
    xml.addChildElement (params.copyState().createXml().release());
    xml.setAttribute ("program", current);
    xml.setAttribute ("name", currentName);
    copyXmlToBinary (xml, dest);
}

void BellaVoceProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("BELLAVOCE")) return;
    current = juce::jlimit (0, (int) presets.size() - 1, xml->getIntAttribute ("program", 0));
    currentName = xml->getStringAttribute ("name", "INIT");
    if (auto* p = xml->getChildByName (params.state.getType())) replaceAll (juce::ValueTree::fromXml (*p));
}

juce::String BellaVoceProcessor::loadAudioFile (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();                      // WAV, AIFF, FLAC, Ogg, MP3
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) return "FORMATO NON LETTO";
    if (r->lengthInSamples > (juce::int64) r->sampleRate * 60 * 20) return "FILE TROPPO LUNGO (MAX 20 MIN)";
    const int ch = (int) juce::jlimit (1u, 2u, r->numChannels);
    juce::AudioBuffer<float> src (ch, (int) r->lengthInSamples);
    r->read (&src, 0, (int) r->lengthInSamples, 0, true, ch > 1);
    const double target = getSampleRate() > 0 ? getSampleRate() : 48000.0;
    auto out = std::make_shared<juce::AudioBuffer<float>>();
    if (std::abs (r->sampleRate - target) < 0.5) *out = std::move (src);
    else
    {
        // porta il file alla frequenza di lavoro
        const double ratio = r->sampleRate / target;
        const int outLen = (int) std::floor ((double) src.getNumSamples() / ratio);
        out->setSize (ch, outLen);
        for (int c = 0; c < ch; ++c)
        {
            juce::LagrangeInterpolator li;
            li.process (ratio, src.getReadPointer (c), out->getWritePointer (c), outLen);
        }
    }
    playing = false;
    playPos = 0;
    retired = std::atomic_load (&player);
    std::atomic_store (&player, std::shared_ptr<juce::AudioBuffer<float>> (out));
    playerSr = target;
    playerName = f.getFileName();
    playerFile = f;
    return {};
}

bool BellaVoceProcessor::exportProcessed (const juce::File& dest, std::function<void (float)> progress)
{
    auto file = std::atomic_load (&player);
    if (file == nullptr) return false;
    // un motore a parte, con le stesse impostazioni: l'ascolto non si ferma
    bellavoce::Engine e;
    const int block = 512;
    e.prepare (playerSr, block);
    auto st = readSettings();
    st.bpm = lastBpm;
    e.setSettings (st);
    const int lat = e.latency();
    const juce::int64 total = file->getNumSamples() + lat;
    juce::AudioBuffer<float> outBuf (2, (int) file->getNumSamples());
    std::vector<float> in ((size_t) block), l ((size_t) block), r ((size_t) block);
    const int fch = file->getNumChannels();
    for (juce::int64 pos = 0; pos < total; pos += block)
    {
        const int n = (int) std::min<juce::int64> (block, total - pos);
        for (int i = 0; i < n; ++i)
        {
            const juce::int64 p = pos + i;
            float x = 0;
            if (p < file->getNumSamples()) for (int c = 0; c < fch; ++c) x += file->getSample (c, (int) p);
            in[(size_t) i] = x / (float) fch;
        }
        e.process (in.data(), l.data(), r.data(), n);
        for (int i = 0; i < n; ++i)
        {
            const juce::int64 o = pos + i - lat;          // toglie la latenza: l'uscita resta allineata al file
            if (o >= 0 && o < outBuf.getNumSamples()) { outBuf.setSample (0, (int) o, l[(size_t) i]); outBuf.setSample (1, (int) o, r[(size_t) i]); }
        }
        if (progress && (pos / block) % 200 == 0) progress ((float) pos / (float) total);
    }
    dest.deleteFile();
    std::unique_ptr<juce::FileOutputStream> os (dest.createOutputStream());
    if (os == nullptr) return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), playerSr, 2, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();
    const bool ok = w->writeFromAudioSampleBuffer (outBuf, 0, outBuf.getNumSamples());
    if (progress) progress (1.f);
    return ok;
}

juce::AudioProcessorEditor* BellaVoceProcessor::createEditor() { return new BellaVoceEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BellaVoceProcessor(); }
