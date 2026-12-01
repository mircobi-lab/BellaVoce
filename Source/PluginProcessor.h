// MBStudio91 BellaVoce - modellazione della voce in sei blocchi.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "VoiceEngine.h"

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
    juce::AudioProcessorValueTreeState params;
    juce::String currentName { "INIT" };

private:
    bellavoce::Settings readSettings();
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
