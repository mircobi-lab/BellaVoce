// BellaVoce - misure per il pannello: forme d'onda che scorrono, picchi e loudness (ITU-R BS.1770, LUFS).
// Il thread audio scrive, il pannello legge: niente blocchi, solo valori atomici e buffer gia' allocati.
#pragma once
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace bellavoce
{
// forma d'onda: un minimo e un massimo ogni 10 ms, per gli ultimi 5 secondi circa
class WaveHistory
{
public:
    static constexpr int size = 512;
    void prepare (double sr) { chunk = std::max (1, (int) (sr * 0.01)); count = 0; lo = 1; hi = -1; }
    void push (float x)
    {
        lo = std::min (lo, x); hi = std::max (hi, x);
        if (++count >= chunk)
        {
            const int w = write.load (std::memory_order_relaxed);
            mins[(size_t) w] = lo; maxs[(size_t) w] = hi;
            write.store ((w + 1) % size, std::memory_order_release);
            count = 0; lo = 1; hi = -1;
        }
    }
    // i = 0 e' il piu' vecchio
    float minAt (int i) const { return mins[(size_t) ((write.load (std::memory_order_acquire) + i) % size)]; }
    float maxAt (int i) const { return maxs[(size_t) ((write.load (std::memory_order_acquire) + i) % size)]; }
private:
    std::array<float, size> mins {}, maxs {};
    std::atomic<int> write { 0 };
    int chunk = 480, count = 0; float lo = 1, hi = -1;
};

// loudness con la pesatura K: momentanea (400 ms), a breve termine (3 s), integrata (con le soglie della norma)
class Loudness
{
public:
    void prepare (double rate)
    {
        sr = rate;
        // filtri della pesatura K, con i parametri usati dalle implementazioni di riferimento per qualsiasi frequenza
        design (shelf, 1681.974450955533, 4.0, 0.7071752369554196, true);
        design (hp, 38.13547087602444, 0.0, 0.5003270373238773, false);
        hop = (int) (sr * 0.1);
        blocks.assign (36000, 0.f);       // un'ora di blocchi da 100 ms
        reset();
    }
    void reset()
    {
        for (auto& c : st) c = {};
        acc = 0; n = 0; ring.fill (0); ringPos = 0; filled = 0;
        stored.store (0); momentary = -100; shortTerm = -100;
    }
    void process (const float* l, const float* r, int len)
    {
        for (int i = 0; i < len; ++i)
        {
            const double a = run (1, run (0, l[i], 0), 0), b = run (1, run (0, r[i], 1), 1);
            acc += a * a + b * b;
            if (++n >= hop)
            {
                ring[(size_t) ringPos] = acc / n; ringPos = (ringPos + 1) % 30; filled = std::min (30, filled + 1);
                acc = 0; n = 0;
                double m = 0, s = 0;
                for (int k = 0; k < std::min (4, filled); ++k) m += ring[(size_t) ((ringPos - 1 - k + 30) % 30)];
                for (int k = 0; k < filled; ++k) s += ring[(size_t) k];
                const float lm = toLufs (m / std::max (1, std::min (4, filled)));
                momentary = lm; shortTerm = toLufs (s / std::max (1, filled));
                const int c = stored.load();
                if (filled >= 4 && c < (int) blocks.size()) { blocks[(size_t) c] = lm; stored.store (c + 1); }
            }
        }
    }
    float integrated() const          // soglia assoluta -70, poi relativa a -10 LU
    {
        const int c = stored.load();
        double sum = 0; int cnt = 0;
        for (int i = 0; i < c; ++i) if (blocks[(size_t) i] > -70.f) { sum += std::pow (10.0, (blocks[(size_t) i] + 0.691) / 10.0); ++cnt; }
        if (cnt == 0) return -100.f;
        const double gate = 10.0 * std::log10 (sum / cnt) - 0.691 - 10.0;
        sum = 0; cnt = 0;
        for (int i = 0; i < c; ++i) if (blocks[(size_t) i] > gate) { sum += std::pow (10.0, (blocks[(size_t) i] + 0.691) / 10.0); ++cnt; }
        return cnt ? (float) (10.0 * std::log10 (sum / cnt) - 0.691) : -100.f;
    }
    std::atomic<float> momentary { -100 }, shortTerm { -100 };
    std::atomic<bool> resetRequested { false };

private:
    struct Coef { double b0, b1, b2, a1, a2; };
    struct State { double z1 = 0, z2 = 0; };
    void design (Coef& c, double fc, double gainDb, double q, bool highShelf)
    {
        const double K = std::tan (3.14159265358979 * fc / sr), Vh = std::pow (10.0, gainDb / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        if (highShelf)
        {
            const double a0 = 1.0 + K / q + K * K;
            c = { (Vh + Vb * K / q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / q + K * K) / a0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / q + K * K) / a0 };
        }
        else
        {
            const double a0 = 1.0 + K / q + K * K;
            c = { 1.0 / a0, -2.0 / a0, 1.0 / a0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / q + K * K) / a0 };
        }
    }
    double run (int stage, double x, int ch)
    {
        const Coef& c = stage == 0 ? shelf : hp;
        State& s = st[(size_t) (stage * 2 + ch)];
        const double y = c.b0 * x + s.z1;
        s.z1 = c.b1 * x - c.a1 * y + s.z2;
        s.z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    static float toLufs (double ms) { return ms > 1e-12 ? (float) (-0.691 + 10.0 * std::log10 (ms)) : -100.f; }

    double sr = 48000;
    Coef shelf {}, hp {};
    std::array<State, 4> st {};
    double acc = 0; int n = 0, hop = 4800;
    std::array<double, 30> ring {}; int ringPos = 0, filled = 0;
    std::vector<float> blocks; std::atomic<int> stored { 0 };
};
}
