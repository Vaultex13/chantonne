// Detection des notes d'une voix seule (sans dependance a JUCE).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace h2m {

struct Note  { double start, end; float pitch, level; int manual = -1; };   // secondes ; manual : hauteur fixee a la souris
struct Event { double start, end; int pitch, velocity, source; };  // en temps (noires)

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
    // Voix soufflee ou bruitee : on accepte le meilleur creux s'il reste net.
    const int best = (int) (std::min_element(d.begin() + minTau, d.begin() + maxTau) - d.begin());
    return d[(size_t) best] < 0.35f ? (float) best : 0.0f;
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

    // Le seuil de silence suit le volume de la prise (micro faible ou fort).
    float maxAbs = 0.0f;
    for (float v : x) maxAbs = std::max(maxAbs, std::abs(v));
    if (maxAbs > 0.005f)
        for (auto& v : x) v *= 0.5f / maxAbs;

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
        if (rms > 0.02f)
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
            {
            const size_t n = current.size();
            const std::vector<float> core(current.begin() + (long) (n / 4), current.end() - (long) (n / 10));
            // Moyenne sans les extremes : stable avec le vibrato.
            std::vector<float> sorted = core;
            std::sort(sorted.begin(), sorted.end());
            const size_t cut = sorted.size() / 10;
            double sum = 0.0;
            for (size_t k = cut; k < sorted.size() - cut; ++k) sum += sorted[k];
            notes.push_back({ start, end, (float) (sum / (double) (sorted.size() - 2 * cut)), peak });
        }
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
            const size_t recent = std::min(current.size(), (size_t) 30);
            const float centre = median(std::vector<float>(current.end() - (long) recent, current.end()));
            const bool moved = std::abs(p - centre) > 0.8f;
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

    // Gros vibrato : des morceaux courts qui montent et redescendent forment une seule note.
    for (size_t i = 0; i < notes.size(); ++i)
    {
        double lo = notes[i].pitch, hi = lo, sum = lo * (notes[i].end - notes[i].start), weight = notes[i].end - notes[i].start;
        size_t j = i + 1;
        int turns = 0;
        float direction = 0.0f;
        for (; j < notes.size(); ++j)
        {
            const auto& n = notes[j];
            const double length = n.end - n.start, before = notes[j - 1].end - notes[j - 1].start;
            if (n.start - notes[j - 1].end > 0.03 || (length > 0.17 && before > 0.17)
                || std::max(hi, (double) n.pitch) - std::min(lo, (double) n.pitch) > 1.7) break;
            const float step = n.pitch - notes[j - 1].pitch;
            if (step * direction < 0) ++turns;
            if (step != 0) direction = step;
            lo = std::min(lo, (double) n.pitch); hi = std::max(hi, (double) n.pitch);
            sum += n.pitch * length; weight += length;
        }
        if (turns >= 2)
        {
            notes[i].end = notes[j - 1].end;
            notes[i].pitch = (float) (sum / weight);
            notes.erase(notes.begin() + (long) i + 1, notes.begin() + (long) j);
        }
    }

    // Retire les petits glissements entre deux notes et corrige les sauts d'octave brefs.
    for (size_t i = 0; i < notes.size();)
    {
        const double length = notes[i].end - notes[i].start;
        const bool prev = i > 0 && notes[i].start - notes[i - 1].end < 0.05;
        const bool next = i + 1 < notes.size() && notes[i + 1].start - notes[i].end < 0.05;
        if (length < 0.13 && next && (! prev || (notes[i].pitch - notes[i - 1].pitch) * (notes[i + 1].pitch - notes[i].pitch) > 0))
        {
            notes[i + 1].start = notes[i].start;
            notes.erase(notes.begin() + (long) i);
            continue;
        }
        if (length < 0.2 && prev && std::abs(std::abs(notes[i].pitch - notes[i - 1].pitch) - 12.0f) < 0.7f)
            notes[i].pitch += notes[i - 1].pitch > notes[i].pitch ? 12.0f : -12.0f;
        ++i;
    }

    // Debut precis : on repere la montee du volume autour du debut trouve par la hauteur.
    {
        const int step = std::max(1, (int) (rate * 0.0025));
        std::vector<float> env;
        for (int pos = 0; pos + 2 * step <= (int) x.size(); pos += step)
        {
            double e = 0.0;
            for (int i = pos; i < pos + 2 * step; ++i) e += (double) x[(size_t) i] * x[(size_t) i];
            env.push_back((float) std::sqrt(e / (2 * step)));
        }
        const double frame = step / rate;
        for (size_t n = 0; n < notes.size() && ! env.empty(); ++n)
        {
            const double floorTime = n > 0 ? notes[n - 1].start + 0.05 : 0.0;
            const int from = std::max(0, (int) (std::max(floorTime, notes[n].start - 0.09) / frame));
            const int to = std::min((int) env.size() - 1, (int) ((notes[n].start + 0.07) / frame));
            if (to - from < 4) continue;
            const int low = (int) (std::min_element(env.begin() + from, env.begin() + from + (to - from) * 2 / 3) - env.begin());
            const float bottom = env[(size_t) low], top = *std::max_element(env.begin() + low, env.begin() + to + 1);
            if (top < 2.0f * bottom) continue;   // pas d'attaque nette (notes liees)
            int i = low;
            while (i < to && env[(size_t) i] < bottom + 0.3f * (top - bottom)) ++i;
            notes[n].start = std::min(i * frame, notes[n].end - 0.05);
            if (n > 0 && notes[n - 1].end > notes[n].start) notes[n - 1].end = notes[n].start;
        }
    }

    // Si tout est chante un peu haut ou un peu bas de la meme facon, on recale l'ensemble.
    if (notes.size() >= 3)
    {
        double cx = 0.0, cy = 0.0, total = 0.0;
        for (auto& n : notes)
        {
            const double w = n.end - n.start, angle = 2.0 * 3.14159265358979 * (n.pitch - std::floor(n.pitch));
            cx += w * std::cos(angle); cy += w * std::sin(angle); total += w;
        }
        if (std::hypot(cx, cy) > 0.7 * total)
        {
            const float detune = (float) (std::atan2(cy, cx) / (2.0 * 3.14159265358979));
            for (auto& n : notes) n.pitch -= detune;
        }
    }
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

// Decalage commun a toute la prise par rapport a la grille (micro en retard, depart approximatif).
inline double phaseShift(const std::vector<Note>& notes, double perSec, double shift, double offsetBeats,
                         double grid, double strength)
{
    if (grid <= 0 || strength <= 0 || notes.size() < 3) return 0.0;
    // Avec metronome ou FL en lecture, les temps sont connus : seul le reglage "retard" decale.
    if (offsetBeats >= 0) return 0.0;
    const double unit = grid;
    double cx = 0.0, cy = 0.0;
    for (auto& n : notes)
    {
        const double angle = 2.0 * 3.14159265358979 * (n.start * perSec + shift) / unit;
        cx += std::cos(angle); cy += std::sin(angle);
    }
    if (std::hypot(cx, cy) < 0.35 * (double) notes.size()) return 0.0;
    return -std::atan2(cy, cx) / (2.0 * 3.14159265358979) * unit;
}

// Retard moyen (ms) d'une prise ou chaque son a ete fait sur un clic du metronome.
inline double measureLatency(const std::vector<Note>& notes, double bpm)
{
    if (notes.size() < 4) return -1.0;
    std::vector<float> late;
    for (auto& n : notes)
    {
        const double beats = n.start * bpm / 60.0;
        late.push_back((float) ((beats - std::round(beats)) * 60000.0 / bpm));
    }
    return std::max(0.0, std::min(200.0, (double) median(late)));
}

// grid = duree d'un pas en noires (0 = libre) ; strength de 0 a 1.
// offsetBeats = position dans la mesure au debut de l'enregistrement (< 0 si FL etait a l'arret).
inline std::vector<Event> arrange(const std::vector<Note>& notes, double bpm, double offsetBeats,
                                  int key, bool minor, int mode, double grid, double strength)
{
    std::vector<Event> out;
    if (notes.empty()) return out;
    const double perSec = bpm / 60.0;
    double shift = offsetBeats >= 0 ? offsetBeats : -notes.front().start * perSec;
    shift += phaseShift(notes, perSec, shift, offsetBeats, grid, strength);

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
        const int p = std::max(0, std::min(127, n.manual >= 0 ? n.manual
                                               : correct(n.pitch, n.end - n.start, key, minor, mode)));
        if (! out.empty() && out.back().end > s)
        {
            if (s - out.back().start > 1.0e-6) out.back().end = s;
            else s = out.back().end;   // deux notes sur le meme pas : la seconde suit
        }
        if (e - s < 1.0e-6) e = s + (grid > 0 ? grid : 0.05);
        out.push_back({ s, e, p, velocity, (int) (&n - notes.data()) });
    }
    return out;
}

// KickRoll : repere le debut de chaque bruit de bouche, sans chercher de hauteur.
inline std::vector<Note> detectHits(const float* audio, int numSamples, double sampleRate)
{
    const int hop = std::max(1, (int) (sampleRate * 0.0025));
    std::vector<float> env;
    float previous = 0.0f;
    for (int pos = 0; pos + hop <= numSamples; pos += hop)
    {
        double e = 0.0;
        for (int i = pos; i < pos + hop; ++i)
        {
            // un peu d'accentuation des aigus : les attaques ressortent mieux
            const float v = audio[i] - 0.6f * previous;
            previous = audio[i];
            e += (double) v * v;
        }
        env.push_back((float) std::sqrt(e / hop));
    }
    std::vector<Note> hits;
    float loudest = 0.0f;
    for (float v : env) loudest = std::max(loudest, v);
    if (loudest < 0.003f) return hits;

    const float threshold = loudest * 0.10f;
    for (size_t i = 0; i < env.size(); ++i)
    {
        if (env[i] < threshold) continue;
        float before = i == 0 ? 0.0f : 1.0e9f;
        for (size_t k = i > 10 ? i - 10 : 0; k < i; ++k) before = std::min(before, env[k]);
        if (env[i] < 2.5f * before) continue;
        const double start = (double) i * hop / sampleRate;
        if (! hits.empty() && start - hits.back().start < 0.035) continue;
        float peak = env[i];
        for (size_t k = i; k < std::min(env.size(), i + 12); ++k) peak = std::max(peak, env[k]);
        hits.push_back({ start, start + 0.05, 60.0f, peak });
    }
    return hits;
}

// Coups cales sur la grille ; deux coups sur la meme case n'en font qu'un.
inline std::vector<Event> arrangeHits(const std::vector<Note>& notes, double bpm, double offsetBeats,
                                      double grid, double strength)
{
    std::vector<Event> out;
    if (notes.empty()) return out;
    const double perSec = bpm / 60.0;
    double shift = offsetBeats >= 0 ? offsetBeats : -notes.front().start * perSec;
    shift += phaseShift(notes, perSec, shift, offsetBeats, grid, strength);
    float loudest = 0.0f;
    for (auto& n : notes) loudest = std::max(loudest, n.level);
    const double length = grid > 0 ? std::min(grid, 0.25) : 0.125;

    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        double s = n.start * perSec + shift;
        if (grid > 0) s += (std::round(s / grid) * grid - s) * strength;
        s = std::max(0.0, s);
        if (! out.empty())
        {
            if (s - out.back().start < (grid > 0 ? grid * 0.5 : 0.01)) continue;
            if (out.back().end > s) out.back().end = s;
        }
        const int velocity = std::max(1, std::min(127, (int) std::lround(60 + 67 * n.level / loudest)));
        out.push_back({ s, s + length, n.manual >= 0 ? n.manual : 60, velocity, (int) i });
    }
    return out;
}

// Tonalite la plus probable (profils de Krumhansl), ponderee par la duree des notes.
inline void detectKey(const std::vector<Note>& notes, int& key, bool& minor)
{
    static const double major[12] = { 6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88 };
    static const double mino[12]  = { 6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17 };
    double h[12] = {}, mean = 0.0;
    for (auto& n : notes) h[((int) std::lround(n.pitch) % 12 + 12) % 12] += n.end - n.start;
    for (double v : h) mean += v / 12.0;
    double best = -1.0e9;
    key = 0; minor = false;
    for (int m = 0; m < 2; ++m)
    {
        const double* p = m ? mino : major;
        double pm = 0.0;
        for (int i = 0; i < 12; ++i) pm += p[i] / 12.0;
        for (int k = 0; k < 12; ++k)
        {
            double a = 0.0, b = 0.0, c = 0.0;
            for (int i = 0; i < 12; ++i)
            {
                const double x = h[(i + k) % 12] - mean, y = p[i] - pm;
                a += x * y; b += x * x; c += y * y;
            }
            const double r = b > 0 ? a / std::sqrt(b * c) : 0.0;
            if (r > best) { best = r; key = k; minor = m == 1; }
        }
    }
}
}
