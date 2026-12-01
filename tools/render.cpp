// BellaVoce - prova del motore senza JUCE.
// Crea una voce cantata sintetica (impulsi glottali e formanti), la passa in ogni blocco e scrive i WAV.
// Uso: bellavoce_render <cartella di uscita> [file.wav mono 16 bit da usare al posto della voce sintetica]
#include "VoiceEngine.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace bellavoce;
static const int SR = 48000;

static void writeWav (const std::string& path, const std::vector<float>& s)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + (uint32_t) s.size() * 2); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 (SR); u32 (SR * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 ((uint32_t) s.size() * 2);
    for (float x : s) u16 ((uint16_t) (int16_t) std::lround (std::fmax (-1.f, std::fmin (1.f, x)) * 32767.f));
    std::fclose (f);
}
static std::vector<float> readWav (const char* path)
{
    std::vector<float> out; FILE* f = std::fopen (path, "rb"); if (! f) return out;
    std::vector<unsigned char> d; unsigned char b[65536]; size_t n;
    while ((n = std::fread (b, 1, sizeof b, f)) > 0) d.insert (d.end(), b, b + n);
    std::fclose (f);
    for (size_t i = 12; i + 8 < d.size();)
    {
        uint32_t len; std::memcpy (&len, &d[i + 4], 4);
        if (! std::memcmp (&d[i], "data", 4)) { for (size_t k = i + 8; k + 1 < i + 8 + len && k + 1 < d.size(); k += 2) { int16_t v; std::memcpy (&v, &d[k], 2); out.push_back (v / 32768.f); } break; }
        i += 8 + len + (len & 1);
    }
    return out;
}

// voce sintetica: note con legato, pause, un salto d'ottava, vocali diverse
static std::vector<float> synthVoice()
{
    struct Note { float midi, dur, vowel; bool gapAfter; };
    const Note notes[] = { { 57, .7f, 0, false }, { 60, .6f, 1, true }, { 64, .8f, 2, false }, { 62, .5f, 0, true }, { 69, 1.2f, 1, false }, { 57, .9f, 2, true } };
    const float F[3][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 570, 840, 2410 } };   // a, e, o
    std::vector<float> out; std::mt19937 rng (1); std::normal_distribution<float> g (0, 1);
    float phase = 0, hz = 220; float st[3][2] = {};
    out.resize (SR / 4, 0.f);
    for (auto& n : notes)
    {
        const int len = (int) (n.dur * SR);
        const float target = 440.f * std::pow (2.f, (n.midi - 69) / 12.f);
        for (int i = 0; i < len; ++i)
        {
            hz += (target - hz) * 0.004f;
            phase += hz / SR; if (phase >= 1) phase -= 1;
            // impulso glottale tipo Rosenberg
            float gl = phase < 0.4f ? 0.5f * (1 - std::cos (3.14159f * phase / 0.4f)) : (phase < 0.56f ? std::cos (3.14159f * (phase - 0.4f) / 0.32f) : 0.f);
            gl = gl - 0.35f + 0.02f * g (rng);
            const float envA = std::min (1.f, i / (0.04f * SR)) * std::min (1.f, (len - i) / (0.06f * SR));
            float y = 0;
            for (int k = 0; k < 3; ++k)
            {
                const float f = F[(int) n.vowel][k], bw = 80.f + 40.f * k, r = std::exp (-3.14159f * bw / SR), w = 2 * 3.14159f * f / SR;
                const float a1 = -2 * r * std::cos (w), a2 = r * r;
                const float v = gl * (1 - r) - a1 * st[k][0] - a2 * st[k][1];
                st[k][1] = st[k][0]; st[k][0] = v; y += v * (k == 0 ? 1.f : 0.5f);
            }
            out.push_back (y * envA * 0.9f);
        }
        if (n.gapAfter) out.insert (out.end(), SR / 5, 0.f);
    }
    out.insert (out.end(), SR / 2, 0.f);
    float pk = 0; for (float x : out) pk = std::fmax (pk, std::fabs (x));
    for (float& x : out) x *= 0.5f / pk;
    return out;
}

static std::vector<float> run (const Settings& s, const std::vector<float>& in, Meters* last = nullptr, int* lat = nullptr)
{
    Engine e; e.prepare (SR, 512); e.setSettings (s);
    std::vector<float> L (in.size()), R (in.size());
    for (size_t i = 0; i < in.size(); i += 480) { int n = (int) std::min<size_t> (480, in.size() - i); e.process (in.data() + i, L.data() + i, R.data() + i, n); }
    if (last) *last = e.meters();
    if (lat) *lat = e.latency();
    return L;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::vector<float> voice = argc > 2 ? readWav (argv[2]) : synthVoice();
    writeWav (dir + "/00_asciutta.wav", voice);
    auto rms = [] (const std::vector<float>& v) { double s = 0; for (float x : v) s += x * x; return 10 * std::log10 (s / v.size() + 1e-12); };
    auto bad = [] (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x)) return true; return false; };

    // ritardo: tutto spento deve restituire l'asciutto spostato della latenza
    Settings off; int lat = 0;
    auto o = run (off, voice, nullptr, &lat);
    double err = 0; for (size_t i = lat; i < voice.size(); ++i) err = std::fmax (err, std::fabs (o[i] - voice[i - lat]));
    std::printf ("latenza %d campioni (%.1f ms), errore a blocchi spenti %.6f\n", lat, lat * 1000.0 / SR, err);

    for (int b = 0; b < numBlocks; ++b)
        for (int st = 0; st < (int) styleNames (b).size(); ++st)
        {
            Settings s; s.on[(size_t) b] = true; s.amount[(size_t) b] = b == Vibrato ? 0.5f : 0.8f; s.style[(size_t) b] = st;
            auto y = run (s, voice);
            char name[128]; std::snprintf (name, sizeof name, "/%d%d_%s_%s.wav", b + 1, st, blockName (b), styleNames (b)[(size_t) st]);
            std::string fn = name; for (auto& c : fn) if (c == ' ' || c == '\'') c = '_';
            writeWav (dir + fn, y);
            std::printf ("%-12s %-15s rms %6.1f dB (asciutta %6.1f) %s\n", blockName (b), styleNames (b)[(size_t) st], rms (y), rms (voice), bad (y) ? "NAN!" : "");
        }
    Settings mod; mod.on[Resonance] = mod.on[Spectral] = true; mod.amount[Resonance] = 0.3f; mod.amount[Spectral] = 0.8f; mod.style[Spectral] = 1;
    mod.resMod = mod.specMod = true; mod.lfoHz = 1.5f;
    writeWav (dir + "/80_modulazione.wav", run (mod, voice));
    Settings pitch; pitch.pitch = 5; writeWav (dir + "/90_intonazione_+5.wav", run (pitch, voice));
    Meters m; run (off, voice, &m);
    return 0;
}
