#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include "Engine808.h"

// El patrón del piano roll y quién lo reproduce. Los tiempos se miden en negras (beats).
struct Note
{
    unsigned id = 0;
    int pitch = 36;
    double start = 0.0, length = 0.5;
    float velocity = 1.0f;
};

struct Pattern
{
    static constexpr int maxNotes = 256;
    std::array<Note, maxNotes> notes {};
    int count = 0;
    int bars = 4;
    unsigned nextId = 1;

    double beats() const { return bars * 4.0; }

    int add (int pitch, double start, double length)
    {
        if (count == maxNotes)
            return -1;
        notes[(size_t) count] = { nextId++, pitch, start, length };
        return count++;
    }

    void remove (int index)
    {
        for (int i = index; i < count - 1; ++i)
            notes[(size_t) i] = notes[(size_t) i + 1];
        --count;
    }

    // Ejemplo con slides para escuchar algo desde el principio
    static Pattern demo()
    {
        Pattern p;
        for (int bar = 0; bar < 4; ++bar)
        {
            const double b = bar * 4.0;
            p.add (36, b,        1.0);
            p.add (39, b + 1.5,  0.75);
            p.add (48, b + 2.0,  0.5);     // empieza antes de acabar la anterior: slide
            p.add (34, b + 2.75, 0.75);
            p.add (36, b + 3.25, 0.5);     // slide
        }
        return p;
    }
};

class Sequencer
{
public:
    // Suelta primero las notas que terminan y luego toca las que empiezan
    void advance (const Pattern& pattern, double beat, Engine808& engine)
    {
        for (int i = 0; i < activeCount;)
        {
            if (stillSounds (pattern, active[(size_t) i], beat)) { ++i; continue; }

            engine.noteOff (active[(size_t) i].pitch);
            active[(size_t) i] = active[(size_t) --activeCount];
        }

        for (int i = 0; i < pattern.count; ++i)
        {
            const auto& n = pattern.notes[(size_t) i];
            if (! covers (pattern, n, beat) || isActive (n.id) || activeCount == maxActive)
                continue;

            engine.noteOn (n.pitch, n.velocity);
            active[(size_t) activeCount++] = { n.id, n.pitch };
        }
    }

    void stop (Engine808& engine)
    {
        for (int i = 0; i < activeCount; ++i)
            engine.noteOff (active[(size_t) i].pitch);
        activeCount = 0;
    }

private:
    struct Active { unsigned id; int pitch; };
    static constexpr int maxActive = 16;

    static bool covers (const Pattern& p, const Note& n, double beat)
    {
        return n.start < p.beats() && beat >= n.start && beat < n.start + n.length;
    }

    static bool stillSounds (const Pattern& p, Active a, double beat)
    {
        for (int i = 0; i < p.count; ++i)
        {
            const auto& n = p.notes[(size_t) i];
            if (n.id == a.id)
                return n.pitch == a.pitch && covers (p, n, beat);
        }
        return false;
    }

    bool isActive (unsigned id) const
    {
        for (int i = 0; i < activeCount; ++i)
            if (active[(size_t) i].id == id)
                return true;
        return false;
    }

    std::array<Active, maxActive> active {};
    int activeCount = 0;
};
