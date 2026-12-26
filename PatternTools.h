#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "Sequencer.h"

// Herramientas: Humanize, Velocity, Quantize, datos MIDI y detección de tonalidad
namespace tools
{
    inline void sortByStart (Pattern& p)
    {
        std::sort (p.notes.begin(), p.notes.begin() + p.count,
                   [] (const Note& a, const Note& b) { return a.start < b.start; });
    }

    // Mueve los comienzos con "move" y conserva los slides (notas montadas)
    template <typename Move>
    inline Pattern retime (Pattern p, Move move)
    {
        sortByStart (p);
        std::array<bool, Pattern::maxNotes> overlaps {};
        for (int i = 0; i + 1 < p.count; ++i)
            overlaps[(size_t) i] = p.notes[(size_t) i].start + p.notes[(size_t) i].length
                                   > p.notes[(size_t) i + 1].start + 0.0001;

        for (int i = 0; i < p.count; ++i)
            p.notes[(size_t) i].start = std::clamp (move (p.notes[(size_t) i]), 0.0, p.beats() - 0.125);

        for (int i = 0; i + 1 < p.count; ++i)
        {
            auto& n = p.notes[(size_t) i];
            const double next = p.notes[(size_t) i + 1].start;
            n.length = overlaps[(size_t) i] ? std::max (n.length, next - n.start + 0.125)
                                            : std::min (n.length, std::max (0.0625, next - n.start));
        }
        return p;
    }

    // Azar fijo por nota: el patrón humanizado suena igual en cada vuelta y en el MIDI
    inline double noise (unsigned id, unsigned salt)
    {
        unsigned x = id * 2654435761u + salt * 40503u;
        x ^= x >> 13;
        x *= 1274126177u;
        x ^= x >> 16;
        return (x % 2001u) / 1000.0 - 1.0;      // de -1 a 1
    }

    // Lo que realmente suena y se exporta. No modifica tus notas
    inline Pattern perform (const Pattern& source, double humanize, double velocity)
    {
        auto p = humanize > 0.0
                     ? retime (source, [humanize] (const Note& n) { return n.start + noise (n.id, 1) * 0.04 * humanize; })
                     : source;

        for (int i = 0; i < p.count; ++i)
        {
            auto& n = p.notes[(size_t) i];
            n.velocity = (float) std::clamp (velocity * (1.0 - std::abs (noise (n.id, 2)) * 0.35 * humanize), 0.05, 1.0);
        }
        return p;
    }

    inline Pattern quantize (const Pattern& source, double grid)
    {
        auto p = retime (source, [grid, &source] (const Note& n) { return std::min (std::round (n.start / grid) * grid,
                                                                           source.beats() - grid); });
        for (int i = p.count - 1; i > 0; --i)          // dos notas en el mismo sitio: queda una
            if (p.notes[(size_t) i].start - p.notes[(size_t) i - 1].start < 0.001)
            {
                p.notes[(size_t) i - 1].length = p.notes[(size_t) i].length;
                p.remove (i);
            }
        return p;
    }

    constexpr int ticksPerBeat = 960;
    struct MidiNoteEvent { int tick; bool on; int pitch; float velocity; };

    // En orden; si coinciden, primero se apaga y después se enciende
    inline std::vector<MidiNoteEvent> midiEvents (const Pattern& p)
    {
        std::vector<MidiNoteEvent> events;
        for (int i = 0; i < p.count; ++i)
        {
            const auto& n = p.notes[(size_t) i];
            if (n.start >= p.beats())
                continue;
            const double end = std::min (n.start + n.length, p.beats());
            events.push_back ({ (int) std::lround (n.start * ticksPerBeat), true, n.pitch, n.velocity });
            events.push_back ({ (int) std::lround (end * ticksPerBeat), false, n.pitch, 0.0f });
        }
        std::stable_sort (events.begin(), events.end(), [] (const MidiNoteEvent& a, const MidiNoteEvent& b)
                          { return a.tick != b.tick ? a.tick < b.tick : (! a.on && b.on); });
        return events;
    }

    struct Key { int root = 0; bool minor = true; bool found = false; };

    // Método Krumhansl-Schmuckler: compara las notas oídas con el perfil de cada tonalidad
    inline Key detectKey (const std::array<int, 12>& heard)
    {
        static const double major[] { 6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88 };
        static const double minor[] { 6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17 };

        int total = 0, different = 0;
        for (int c : heard)
        {
            total += c;
            different += c > 0 ? 1 : 0;
        }
        Key best;
        if (total < 6 || different < 3)
            return best;

        double bestScore = -2.0;
        for (int mode = 0; mode < 2; ++mode)
            for (int root = 0; root < 12; ++root)
            {
                const double* profile = mode == 0 ? minor : major;
                double meanA = total / 12.0, meanB = 0.0, ab = 0.0, aa = 0.0, bb = 0.0;
                for (int i = 0; i < 12; ++i)
                    meanB += profile[i] / 12.0;
                for (int i = 0; i < 12; ++i)
                {
                    const double a = heard[(size_t) ((root + i) % 12)] - meanA, b = profile[i] - meanB;
                    ab += a * b; aa += a * a; bb += b * b;
                }
                const double score = aa > 0.0 ? ab / std::sqrt (aa * bb) : -1.0;
                if (score > bestScore)
                {
                    bestScore = score;
                    best = { root, mode == 0, true };
                }
            }
        return best;
    }
}
