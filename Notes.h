// Detection des notes d'une voix seule (sans dependance a JUCE).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace h2m {

struct Note  { double start, end; float pitch, level; };   // secondes, pitch MIDI non arrondi
struct Event { double start, end; int pitch, velocity; };  // en temps (noires)

enum Correction { off = 0, medium = 1, hard = 2 };

inline float median(std::vector<float> v)
{
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

// Algorithme YIN sur une fenetre. Renvoie la frequence, ou 0 si pas de note claire.
inline float yin(const float* x, int window, int minTau, int maxTau)
{
    std::vector<float> d((size_t) maxTau + 1, 1.0f);
    double running = 0.0;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        double sum = 0.0;
        for (int i = 0; i < window; ++i) { const double diff = x[i] - x[i + tau]; sum += diff * diff; }
        running += sum;
        d[(size_t) tau] = running > 0.0 ? (float) (sum * tau / running) : 1.0f;
    }
    for (int tau = minTau; tau < maxTau; ++tau)
    {
        if (d[(size_t) tau] >= 0.15f) continue;
        while (tau + 1 < maxTau && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
        const float a = d[(size_t) tau - 1], b = d[(size_t) tau], c = d[(size_t) tau + 1];
        const float den = a - 2.0f * b + c;
        const float shift = std::abs(den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
        return (float) tau + shift;   // periode en echantillons
    }
    return 0.0f;
}

inline std::vector<Note> detect(const float* audio, int numSamples, double sampleRate)
{
    // Reduction vers environ 12 kHz (moyenne par blocs) : suffisant pour la voix.
    const int factor = std::max(1, (int) std::lround(sampleRate / 12000.0));
    const double rate = sampleRate / factor;
    std::vector<float> x((size_t) (numSamples / factor));
    for (size_t i = 0; i < x.size(); ++i)
    {
        float s = 0.0f;
        for (int k = 0; k < factor; ++k) s += audio[i * (size_t) factor + (size_t) k];
        x[i] = s / (float) factor;
    }

    const int window = (int) (rate * 0.040), hop = (int) (rate * 0.010);
    const int minTau = (int) (rate / 1000.0), maxTau = (int) (rate / 65.0);
    const double hopSec = hop / rate;

    std::vector<float> pitch, level;   // pitch < 0 : silence ou bruit
    for (int pos = 0; pos + window + maxTau < (int) x.size(); pos += hop)
    {
        double e = 0.0;
        for (int i = 0; i < window; ++i) e += (double) x[(size_t) (pos + i)] * x[(size_t) (pos + i)];
        const float rms = (float) std::sqrt(e / window);
        float p = -1.0f;
        if (rms > 0.008f)
        {
            const float period = yin(x.data() + pos, window, minTau, maxTau);
            if (period > 0.0f) p = (float) (69.0 + 12.0 * std::log2(rate / period / 440.0));
        }
        pitch.push_back(p);
        level.push_back(rms);
    }

    // Filtre median : enleve les sauts d'octave isoles.
    std::vector<float> smooth = pitch;
    for (size_t i = 2; i + 2 < pitch.size(); ++i)
    {
        if (pitch[i] < 0) continue;
        std::vector<float> v;
        for (size_t k = i - 2; k <= i + 2; ++k) if (pitch[k] >= 0) v.push_back(pitch[k]);
        smooth[i] = median(v);
    }

    std::vector<Note> notes;
    std::vector<float> current;
    size_t first = 0, last = 0;
    float peak = 0.0f, low = 1.0e9f;
    int away = 0, gap = 0;
    // Le centre d'une fenetre represente son instant.
    const double offset = window * 0.5 / rate;

    auto close = [&]
    {
        const double start = first * hopSec + offset, end = (last + 1) * hopSec + offset;
        if (! current.empty() && end - start >= 0.08)
            notes.push_back({ start, end, median(current), peak });
        current.clear();
        peak = 0.0f; low = 1.0e9f; away = 0; gap = 0;
    };

    for (size_t i = 0; i < smooth.size(); ++i)
    {
        const float p = smooth[i];
        if (p < 0)
        {
            if (! current.empty() && ++gap >= 4) close();
            continue;
        }
        gap = 0;
        if (current.empty()) first = i;
        else
        {
            const bool moved = std::abs(p - median(current)) > 0.7f;
            away = moved ? away + 1 : 0;
            low = std::min(low, level[i]);
            const bool newSyllable = low < 0.45f * peak && level[i] > 1.8f * low;   // "la la la"
            if (away >= 6)
            {
                const size_t split = i - 5;
                current.resize(current.size() - std::min(current.size(), (size_t) 5));
                last = split - 1;
                close();
                first = split;
                for (size_t k = split; k < i; ++k)
                    if (smooth[k] >= 0) current.push_back(smooth[k]);
            }
            else if (newSyllable)
            {
                last = i - 1;
                close();
                first = i;
            }
            else if (moved) { last = i; continue; }   // transition : pas comptee dans la hauteur
        }
        current.push_back(p);
        if (level[i] > peak) { peak = level[i]; low = 1.0e9f; }
        last = i;
    }
    close();
    return notes;
}

inline bool inScale(int midi, int key, bool minor)
{
    static const bool maj[12] = { 1,0,1,0,1,1,0,1,0,1,0,1 };
    static const bool min[12] = { 1,0,1,1,0,1,0,1,1,0,1,0 };
    const int degree = ((midi - key) % 12 + 12) % 12;
    return minor ? min[degree] : maj[degree];
}

inline int correct(float pitch, double seconds, int key, bool minor, int mode)
{
    const int nearest = (int) std::lround(pitch);
    if (mode == off || inScale(nearest, key, minor)) return nearest;
    // Medium : une note hors gamme bien tenue et juste est volontaire.
    if (mode == medium && seconds >= 0.25 && std::abs(pitch - (float) nearest) < 0.25f) return nearest;
    const int below = nearest - 1, above = nearest + 1;
    const bool b = inScale(below, key, minor), a = inScale(above, key, minor);
    if (a && b) return pitch >= (float) nearest ? above : below;
    return a ? above : below;
}

// grid = duree d'un pas en noires (0 = libre) ; strength de 0 a 1.
// offsetBeats = position dans la mesure au debut de l'enregistrement (< 0 si FL etait a l'arret).
inline std::vector<Event> arrange(const std::vector<Note>& notes, double bpm, double offsetBeats,
                                  int key, bool minor, int mode, double grid, double strength)
{
    std::vector<Event> out;
    if (notes.empty()) return out;
    const double perSec = bpm / 60.0;
    const double shift = offsetBeats >= 0 ? offsetBeats : -notes.front().start * perSec;

    float loudest = 0.0f;
    for (auto& n : notes) loudest = std::max(loudest, n.level);

    for (auto& n : notes)
    {
        double s = n.start * perSec + shift, e = n.end * perSec + shift;
        if (grid > 0)
        {
            double qs = std::round(s / grid) * grid, qe = std::round(e / grid) * grid;
            if (qe <= qs) qe = qs + grid;
            s += (qs - s) * strength;
            e += (qe - e) * strength;
        }
        const int velocity = std::max(1, std::min(127, (int) std::lround(50 + 70 * n.level / loudest)));
        const int p = std::max(0, std::min(127, correct(n.pitch, n.end - n.start, key, minor, mode)));
        if (! out.empty() && out.back().end > s)
        {
            if (s - out.back().start > 1.0e-6) out.back().end = s;
            else s = out.back().end;   // deux notes sur le meme pas : la seconde suit
        }
        if (e - s < 1.0e-6) e = s + (grid > 0 ? grid : 0.05);
        out.push_back({ s, e, p, velocity });
    }
    return out;
}
}
