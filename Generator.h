#pragma once
#include <random>
#include <string>
#include <vector>
#include "Sequencer.h"

// Generador de patrones: ritmo por compás (motivo), repeticiones, variaciones y slides.
namespace gen
{
    struct Style
    {
        const char* name;
        // Ritmos de un compás. 0 = inicio del compás, 48 = final (12 pasos por negra)
        std::vector<std::vector<int>> rhythms;
        std::vector<int> degrees;        // grados de la escala que usa (0 = tónica)
        float gate;                      // cuánto dura cada nota antes del silencio
        float octaveJumps;               // probabilidad de salto de octava
        float density, variation, slides, intensity, length, glideMs;  // valores iniciales
    };

    inline const std::vector<Style>& styles()
    {
        static const std::vector<Style> list {
            { "Brooklyn Bounce",  { {0,18,30,36}, {0,9,24,33,42}, {0,18,24,42} },
              {0,0,4,6,2},      0.90f, 0.20f,  55, 35, 50, 70, 75, 130 },
            { "UK Wave",          { {0,9,18,30,39}, {0,18,21,30,36,45}, {0,9,21,24,33,42} },
              {0,2,4,6,5,1},    0.80f, 0.12f,  70, 50, 75, 55, 30, 55 },
            { "Bronx Pressure",   { {0,6,18,36}, {0,12,18,33,36}, {0,9,12,30,42} },
              {0,0,0,4,6,1},    0.60f, 0.15f,  55, 45, 45, 60, 45, 60 },
            { "London Slide",     { {0,9,18,24,32,40}, {0,8,16,24,33,42}, {0,3,18,30,36,39,42} },
              {0,4,2,6,5,3},    0.85f, 0.15f,  75, 55, 80, 60, 30, 40 },
            { "Dark Pressure",    { {0,30}, {0,18,36}, {0,42} },
              {0,0,0,0,1,6},    0.95f, 0.05f,  35, 25, 30, 35, 85, 220 },
            { "Melodic Motion",   { {0,12,18,30,36}, {0,18,24,36,42}, {0,9,24,30,39} },
              {0,2,4,6,5,3,1},  0.90f, 0.10f,  60, 45, 55, 45, 55, 100 },
            { "Heavy Bounce",     { {0,6,9,18,30,36}, {0,3,12,24,27,36,42}, {0,9,12,24,33,36} },
              {0,0,0,4,6},      0.45f, 0.45f,  70, 40, 35, 80, 20, 45 },
            { "Underground Flow", { {0,15,21,33,44}, {0,4,8,27,39}, {0,21,24,27,45}, {0,9,28,32,36} },
              {0,1,2,3,4,5,6},  0.75f, 0.25f,  60, 75, 60, 65, 50, 110 },
        };
        return list;
    }

    struct Settings
    {
        int style = 0, key = 0, octave = 0, bars = 4;
        bool minor = true;
        float density = 0.55f, variation = 0.35f, slides = 0.5f, intensity = 0.7f, length = 0.6f;
        unsigned seed = 1;
    };

    // Nota de la escala a "degree" pasos de la tónica (admite negativos)
    inline int pitchFor (const Settings& s, int degree)
    {
        static const int minorSteps[] { 0, 2, 3, 5, 7, 8, 10 };
        static const int majorSteps[] { 0, 2, 4, 5, 7, 9, 11 };
        const int root = 36 + s.key - (s.key > 6 ? 12 : 0) + s.octave * 12;
        const int octave = degree >= 0 ? degree / 7 : -((6 - degree) / 7);
        return root + octave * 12 + (s.minor ? minorSteps : majorSteps)[degree - octave * 7];
    }

    inline Pattern generate (const Settings& s, unsigned firstId = 1)
    {
        const auto& style = styles()[(size_t) std::clamp (s.style, 0, (int) styles().size() - 1)];
        std::mt19937 random (s.seed);
        auto chance = [&random] (float p) { return std::uniform_real_distribution<float> (0, 1) (random) < p; };
        auto pick = [&random] (int size) { return std::uniform_int_distribution<int> (0, size - 1) (random); };
        auto degree = [&]
        {
            int d = style.degrees[(size_t) pick ((int) style.degrees.size())];
            if (d > 4) d -= 7;                                  // 6ª y 7ª por debajo: más grave
            if (chance (style.octaveJumps)) d += 7;
            return d;
        };

        struct Hit { int tick, degree; };

        // La densidad quita o añade golpes; el primero del compás siempre queda
        auto makeBar = [&] (std::vector<Hit> bar)
        {
            for (size_t i = bar.size(); i-- > 1;)
                if (chance ((0.6f - s.density) * 1.4f))
                    bar.erase (bar.begin() + (long) i);

            const int extra = s.density > 0.6f ? (int) ((s.density - 0.6f) * 12.0f) : 0;
            for (int e = 0; e < extra; ++e)
            {
                const int tick = 3 * (1 + pick (15));
                bool free = true;
                for (auto& h : bar)
                    free = free && std::abs (h.tick - tick) >= 3;
                if (free)
                    bar.push_back ({ tick, degree() });
            }
            std::sort (bar.begin(), bar.end(), [] (Hit a, Hit b) { return a.tick < b.tick; });
            return bar;
        };

        auto newMotif = [&]
        {
            std::vector<Hit> bar;
            for (int tick : style.rhythms[(size_t) pick ((int) style.rhythms.size())])
                bar.push_back ({ tick, bar.empty() ? 0 : degree() });
            return makeBar (bar);
        };

        const auto a = newMotif(), b = newMotif();
        std::vector<Hit> hits;

        for (int bar = 0; bar < s.bars; ++bar)
        {
            auto current = bar % 4 == 3 ? b : a;                // frase A A A B
            for (size_t i = 0; i < current.size(); ++i)
                if (bar > 0 && chance (s.variation * 0.6f))
                {
                    current[i].degree = degree();
                    if (i > 0 && chance (0.4f))                 // mueve un poco el golpe
                    {
                        const int moved = current[i].tick + (chance (0.5f) ? 3 : -3);
                        const int next = i + 1 < current.size() ? current[i + 1].tick : 48;
                        if (moved - current[i - 1].tick >= 3 && next - moved >= 3)
                            current[i].tick = moved;
                    }
                }

            for (auto h : current)
                hits.push_back ({ bar * 48 + h.tick, h.degree });
        }

        // Decide qué notas entran con slide y cuánto sube o baja cada uno.
        // Usa su propio azar y gasta lo mismo en cada nota: así, al mover las
        // perillas de slide, el ritmo se conserva y solo cambian los slides.
        std::mt19937 slideRandom (s.seed ^ 0x5eed5u);
        auto next01 = [&slideRandom] { return std::uniform_real_distribution<float> (0, 1) (slideRandom); };

        std::vector<bool> slide (hits.size(), false);
        for (size_t i = 1; i < hits.size(); ++i)
        {
            const float wants = next01(), size = next01(), direction = next01();
            slide[i] = wants < s.slides;
            if (! slide[i])
                continue;

            const int widest = 1 + (int) std::lround (s.intensity * 6.0f);   // hasta una octava
            int jump = std::max (1, widest - std::min (2, (int) (size * 3.0f)));
            const int from = hits[i - 1].degree;
            if (from > 3 || (from > -3 && direction < 0.25f))
                jump = -jump;
            hits[i].degree = std::clamp (from + jump, -4, 11);

            if (pitchFor (s, hits[i].degree) == pitchFor (s, from))
                hits[i].degree += 1;
        }

        // Slide Length: cuanto más alto, antes entra el slide y más dura la nota de llegada
        for (size_t i = 1; i < hits.size(); ++i)
            if (slide[i])
            {
                const int room = std::clamp ((hits[i].tick - hits[i - 1].tick - 3) / 3, 0, 3);
                hits[i].tick -= 3 * (int) std::lround (s.length * (float) room);
            }

        Pattern pattern;
        pattern.bars = s.bars;
        pattern.nextId = firstId;

        for (size_t i = 0; i < hits.size(); ++i)
        {
            const double start = hits[i].tick / 12.0;
            const double next = i + 1 < hits.size() ? hits[i + 1].tick / 12.0 : pattern.beats();
            const double gap = next - start;
            double length = std::max (0.125, std::min (gap, 2.0) * style.gate);

            if (slide[i])                                       // Slide Length: nota de llegada
                length = std::max (0.125, std::min (gap, 0.25 + s.length * 1.5));
            if (i + 1 < hits.size() && slide[i + 1])            // montada sobre la siguiente
                length = gap + 0.125;

            const int pitch = pitchFor (s, hits[i].degree);

            if (pattern.add (pitch, start, length) < 0)
                break;
        }
        return pattern;
    }
}
