// BellaVoce - immagine del pannello senza DAW, con una voce sintetica che passa nel plugin.
// Uso: BellaVoceSnapshot <pannello.png> [preset]
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    BellaVoceProcessor proc;
    const double sr = 48000.0; const int block = 512;
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);
    proc.setCurrentProgram (argc > 2 ? std::atoi (argv[2]) : 0);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    double ph = 0;
    for (int i = 0; i < 60; ++i)           // un "LA" cantato a 220 Hz
    {
        for (int k = 0; k < block; ++k)
        {
            ph += 220.0 / sr; if (ph >= 1) ph -= 1;
            const float v = (float) (0.3 * (ph < 0.4 ? 0.5 * (1 - std::cos (juce::MathConstants<double>::pi * ph / 0.4)) : 0) - 0.12);
            buf.setSample (0, k, v); buf.setSample (1, k, v);
        }
        proc.processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "bellavoce.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os);
    return 0;
}
