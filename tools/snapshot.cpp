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
    if (argc > 3)     // prova del lettore dell'app autonoma: carica, suona, esporta
    {
        proc.forceStandalone = true;
        const auto err = proc.loadAudioFile (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]));
        std::printf ("carica %s: %s  campioni %lld\n", argv[3], err.isEmpty() ? "ok" : err.toRawUTF8(), (long long) proc.playLength());
        proc.looping = false; proc.setPlaying (true);
        for (int i = 0; i < 100; ++i) proc.processBlock (buf, midi);
        std::printf ("posizione dopo 100 blocchi %lld, picco uscita %.3f\n", (long long) proc.playPos.load(), buf.getMagnitude (0, 0, block));
        const bool ok = proc.exportProcessed (juce::File::getCurrentWorkingDirectory().getChildFile ("esportato.wav"), nullptr);
        std::printf ("esportazione %s\n", ok ? "ok" : "fallita");
        proc.seek (0.3);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (argc > 3) juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "bellavoce.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os);
    return 0;
}
