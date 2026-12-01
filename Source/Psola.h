// BellaVoce - spostamento di intonazione e formanti con PSOLA (sovrapposizione di grani sincroni col periodo).
// I grani sono presi sui picchi glottali: cambiare la loro distanza cambia l'intonazione,
// comprimere o allargare ciascun grano sposta le formanti. Latenza fissa.
#pragma once
#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

namespace bellavoce
{
class Psola
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        maxT = (int) std::ceil (sr / 65.0);
        unvoicedT = (int) std::lround (sr * 0.006);
        margin = (int) std::ceil (maxT / minFormant) + 8;
        latency = margin + 2 * maxT + maxT / 2 + 16;
        size = 1; while (size < latency * 4 + 4 * maxT) size <<= 1;
        in.assign ((size_t) size, 0.f); acc.assign ((size_t) size, 0.f);
        reset();
    }
    void reset()
    {
        std::fill (in.begin(), in.end(), 0.f); std::fill (acc.begin(), acc.end(), 0.f);
        marks.clear(); inPos = 0; outPos = 0; lastMark = 0; nextSyn = (double) margin; period = unvoicedT;
    }
    int getLatency() const { return latency; }
    int controlLead() const { return latency - margin; }      // quanto prima dell'uscita si decide un grano

    void setControls (float pitchRatio, float formantRatio)
    {
        ratio = std::clamp (pitchRatio, 0.25f, 4.f);
        form = std::clamp (formantRatio, minFormant, maxFormant);
    }
    // intonazione dell'ingresso adesso; 0 se il suono non e' intonato
    void setInputPitch (float periodHz)
    {
        period = periodHz > 0 ? std::clamp ((int) std::lround (sr / periodHz), 24, maxT) : unvoicedT;
        voiced = periodHz > 0;
    }

    float process (float x)
    {
        in[(size_t) (inPos & (size - 1))] = x;
        ++inPos;
        placeMarks();
        // grani da preparare prima che l'uscita li raggiunga
        while (nextSyn <= (double) (outPos + margin)) renderGrain();
        const size_t o = (size_t) (outPos & (size - 1));
        const float y = acc[o];
        acc[o] = 0.f;
        ++outPos;
        return y;
    }

private:
    struct Mark { long long pos; int T; bool voiced; };

    float at (long long p) const { return p < 0 || p >= inPos ? 0.f : in[(size_t) (p & (size - 1))]; }
    float atFrac (double p) const
    {
        const long long i = (long long) std::floor (p);
        const float f = (float) (p - (double) i);
        return at (i) + (at (i + 1) - at (i)) * f;
    }

    void placeMarks()
    {
        // un segno ogni periodo, sul picco positivo vicino a dove ce lo si aspetta
        for (;;)
        {
            const int T = period;
            long long cand = lastMark + T;
            const int search = voiced ? T / 3 : 0;
            if (cand + T + search >= inPos) return;
            if (search > 0)
            {
                long long best = cand; float bv = -1e9f;
                for (long long p = cand - search; p <= cand + search; ++p)
                {
                    const float w = 1.f - 0.3f * (float) std::abs (p - cand) / (float) search;  // preferisce la continuita'
                    const float v = at (p) * w;
                    if (v > bv) { bv = v; best = p; }
                }
                cand = std::max (best, lastMark + T / 2);
            }
            marks.push_back ({ cand, T, voiced });
            lastMark = cand;
            const long long keepFrom = inPos - latency - 4 * maxT;
            while (marks.size() > 2 && marks.front().pos < keepFrom) marks.pop_front();
        }
    }

    void renderGrain()
    {
        const double tin = nextSyn - (double) latency;                // istante d'ingresso corrispondente
        if (marks.empty()) { nextSyn += unvoicedT; return; }
        const Mark* m = &marks.front();
        for (const auto& k : marks) if (std::fabs ((double) k.pos - tin) < std::fabs ((double) m->pos - tin)) m = &k;
        const float r = m->voiced ? ratio : 1.f;
        const float f = form;
        const int T = m->T;
        const double half = (double) T / f;                           // mezzo grano in uscita
        const double spacing = (double) T / r;
        const float gain = std::clamp (f / r, 0.25f, 2.f);   // somma delle finestre = mezzo grano / distanza
        const long long c = (long long) std::lround (nextSyn);
        const int h = (int) std::ceil (half);
        for (int k = -h; k <= h; ++k)
        {
            const double u = (double) k / half;
            if (u <= -1.0 || u >= 1.0) continue;
            const float w = 0.5f + 0.5f * (float) std::cos (3.14159265358979 * u);
            const float s = atFrac ((double) m->pos + k * (double) f);
            const long long p = c + k;
            if (p < outPos) continue;
            acc[(size_t) (p & (size - 1))] += s * w * gain;
        }
        nextSyn += spacing;
    }

    static constexpr float minFormant = 0.7f, maxFormant = 1.7f;
    double sr = 48000;
    int maxT = 800, unvoicedT = 288, margin = 1400, latency = 3000, size = 16384;
    std::vector<float> in, acc;
    std::deque<Mark> marks;
    long long inPos = 0, outPos = 0, lastMark = 0;
    double nextSyn = 0;
    int period = 288;
    bool voiced = false;
    float ratio = 1.f, form = 1.f;
};
}
