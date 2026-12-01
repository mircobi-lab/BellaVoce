// MBStudio91 BellaVoce - motore di modellazione della voce, senza JUCE.
// Catena: analisi (livello, intonazione, attacchi) -> trasposizione e formanti -> growl -> respiro
//         -> equalizzazione "spettro" -> tremolo del vibrato -> miscela con il segnale asciutto.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

namespace bellavoce
{
enum Block { Resonance, Spectral, Breath, Growl, Inflection, Vibrato, numBlocks };

struct Settings
{
    float inputDb = 0, outputDb = 0, mix = 1, pitch = 0;          // pitch in semitoni
    std::array<bool, numBlocks> on {};
    std::array<float, numBlocks> amount {};                       // 0..1
    std::array<int, numBlocks> style {};
    bool resMod = false, specMod = false;
    float resModAmt = 0.5f, specModAmt = 0.5f;                     // 0..1
    int lfoShape = 0;                                              // 0 sine, 1 tri, 2 S&H
    float lfoHz = 0.5f;
    bool lfoSync = false; int lfoDiv = 4;
    bool vibSync = false; int vibDiv = 6;
    double bpm = 120;
};

// Nomi degli stili, uguali per motore e pannello
const std::vector<const char*>& styleNames (int block);
const char* blockName (int block);
const std::vector<const char*>& divisionNames();
double divisionBeats (int index);

struct Meters
{
    float inputDb = -100, outputDb = -100;
    float pitchHz = 0;           // 0 = non intonato
    float outPitchSemis = 0;     // trasposizione applicata in questo momento
    float formantSemis = 0;
    std::array<float, numBlocks> activity {};
};

class Engine
{
public:
    Engine();
    ~Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    int latency() const { return latencySamples; }
    void setSettings (const Settings& s) { settings = s; }
    void process (const float* in, float* outL, float* outR, int n);
    Meters meters() const { return meter; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    Settings settings;
    Meters meter;
    int latencySamples = 0;
};
}
