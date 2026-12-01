#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"

class BellaVoceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BellaVoceEditor (BellaVoceProcessor&);
    ~BellaVoceEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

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
    void refreshPresets();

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
    bellavoce::Meters shown;
    std::array<float, bellavoce::numBlocks> lane {};
    float noteHold = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BellaVoceEditor)
};
