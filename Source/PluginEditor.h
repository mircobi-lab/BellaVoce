#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

class BellaVoceEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit BellaVoceEditor (BellaVoceProcessor&);
    ~BellaVoceEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::String label;
        std::unique_ptr<APVTS::SliderAttachment> a;
    };
    struct Module
    {
        juce::Rectangle<int> area;
        juce::TextButton on { "ON" };
        juce::ComboBox style;
        Knob amount;
        std::unique_ptr<APVTS::ButtonAttachment> onA;
        std::unique_ptr<APVTS::ComboBoxAttachment> styleA;
        // solo risonanza e spettro: modulazione; solo vibrato: sync
        std::unique_ptr<juce::TextButton> extraButton;
        std::unique_ptr<APVTS::ButtonAttachment> extraA;
        std::unique_ptr<Knob> modKnob;
        std::unique_ptr<juce::ComboBox> div;
        std::unique_ptr<APVTS::ComboBoxAttachment> divA;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const juce::String& id, const juce::String& label);
    void paintKnobLabel (juce::Graphics&, const Knob&);
    void paintMonitor (juce::Graphics&, juce::Rectangle<float>);
    void paintLedMeter (juce::Graphics&, juce::Rectangle<float>, float db, float holdDb, const juce::String& label);
    void paintLufs (juce::Graphics&, juce::Rectangle<float>);
    void paintWaves (juce::Graphics&, juce::Rectangle<float>);
    void refreshPresets();
    void openAudio (const juce::File&);
    void buildOverview();
    void paintPlayer (juce::Graphics&);

    BellaVoceProcessor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, loadButton { "CARICA" }, saveButton { "SALVA" }, aButton { "A" }, bButton { "B" };
    std::array<Module, bellavoce::numBlocks> modules;
    juce::ComboBox lfoShape, lfoDiv;
    std::unique_ptr<APVTS::ComboBoxAttachment> lfoShapeA, lfoDivA;
    juce::TextButton lfoSync { "SYNC" };
    std::unique_ptr<APVTS::ButtonAttachment> lfoSyncA;
    Knob lfoRate, inKnob, pitchKnob, mixKnob, outKnob;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> header, monitorArea, modArea, globalArea;
    // lettore dell'app autonoma
    juce::TextButton openButton { "APRI FILE" }, playButton { "PLAY" }, stopButton { "STOP" }, loopButton { "LOOP" }, exportButton { "ESPORTA WAV" };
    juce::Rectangle<int> playerArea, waveArea;
    std::vector<float> overview;
    juce::String playerMessage;
    std::atomic<float> busy { -1.f };        // avanzamento di caricamento o esportazione, -1 = fermo
    bellavoce::Meters shown;
    std::array<float, bellavoce::numBlocks> lane {};
    float noteHold = 0;
    float inDb = -100, outDb = -100, inHold = -100, outHold = -100; int inHoldT = 0, outHoldT = 0;
    float lufsI = -100;
    juce::TextButton lufsReset { "RESET" };
    juce::Rectangle<int> meterArea, waveArea2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BellaVoceEditor)
};
