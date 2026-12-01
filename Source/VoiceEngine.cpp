#include "VoiceEngine.h"
#include "Psola.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace bellavoce
{
namespace
{
constexpr float pi = 3.14159265358979f;
constexpr int sub = 64;                 // campioni per aggiornamento dei controlli

const std::vector<const char*> resStyles   { "PETTO", "TESTA", "GOLA", "GIGANTE", "BAMBINO", "PIU' MASCHILE", "PIU' FEMMINILE" };
const std::vector<const char*> specStyles  { "CALDO", "PRESENZA", "ARIA", "NASALE", "RADIO", "SCURO", "VICINO", "SQUILLO" };
const std::vector<const char*> breathStyles{ "SUSSURRO", "SOFFIO", "ROCO", "RASPA" };
const std::vector<const char*> growlStyles { "GRANA", "RUGGITO", "GHIAIA", "FRY" };
const std::vector<const char*> inflStyles  { "SCOOP", "SCOOP PROFONDO", "CADUTA", "PORTAMENTO", "UMANO", "OTTAVA GIU'", "OTTAVA SU" };
const std::vector<const char*> vibStyles   { "CLASSICO", "LIRICO", "POP", "JAZZ", "LENTO", "TREMOLO" };
const std::vector<const char*> divNames    { "1/1", "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };

// formanti a piena quantita', in semitoni
const float resSemis[] = { -3.5f, 3.0f, 1.5f, -6.f, 7.f, -3.f, 3.5f };

struct VibStyle { float hz, depthSemis, ampDb, delayMs, jitter; };
const VibStyle vibTable[] = {
    { 5.6f, 0.55f, 1.0f, 180.f, 0.08f },   // CLASSICO
    { 6.3f, 0.95f, 2.0f, 120.f, 0.06f },   // LIRICO
    { 5.2f, 0.30f, 0.5f, 320.f, 0.10f },   // POP
    { 4.8f, 0.45f, 1.5f, 500.f, 0.12f },   // JAZZ: arriva tardi, sul finale della nota
    { 3.6f, 0.40f, 0.8f, 250.f, 0.05f },   // LENTO
    { 5.5f, 0.05f, 6.0f, 100.f, 0.05f },   // TREMOLO: quasi solo ampiezza
};

float dbToGain (float db) { return std::pow (10.f, db / 20.f); }
float gainToDb (float g) { return 20.f * std::log10 (std::max (g, 1e-9f)); }

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float run (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    void set (float nb0, float nb1, float nb2, float na0, float na1, float na2)
    { b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0; }
    void peak (float sr, float f, float q, float db)
    {
        const float A = std::pow (10.f, db / 40.f), w = 2 * pi * std::min (f, sr * 0.45f) / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void shelf (float sr, float f, float db, bool high)
    {
        const float A = std::pow (10.f, db / 40.f), w = 2 * pi * std::min (f, sr * 0.45f) / sr, c = std::cos (w), s = std::sin (w);
        const float al = s / 2 * std::sqrt (2.f), sa = 2 * std::sqrt (A) * al;
        if (high) set (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                       (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
        else      set (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                       (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void lowpass (float sr, float f, float q = 0.707f)
    {
        const float w = 2 * pi * std::min (f, sr * 0.45f) / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (float sr, float f, float q = 0.707f)
    {
        const float w = 2 * pi * std::min (f, sr * 0.45f) / sr, al = std::sin (w) / (2 * q), c = std::cos (w);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
};

// Riconoscimento dell'intonazione (YIN) a meta' frequenza di campionamento
struct PitchTracker
{
    float sr = 24000;
    std::vector<float> buf, ring, diff;
    int pos = 0, count = 0, hop = 128, win = 512, maxLag = 343, minLag = 24;
    Biquad aa;
    bool odd = false;
    float hz = 0, conf = 0;

    void prepare (double inputSr)
    {
        sr = (float) inputSr / 2.f;
        win = (int) (sr * 0.021f); maxLag = (int) (sr / 65.f); minLag = (int) (sr / 1100.f);
        hop = std::max (64, win / 4);
        buf.assign ((size_t) (win + maxLag), 0.f); ring = buf; diff.assign ((size_t) maxLag + 2, 0.f);
        aa.lowpass ((float) inputSr, (float) inputSr * 0.22f); aa.reset();
        pos = 0; count = 0; hz = 0; odd = false;
    }
    void push (float x)
    {
        const float y = aa.run (x);
        odd = ! odd;
        if (odd) return;
        ring[(size_t) pos] = y; pos = (pos + 1) % (int) ring.size();
        if (++count >= hop)
        {
            count = 0;
            for (size_t i = 0; i < buf.size(); ++i) buf[i] = ring[(size_t) ((pos + (int) i) % (int) ring.size())];
            analyse();
        }
    }
    void analyse()
    {
        const int N = (int) buf.size();
        const float* x = buf.data() + (N - win - maxLag);
        double energy = 0;
        for (int i = 0; i < win; ++i) energy += x[i + maxLag] * x[i + maxLag];
        if (energy / win < 1e-7) { hz = 0; conf = 0; return; }
        diff[0] = 1; double run = 0;
        int best = -1;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            double d = 0;
            const float* a = x + maxLag; const float* b = x + maxLag - tau;
            for (int i = 0; i < win; ++i) { const float e = a[i] - b[i]; d += e * e; }
            run += d;
            diff[(size_t) tau] = (float) (run > 0 ? d * tau / run : 1);
        }
        for (int tau = minLag; tau < maxLag; ++tau)
            if (diff[(size_t) tau] < 0.15f && diff[(size_t) tau] <= diff[(size_t) tau + 1]) { best = tau; break; }
        if (best < 0) { hz = 0; conf = 0; return; }
        const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const float den = a - 2 * b + c;
        const float t = best + (std::fabs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.f);
        hz = sr / t; conf = 1 - b;
    }
};

// Analisi LPC e filtro a traliccio per il respiro con lo stesso colore della voce
struct BreathShaper
{
    static constexpr int order = 14;
    std::vector<float> hist;
    int hpos = 0, win = 1024;
    std::array<float, order> k {}, kTarget {};
    std::array<float, order + 1> state {};
    float gain = 0, gainTarget = 0;
    std::vector<float> w;

    void prepare (double sr)
    {
        win = (int) std::pow (2.0, std::round (std::log2 (sr * 0.023)));
        hist.assign ((size_t) win, 0.f); w.resize ((size_t) win);
        for (int i = 0; i < win; ++i) w[(size_t) i] = 0.5f - 0.5f * std::cos (2 * pi * i / (win - 1));
        k.fill (0); kTarget.fill (0); state.fill (0); gain = gainTarget = 0; hpos = 0;
    }
    void push (float x) { hist[(size_t) hpos] = x; hpos = (hpos + 1) % win; }
    void analyse()
    {
        std::array<double, order + 1> r {};
        std::vector<float> f ((size_t) win);
        for (int i = 0; i < win; ++i) f[(size_t) i] = hist[(size_t) ((hpos + i) % win)] * w[(size_t) i];
        for (int lag = 0; lag <= order; ++lag)
        {
            double s = 0;
            for (int i = lag; i < win; ++i) s += (double) f[(size_t) i] * f[(size_t) (i - lag)];
            r[(size_t) lag] = s;
        }
        if (r[0] < 1e-9) { gainTarget = 0; return; }
        r[0] *= 1.0001;                                 // un filo di rumore bianco per la stabilita'
        std::array<double, order + 1> a {}, tmp {};
        a[0] = 1; double err = r[0];
        for (int i = 1; i <= order; ++i)
        {
            double acc = r[(size_t) i];
            for (int j = 1; j < i; ++j) acc += a[(size_t) j] * r[(size_t) (i - j)];
            const double ki = std::clamp (-acc / err, -0.995, 0.995);
            tmp = a;
            for (int j = 1; j < i; ++j) a[(size_t) j] = tmp[(size_t) j] + ki * tmp[(size_t) (i - j)];
            a[(size_t) i] = ki;
            err *= (1 - ki * ki);
            kTarget[(size_t) i - 1] = (float) ki;
        }
        double wpow = 0; for (float x : w) wpow += x * x;
        gainTarget = (float) std::sqrt (std::max (0.0, err) / wpow);
    }
    float run (float noise)
    {
        for (int i = 0; i < order; ++i) k[(size_t) i] += (kTarget[(size_t) i] - k[(size_t) i]) * 0.002f;
        gain += (gainTarget - gain) * 0.002f;
        // traliccio tutto-poli: stabile anche mentre i coefficienti cambiano
        float f = noise * gain;
        for (int i = order - 1; i >= 0; --i)
        {
            f -= k[(size_t) i] * state[(size_t) i];
            state[(size_t) i + 1] = state[(size_t) i] + k[(size_t) i] * f;
        }
        state[0] = f;
        return f;
    }
};

float lfoShape (int shape, float phase, float& held, bool& wrapped, std::minstd_rand& rng)
{
    switch (shape)
    {
        case 1: return phase < 0.5f ? 4 * phase - 1 : 3 - 4 * phase;
        case 2: if (wrapped) { held = std::uniform_real_distribution<float> (-1, 1) (rng); wrapped = false; } return held;
        default: return std::sin (2 * pi * phase);
    }
}
}

const std::vector<const char*>& styleNames (int block)
{
    switch (block)
    {
        case Resonance: return resStyles;
        case Spectral: return specStyles;
        case Breath: return breathStyles;
        case Growl: return growlStyles;
        case Inflection: return inflStyles;
        default: return vibStyles;
    }
}
const char* blockName (int block)
{
    static const char* n[] = { "RISONANZA", "SPETTRO", "RESPIRO", "GROWL", "INFLESSIONE", "VIBRATO" };
    return n[block];
}
const std::vector<const char*>& divisionNames() { return divNames; }
double divisionBeats (int i)
{
    static const double b[] = { 4, 2, 4.0 / 3, 1, 2.0 / 3, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125 };
    return b[std::clamp (i, 0, 9)];
}

struct Engine::Impl
{
    double sr = 48000;
    Psola psola;
    int stretchIn = 0;
    std::vector<float> stretchOutBuf;
    PitchTracker pitch;
    BreathShaper breath;
    std::minstd_rand rng { 91 };
    std::normal_distribution<float> gauss { 0.f, 1.f };

    // linee di ritardo
    std::vector<float> dry; int dryPos = 0, dryDelay = 0;
    struct Frame { float levelDb, hz; };
    std::deque<Frame> frames;                     // una per blocco di controllo
    int ctrlDelay = 0, postDelay = 0;              // in blocchi di controllo

    // stato dell'analisi
    float env = 0;
    float sinceVoiced = 1e9f, voicedFor = 0, lastHz = 0, stableHz = 0, jumpFor = 0, jumpSemis = 0;
    // stato dell'inflessione
    float scoop = 0, scoopRate = 0, glide = 0, fall = 0, drift = 0, driftTarget = 0, driftTimer = 0;
    bool wasVoiced = false; float releaseFor = 0;
    // vibrato
    float vibPhase = 0, vibFade = 0, vibRateJ = 1, vibNoteFor = 0;
    // lfo
    float lfoPhase = 0, lfoHeld = 0; bool lfoWrapped = true;
    // growl
    float subPhase = 0, fryPhase = 0, fryEnv = 0, postEnv = 0; Biquad growlNoise, gravelNoise;
    // respiro
    Biquad breathTone, breathTone2;
    // spettro
    std::array<Biquad, 3> eq;
    // dolcezza nei cambi
    float wetStretch = 0, ampVib = 1, trans = 0, form = 0, baseHz = 180;
    float envDry = 0, envShift = 0, autoGain = 1, envGPre = 0, envGPost = 0, growlMakeup = 1;

    Settings s;
    Meters m;

    void prepare (double rate, int)
    {
        sr = rate;
        psola.prepare (rate);
        stretchIn = psola.getLatency();
        dryDelay = stretchIn;
        dry.assign ((size_t) dryDelay, 0.f); dryPos = 0;
        ctrlDelay = std::max (0, psola.controlLead() / sub);
        postDelay = std::max (0, stretchIn / sub);
        frames.assign ((size_t) postDelay + 2, Frame { -100.f, 0.f });
        pitch.prepare (rate);
        breath.prepare (rate);
        growlNoise.lowpass ((float) rate, 70.f, 0.6f);
        gravelNoise.lowpass ((float) rate, 28.f, 0.8f);
        stretchOutBuf.assign (sub, 0.f);
        for (auto& b : eq) b = Biquad {};
        reset();
    }
    void reset()
    {
        psola.reset();
        std::fill (dry.begin(), dry.end(), 0.f);
        for (auto& f : frames) f = Frame { -100.f, 0.f };
        env = 0; sinceVoiced = 1e9f; voicedFor = 0; lastHz = stableHz = 0; scoop = glide = fall = drift = 0;
        vibFade = 0; vibNoteFor = 0; wetStretch = 0; trans = form = 0; postEnv = 0;
        for (auto& b : eq) b.reset();
        breathTone.reset(); breathTone2.reset();
    }

    float amt (Block b) const { return s.on[(size_t) b] ? s.amount[(size_t) b] : 0.f; }

    // ---------------------------------------------------------------- controlli (ogni 64 campioni)
    struct Ctrl { float transSemis, formSemis, vibAmpDb; bool needStretch; };

    Ctrl control (const Frame& f, float dt)
    {
        Ctrl c { s.pitch, 0, 0, false };
        const bool voiced = f.hz > 0 && f.levelDb > -50;
        // attacchi e salti d'intonazione
        bool onset = false, jump = false;
        if (voiced)
        {
            if (! wasVoiced && sinceVoiced > 0.06f) onset = true;
            jumpSemis = stableHz > 0 ? 12.f * std::log2 (f.hz / stableHz) : 0.f;
            if (std::fabs (jumpSemis) > 1.2f && std::fabs (jumpSemis) < 13.f && voicedFor > 0.08f) jump = true;
            lastHz = f.hz; voicedFor += dt; sinceVoiced = 0; releaseFor = 0;
        }
        else
        {
            sinceVoiced += dt;
            if (wasVoiced) releaseFor = 0;
            releaseFor += dt;
            if (sinceVoiced > 0.08f) voicedFor = 0;
        }

        // INFLESSIONE
        const float ia = amt (Inflection);
        const int is = s.style[Inflection];
        if (ia > 0)
        {
            if ((is == 0 || is == 1) && (onset || (jump && is == 1)))
            {
                scoop = -(is == 0 ? 1.6f : 3.5f) * ia;
                scoopRate = 1.f / (is == 0 ? 0.11f : 0.17f);
            }
            if (is == 3 && jump) glide = std::clamp (-jumpSemis, -12.f, 12.f) * ia;
            if (is == 2 && wasVoiced && ! voiced) fall = -0.01f;      // la nota finisce: comincia la caduta
            if (is == 4)
            {
                driftTimer -= dt;
                if (driftTimer <= 0) { driftTarget = std::uniform_real_distribution<float> (-0.35f, 0.35f) (rng) * ia; driftTimer = 0.25f + 0.4f * std::uniform_real_distribution<float> (0, 1) (rng); }
                drift += (driftTarget - drift) * std::min (1.f, dt * 4.f);
                if (onset) scoop = -0.6f * ia, scoopRate = 1.f / 0.08f;
            }
        }
        scoop *= std::exp (-dt * scoopRate);
        glide *= std::exp (-dt / 0.09f);
        if (fall < 0) fall = std::max (-7.f * ia, fall - dt * 18.f * ia); if (voiced) fall = 0;
        if (is != 4) drift *= std::exp (-dt * 3.f);
        float infl = scoop + glide + fall + drift;
        if (ia > 0 && is == 5) infl -= 12.f;
        if (ia > 0 && is == 6) infl += 12.f;
        if (voiced) stableHz = (jump || onset || stableHz <= 0) ? f.hz : stableHz + (f.hz - stableHz) * std::min (1.f, dt * 25.f);

        // VIBRATO
        const float va = amt (Vibrato);
        const auto& vs = vibTable[std::clamp (s.style[Vibrato], 0, 5)];
        float vibSemis = 0;
        if (voiced) vibNoteFor = onset || jump ? 0 : vibNoteFor + dt; else vibNoteFor = 0;
        const bool vibOn = va > 0 && voiced && vibNoteFor * 1000.f > vs.delayMs;
        vibFade += ((vibOn ? 1.f : 0.f) - vibFade) * std::min (1.f, dt / 0.35f);
        float rate = vs.hz;
        if (s.vibSync) rate = (float) (s.bpm / 60.0 / divisionBeats (s.vibDiv));
        if (std::uniform_real_distribution<float> (0, 1) (rng) < dt * 2) vibRateJ = 1 + std::uniform_real_distribution<float> (-vs.jitter, vs.jitter) (rng);
        vibPhase += dt * rate * (s.vibSync ? 1.f : vibRateJ);
        vibPhase -= std::floor (vibPhase);
        const float levelScale = std::clamp ((f.levelDb + 45.f) / 30.f, 0.4f, 1.2f);     // piu' forte = vibrato piu' largo
        const float vsin = std::sin (2 * pi * vibPhase);
        vibSemis = vsin * vs.depthSemis * 2.f * va * vibFade * levelScale;
        c.vibAmpDb = vsin * vs.ampDb * 2.f * va * vibFade;

        // LFO di modulazione
        const float lfoRate = s.lfoSync ? (float) (s.bpm / 60.0 / divisionBeats (s.lfoDiv)) : s.lfoHz;
        lfoPhase += dt * lfoRate;
        if (lfoPhase >= 1) { lfoPhase -= std::floor (lfoPhase); lfoWrapped = true; }
        const float lfo = lfoShape (s.lfoShape, lfoPhase, lfoHeld, lfoWrapped, rng);

        // RISONANZA
        const float ra = amt (Resonance);
        float formant = resSemis[std::clamp (s.style[Resonance], 0, 6)] * ra;
        if (s.on[Resonance] && s.resMod) formant += lfo * 3.f * s.resModAmt;

        c.transSemis = s.pitch + infl + vibSemis;
        c.formSemis = formant;
        c.needStretch = std::fabs (c.transSemis) > 1e-3f || std::fabs (formant) > 1e-3f || ia > 0 || va > 0 || std::fabs (s.pitch) > 0;

        // spettro: filtri ricalcolati qui (anche per la modulazione)
        updateEq (lfo);

        wasVoiced = voiced;
        m.activity[Resonance] = std::min (1.f, std::fabs (formant) / 6.f);
        m.activity[Inflection] = std::min (1.f, std::fabs (scoop + glide + fall + drift) / 2.f + (ia > 0 && is >= 5 ? 1.f : 0.f));
        m.activity[Vibrato] = vibFade * va;
        m.outPitchSemis = c.transSemis; m.formantSemis = formant;
        return c;
    }

    void updateEq (float lfo)
    {
        const float a = amt (Spectral);
        const float sh = (s.on[Spectral] && s.specMod) ? std::pow (2.f, lfo * s.specModAmt) : 1.f;
        const float r = (float) sr;
        auto P = [&] (int i, float f, float q, float db) { eq[(size_t) i].peak (r, f * sh, q, db * a); };
        auto L = [&] (int i, float f, float db) { eq[(size_t) i].shelf (r, f * sh, db * a, false); };
        auto H = [&] (int i, float f, float db) { eq[(size_t) i].shelf (r, f * sh, db * a, true); };
        switch (s.style[Spectral])
        {
            case 0: L (0, 220, 4); P (1, 2500, 0.8f, -1.5f); H (2, 7000, -3); break;          // CALDO
            case 1: L (0, 150, -1); P (1, 3200, 0.9f, 5); P (2, 5500, 1.5f, 1.5f); break;      // PRESENZA
            case 2: L (0, 120, -1); P (1, 4000, 1.f, 1); H (2, 9500, 7); break;                // ARIA
            case 3: L (0, 300, -3); P (1, 1050, 2.2f, 8); H (2, 6000, -3); break;              // NASALE
            case 4: L (0, 380, -16); P (1, 1800, 1.1f, 5); H (2, 3800, -18); break;            // RADIO
            case 5: L (0, 200, 1.5f); P (1, 3000, 0.7f, -4); H (2, 3500, -9); break;           // SCURO
            case 6: L (0, 160, 7); P (1, 420, 1.2f, -2.5f); H (2, 8000, 1.5f); break;          // VICINO
            default: L (0, 180, -1.5f); P (1, 2900, 2.6f, 7); P (2, 6000, 2.f, 2); break;      // SQUILLO
        }
        m.activity[Spectral] = a;
    }

    // ---------------------------------------------------------------- campione per campione
    void process (const float* in, float* outL, float* outR, int n)
    {
        const float inG = dbToGain (s.inputDb), outG = dbToGain (s.outputDb);
        const float dt = sub / (float) sr;
        float peakIn = 0, peakOut = 0;
        for (int start = 0; start < n; start += sub)
        {
            const int len = std::min (sub, n - start);
            float block[sub];
            for (int i = 0; i < len; ++i)
            {
                const float x = in[start + i] * inG;
                block[i] = x;
                peakIn = std::max (peakIn, std::fabs (x));
                pitch.push (x);
                env += (x * x - env) * 0.004f;
            }
            // analisi del blocco, nella coda con il ritardo giusto
            const float lev = gainToDb (std::sqrt (env) * 1.414f);
            frames.push_back (Frame { lev, pitch.hz > 0 && pitch.conf > 0.8f ? pitch.hz : 0.f });
            while ((int) frames.size() > postDelay + 2) frames.pop_front();
            const Frame& fc = frames[(size_t) std::max (0, (int) frames.size() - 1 - ctrlDelay)];
            const Frame& fp = frames[(size_t) std::max (0, (int) frames.size() - 1 - postDelay)];
            m.pitchHz = frames.back().hz;

            const Ctrl c = control (fc, dt * len / sub);
            trans += (c.transSemis - trans) * 0.6f;
            form += (c.formSemis - form) * 0.6f;
            psola.setControls (std::pow (2.f, trans / 12.f), std::pow (2.f, form / 12.f));
            psola.setInputPitch (frames.back().hz);
            for (int i = 0; i < len; ++i) stretchOutBuf[(size_t) i] = psola.process (block[i]);

            const float wetTarget = c.needStretch ? 1.f : 0.f;
            const float ga = amt (Growl), ba = amt (Breath);
            const int gs = s.style[Growl], bs = s.style[Breath];
            const float levelPost = fp.levelDb;
            const float loud = std::clamp ((levelPost + 42.f) / 30.f, 0.f, 1.f);
            const float hzPost = fp.hz;
            if (ba > 0 && (start / sub) % 4 == 0) breath.analyse();
            // tono del respiro
            switch (bs)
            {
                case 0: breathTone.highpass ((float) sr, 1500.f); breathTone2.shelf ((float) sr, 6000.f, 4.f, true); break;
                case 1: breathTone.highpass ((float) sr, 2500.f); breathTone2.shelf ((float) sr, 9000.f, 6.f, true); break;
                case 2: breathTone.highpass ((float) sr, 500.f);  breathTone2.peak ((float) sr, 1400.f, 0.8f, 5.f); break;
                default: breathTone.highpass ((float) sr, 900.f); breathTone2.peak ((float) sr, 2600.f, 1.2f, 6.f); break;
            }
            float growlAct = 0, breathAct = 0;
            for (int i = 0; i < len; ++i)
            {
                // asciutto ritardato come il percorso elaborato
                const float d = dry[(size_t) dryPos];
                dry[(size_t) dryPos] = block[i];
                dryPos = (dryPos + 1) % (int) dry.size();
                breath.push (d);

                wetStretch += (wetTarget - wetStretch) * 0.0015f;
                const float sh = stretchOutBuf[(size_t) i];
                envDry += (d * d - envDry) * 0.0005f; envShift += (sh * sh - envShift) * 0.0005f;
                const float agT = envShift > 1e-7f ? std::clamp (std::sqrt (envDry / envShift), 0.5f, 2.f) : 1.f;
                autoGain += (agT - autoGain) * 0.0005f;
                float y = sh * autoGain * wetStretch + d * (1 - wetStretch);
                postEnv += (y * y - postEnv) * 0.003f;

                // GROWL
                if (ga > 0)
                {
                    const float nz = growlNoise.run (gauss (rng)) * 6.f;
                    float g = y;
                    switch (gs)
                    {
                        case 0: { const float depth = 0.55f * ga * (0.4f + 0.6f * loud);
                                  g = y * (1 + depth * std::clamp (nz, -1.f, 1.f));
                                  const float k = 1 + 5 * ga * loud; g = std::tanh (g * k) / k; break; }
                        case 1: { if (hzPost > 0) subPhase += pi * hzPost / (float) sr; if (subPhase > 2 * pi) subPhase -= 2 * pi;
                                  const float depth = 0.85f * ga * loud;
                                  g = y * (1 + depth * std::sin (subPhase) + 0.3f * depth * std::clamp (nz, -1.f, 1.f));
                                  const float k = 1 + 12 * ga * loud; g = std::tanh (g * k) / k; break; }
                        case 2: { const float gn = gravelNoise.run (gauss (rng)) * 9.f;
                                  const float depth = 0.9f * ga * (0.3f + 0.7f * loud);
                                  g = y * std::max (0.f, 1 + depth * std::clamp (gn, -1.2f, 1.2f));
                                  const float k = 1 + 3 * ga; g = std::tanh (g * k) / k; break; }
                        default: { // FRY: impulsi radi e irregolari, piu' presenti sui piani
                                  fryPhase += (38.f + 10.f * nz) / (float) sr;
                                  if (fryPhase >= 1) { fryPhase -= 1; fryEnv = 1; }
                                  fryEnv *= 0.9985f;
                                  const float depth = ga * (1.f - 0.6f * loud);
                                  g = y * (1 - depth + depth * 1.9f * fryEnv); break; }
                    }
                    envGPre += (y * y - envGPre) * 0.0008f; envGPost += (g * g - envGPost) * 0.0008f;
                    const float mk = envGPost > 1e-8f ? std::clamp (std::sqrt (envGPre / envGPost), 0.7f, 3.f) : 1.f;
                    growlMakeup += (mk - growlMakeup) * 0.0008f;
                    g *= growlMakeup;
                    growlAct = std::max (growlAct, std::fabs (g - y) / (std::sqrt (postEnv) + 1e-4f));
                    y = g;
                }

                // RESPIRO
                if (ba > 0)
                {
                    float b = breathTone2.run (breathTone.run (breath.run (gauss (rng))));
                    float level = ba * 1.4f;
                    if (bs == 2 || bs == 0) level *= 1.f + 0.8f * (1.f - loud);       // dinamici: piu' fiato sui piani
                    if (bs == 3 && hzPost > 0) { fryPhase += hzPost / (float) sr; fryPhase -= std::floor (fryPhase); b *= 0.4f + 1.2f * (fryPhase < 0.3f); }
                    if (bs == 0) y *= 1.f - 0.75f * ba;                                   // sussurro: la voce lascia posto al fiato
                    y += b * level;
                    breathAct = std::max (breathAct, std::min (1.f, std::fabs (b * level) * 8.f));
                }

                // SPETTRO
                if (amt (Spectral) > 0) for (auto& f : eq) y = f.run (y);

                // ampiezza del vibrato
                ampVib += (dbToGain (c.vibAmpDb) - ampVib) * 0.01f;
                y *= ampVib;

                const float out = (y * s.mix + d * (1 - s.mix)) * outG;
                outL[start + i] = out; outR[start + i] = out;
                peakOut = std::max (peakOut, std::fabs (out));
            }
            m.activity[Growl] = std::min (1.f, growlAct * 0.6f) * (ga > 0);
            m.activity[Breath] = breathAct * (ba > 0);
        }
        m.inputDb = std::max (gainToDb (peakIn), m.inputDb - 1.5f);
        m.outputDb = std::max (gainToDb (peakOut), m.outputDb - 1.5f);
    }
};

Engine::Engine() : impl (std::make_unique<Impl>()) {}
Engine::~Engine() = default;
void Engine::prepare (double sampleRate, int maxBlock) { impl->prepare (sampleRate, maxBlock); latencySamples = impl->dryDelay; }
void Engine::reset() { impl->reset(); }
void Engine::process (const float* in, float* outL, float* outR, int n)
{
    impl->s = settings;
    impl->process (in, outL, outR, n);
    meter = impl->m;
}
}
