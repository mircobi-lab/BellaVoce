// MBStudio91 BellaVoce - modellazione della voce in sei blocchi.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "VoiceEngine.h"
#include "Meters.h"

namespace bellavoce
{
extern const char* blockIds[numBlocks];
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

struct Preset { juce::String name; std::function<void (juce::AudioProcessorValueTreeState&)> apply; };
std::vector<Preset> factoryPresets();
juce::File presetFolder();
}

class BellaVoceProcessor : public juce::AudioProcessor
{
public:
    BellaVoceProcessor();
    ~BellaVoceProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BellaVoce"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // confronto A/B: due istantanee dei parametri
    void storeSlot (int slot);
    void recallSlot (int slot);
    bool slotFilled (int slot) const { return slots[(size_t) slot].isValid(); }
    int activeSlot = 0;

    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    bellavoce::Meters meters() const;
    // misure per il pannello
    bellavoce::WaveHistory inWave, outWave;
    bellavoce::Loudness loudness;
    std::atomic<float> inPeak { 0 }, outPeak { 0 };       // massimo dall'ultima lettura del pannello

    // lettore di file (solo nell'app autonoma): il file entra nell'effetto al posto del microfono
    bool isStandalone() const { return wrapperType == wrapperType_Standalone || forceStandalone; }
    bool forceStandalone = false;                         // solo per le prove senza app
    juce::String loadAudioFile (const juce::File&);          // vuota se tutto bene; da chiamare fuori dal thread audio
    void setPlaying (bool p) { if (p && playPos.load() >= playLength()) playPos = 0; playing = p; }
    void stopPlayer() { playing = false; playPos = 0; }
    void seek (double fraction) { playPos = (juce::int64) (juce::jlimit (0.0, 1.0, fraction) * (double) playLength()); }
    juce::int64 playLength() const { auto b = std::atomic_load (&player); return b ? b->getNumSamples() : 0; }
    double playerRate() const { return playerSr; }
    bool exportProcessed (const juce::File&, std::function<void (float)> progress);
    std::atomic<bool> playing { false }, looping { true };
    std::atomic<juce::int64> playPos { 0 };
    juce::String playerName;
    juce::File playerFile;
    std::atomic<bool> needsReload { false };       // la frequenza della scheda audio e' cambiata dopo il caricamento
    std::shared_ptr<juce::AudioBuffer<float>> playerBuffer() const { return std::atomic_load (&player); }
    juce::AudioProcessorValueTreeState params;
    juce::String currentName { "INIT" };

private:
    bellavoce::Settings readSettings();
    std::shared_ptr<juce::AudioBuffer<float>> player, retired;   // retired: la copia vecchia muore fuori dal thread audio
    double playerSr = 48000;
    double lastBpm = 120;
    void replaceAll (const juce::ValueTree&);

    bellavoce::Engine engine;
    std::vector<float> mono, right;
    std::vector<bellavoce::Preset> presets;
    int current = 0;
    std::array<juce::ValueTree, 2> slots;
    mutable juce::SpinLock meterLock;
    bellavoce::Meters lastMeters;
    struct Ptrs { std::atomic<float>* on, * amt, * sty; };
    std::array<Ptrs, bellavoce::numBlocks> blk {};
    std::atomic<float>* g[14] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BellaVoceProcessor)
};
