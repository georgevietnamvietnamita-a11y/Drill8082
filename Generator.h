#pragma once
#include <random>
#include <vector>
#include "Sequencer.h"

/*  Motor de composición de Drill808
    1. Ritmo:   plantillas de compás por estilo (llamada, respuesta y cierre)
    2. Armonía: un plan de fundamentales por compás
    3. Melodía: los acentos tocan la fundamental, las demás notas siguen un contorno
                y la última nota de cada frase resuelve hacia la siguiente
    4. Slides:  cada posible slide recibe una puntuación musical; ganan los mejores
    El azar solo elige entre opciones válidas.

    Plantillas: 16 caracteres = 16 semicorcheas de un compás
      X acento (no se quita)   x nota normal   g nota fantasma (solo con densidad alta)
      o salto de octava        t tresillo de una negra                                 */
namespace gen
{
    constexpr int beatTicks = 24, barTicks = 96, step = 6;
    enum Mode { safe = 0, creative, experimental };

    struct Style
    {
        const char* name;
        std::vector<const char*> calls, answers, turns;
        std::vector<std::vector<int>> roots;      // grado de la fundamental en cada uno de 4 compases
        std::vector<std::vector<int>> contours;   // notas débiles, en grados sobre la fundamental
        float gate, maxHold;                      // articulación: proporción y máximo (en negras)
        // Preferencias de slide
        float onOffbeat, onDownbeat, atPhraseEnd, upward, chain, maxShare;
        float density, variation, slides, intensity, length, glideMs;
    };

    inline const std::vector<Style>& styles()
    {
        static const std::vector<Style> list {
            { "Brooklyn Bounce",     // rebote a contratiempo y slides largos hacia arriba
              { "X.....x...X..x..", "X..x......X..x..", "X.....X..x....g." },
              { "..X..x....X...x.", "X.....x.x.g...x.", "...x..X...X..x.." },
              { "X..x..x...X.x.x.", "X.....X..x..x.x." },
              { {0,0,-2,-3}, {0,0,-2,-1}, {0,-2,0,-3} },
              { {0,4,2}, {7,4,0}, {2,0,4} },
              0.90f, 1.5f,   1.0f, 0.1f, 0.7f, 0.9f, 0.3f, 0.75f,   55, 35, 55, 70, 75, 130 },
            { "UK Wave",             // síncopas 3+3+2, frases por grados y slides rápidos
              { "X..x..x...x..x..", "X.....x..x.x..g.", "X..x..x..x....x." },
              { "..x..X..x...x.x.", "X..x....x.x..x..", "...X..x...x..x.x" },
              { "X..x..x.x..xt...", "..x..x..X.x.x.x." },
              { {0,0,-2,-1}, {0,-2,-1,-3}, {0,-1,-2,-1} },
              { {2,1,0}, {4,2,1}, {-1,0,2}, {2,4,2} },
              0.80f, 1.0f,   1.0f, 0.2f, 0.6f, 0.5f, 0.8f, 0.85f,   70, 50, 70, 55, 30, 55 },
            { "Bronx Pressure",      // golpes cortos, silencios grandes y acentos dobles
              { "X.x.....X.......", "X.....x.X.......", "X.x...g.....X..." },
              { "....X.x.....X.x.", "X.......x.X.....", "......X.x...X..." },
              { "X.x.X.x.....XxX.", "X.....XxX...X.x." },
              { {0,0,0,1}, {0,0,-2,1}, {0,0,1,0} },
              { {0,0,0}, {0,7,0}, {1,0,0} },
              0.55f, 0.75f,  0.4f, 0.0f, 1.0f, 0.3f, 0.1f, 0.55f,   55, 45, 40, 60, 45, 60 },
            { "London Slide",        // tresillos y cadenas de slides
              { "X..x..x.x...t...", "X.x...x..x..x.x.", "X...t...x..x..x." },
              { "..X..x..t...x.x.", "X..x..x...x.t...", "...x..X.x...t..." },
              { "X..x.t..x..xt...", "X.x.t...X.x.t..." },
              { {0,-2,0,-1}, {0,-2,-3,-1}, {0,0,-2,-3} },
              { {4,2,0}, {2,4,5,4}, {7,5,4,2}, {0,2,4} },
              0.85f, 0.75f,  0.9f, 0.3f, 0.5f, 0.6f, 1.0f, 0.90f,   75, 55, 80, 60, 30, 40 },
            { "Dark Pressure",       // minimalista: notas largas y pocos slides graves
              { "X...............", "X.........x.....", "X.............g." },
              { "X.......x.......", "X...........x...", "X......x......g." },
              { "X.......x.....x.", "X.........x...x." },
              { {0,0,0,-2}, {0,0,-2,-3}, {0,0,0,1} },
              { {0,0}, {1,0}, {-2,0}, {0,-1} },
              0.95f, 3.0f,   0.3f, 0.4f, 1.0f, 0.1f, 0.0f, 0.45f,   35, 25, 45, 35, 85, 220 },
            { "Melodic Motion",      // progresión i-VI-III-VII y melodía por arpegios
              { "X...x..x..x...x.", "X.....x.x...x...", "X..x..x.....x.x." },
              { "X..x...x..X.....", "X...x.....x.x...", "..x.x..X....x..." },
              { "X...x..x..x.x.x.", "X..x..x.X.x.x..." },
              { {0,-2,2,-1}, {0,2,-1,-2}, {0,-3,-2,-1} },
              { {2,4,2}, {4,2,0}, {0,2,4,7}, {4,5,4} },
              0.92f, 1.5f,   0.6f, 0.5f, 0.8f, 0.5f, 0.5f, 0.65f,   60, 45, 55, 45, 55, 100 },
            { "Heavy Bounce",        // rebotes cortos entre octavas
              { "X..o..X.x.o...x.", "XoX.....XoX..o..", "X.ox..X..o..x.o." },
              { "X..o..x...XxXo..", "..Xo..X...Xo..x.", "X.x.o...X.x.o..." },
              { "XoXoX..o..X.XoXo", "X..oX..oX..oXoXo" },
              { {0,0,0,-2}, {0,0,-2,-1}, {0,0,1,0} },
              { {0,0,4}, {0,4,0}, {0,2,0} },
              0.50f, 0.5f,   0.8f, 0.2f, 0.6f, 0.8f, 0.2f, 0.50f,   65, 40, 40, 80, 20, 45 },
            { "Underground Flow",    // grupos de tres sobre compás de cuatro, entradas desplazadas
              { "X..x..x..x..x...", "X....x.....x.x..", ".X....x...X..x.x" },
              { "...X..x.x......x", "x.X.......x..X..", ".x..X....x..x..." },
              { "X.x..x.x..x.x..x", "X..x.x...x.x.x.x" },
              { {0,1,0,-2}, {0,-3,1,0}, {0,2,-2,1} },
              { {1,0,4}, {-1,2,1}, {5,4,1}, {0,6,7} },
              0.70f, 1.25f,  0.8f, 0.6f, 0.4f, 0.5f, 0.6f, 0.75f,   60, 75, 60, 65, 50, 110 },
        };
        return list;
    }

    struct Settings
    {
        int style = 0, key = 0, octave = 0, bars = 4, mode = creative;
        bool minor = true;
        float density = 0.55f, variation = 0.35f, slides = 0.5f, intensity = 0.7f, length = 0.6f;
        double bpm = 140.0;
        std::vector<int> kick;       // golpes de kick en ticks desde el inicio del patrón
        unsigned seed = 1;
        std::vector<int> guide;      // nota base (0-11) de la melodía en cada corchea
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

    struct Hit
    {
        int tick = 0, degree = 0;
        bool accent = false, octave = false, kick = false, slide = false;
    };

    // Cuánto pesa una posición dentro del compás (para acentos y prioridades)
    inline int strength (int tick)
    {
        const int t = tick % barTicks;
        return t == 0 ? 4 : t % (2 * beatTicks) == 0 ? 3 : t % beatTicks == 0 ? 2 : t % (2 * step) == 0 ? 1 : 0;
    }

    // Convierte una plantilla en golpes. "span" es lo que dura la plantilla (un compás o medio)
    inline void readCell (const char* cell, int origin, int span, const Settings& s, std::vector<Hit>& out)
    {
        const int unit = span / 16;
        for (int i = 0; i < 16; ++i)
        {
            const char c = cell[i];
            const int tick = origin + i * unit;

            if (c == '.' || (c == 'g' && (s.density < 0.65f || s.mode == safe)))
                continue;

            if (c == 't' && s.mode != safe && s.bpm <= 170.0 && span == barTicks)
            {
                for (int n = 0; n < 3; ++n)
                    out.push_back ({ tick + n * beatTicks / 3, 0 });
                continue;
            }
            out.push_back ({ tick, 0, c == 'X', c == 'o' });
        }
    }

    inline Pattern generate (const Settings& s, unsigned firstId = 1)
    {
        const auto& style = styles()[(size_t) std::clamp (s.style, 0, (int) styles().size() - 1)];
        std::mt19937 random (s.seed);
        auto pick = [&random] (size_t size) { return (size_t) (random() % (unsigned) size); };
        auto unit = [&random] { return (float) (random() % 10000u) / 10000.0f; };

        // Las ideas se eligen una vez: así hay repetición reconocible
        const char* call = style.calls[pick (style.calls.size())];
        const char* answer = style.answers[pick (style.answers.size())];
        const char* turn = style.turns[pick (style.turns.size())];
        const auto& roots = style.roots[s.mode == safe ? 0 : pick (style.roots.size())];
        const size_t motifA = pick (style.contours.size());
        const size_t motifB = (motifA + 1 + pick (style.contours.size() - 1)) % style.contours.size();

        std::vector<Hit> hits;

        for (int bar = 0; bar < s.bars; ++bar)
        {
            const int origin = bar * barTicks, place = bar % 4;
            const bool closing = place == 3 || (s.bars > 1 && bar == s.bars - 1);
            const bool answering = place % 2 == 1;

            // Forma: Safe = A A A A'   Creative = A B A C   Experimental = A B A' C
            const char* cell = closing ? turn : (answering && s.mode != safe ? answer : call);
            const bool secondIdea = answering && s.mode != safe;

            std::vector<Hit> cellHits;
            if (s.bpm < 100.0)          // proyecto a medio tiempo: la figura va al doble
            {
                readCell (cell, origin, barTicks / 2, s, cellHits);
                readCell (call, origin + barTicks / 2, barTicks / 2, s, cellHits);
            }
            else
                readCell (cell, origin, barTicks, s, cellHits);

            // Densidad: se quitan primero las notas normales en las posiciones más débiles
            std::vector<size_t> removable;
            for (size_t i = 1; i < cellHits.size(); ++i)
                if (! cellHits[i].accent)
                    removable.push_back (i);
            std::stable_sort (removable.begin(), removable.end(), [&] (size_t x, size_t y)
                { return strength (cellHits[x].tick) < strength (cellHits[y].tick); });

            const int drop = (int) std::lround (std::max (0.0f, 0.55f - s.density) * 2.0f * (float) removable.size());
            std::vector<bool> gone (cellHits.size(), false);
            for (int i = 0; i < drop && i < (int) removable.size(); ++i)
                gone[removable[(size_t) i]] = true;

            std::vector<Hit> barHits;
            for (size_t i = 0; i < cellHits.size(); ++i)
                if (! gone[i])
                    barHits.push_back (cellHits[i]);

            // Densidad muy alta: rebote de semicorchea después de un acento
            if (s.density > 0.8f)
                for (size_t i = 0, n = barHits.size(); i < n; ++i)
                    if (barHits[i].accent && barHits[i].tick + step < origin + barTicks)
                    {
                        const int t = barHits[i].tick + step;
                        if (std::none_of (barHits.begin(), barHits.end(), [t] (const Hit& h) { return std::abs (h.tick - t) < step; }))
                            barHits.push_back ({ t, 0 });
                    }

            // Kick: el 808 cae con cada golpe; la plantilla solo rellena huecos
            std::vector<Hit> kicks;
            for (int k : s.kick)
                if (k >= origin && k < origin + barTicks)
                    kicks.push_back ({ k, 0, strength (k) >= 2, false, true });
            if (! kicks.empty())
            {
                for (const auto& h : barHits)
                    if (! h.accent && s.density > 0.45f
                        && std::none_of (kicks.begin(), kicks.end(), [&h] (const Hit& k) { return std::abs (k.tick - h.tick) < 2 * step; }))
                        kicks.push_back (h);
                barHits = kicks;
            }

            std::sort (barHits.begin(), barHits.end(), [] (const Hit& x, const Hit& y) { return x.tick < y.tick; });

            // Experimental: la respuesta anticipa su último acento una semicorchea
            if (s.mode == experimental && answering && kicks.empty())
                for (size_t i = barHits.size(); i-- > 1;)
                    if (barHits[i].accent && barHits[i].tick - step - barHits[i - 1].tick >= step)
                    {
                        barHits[i].tick -= step;
                        break;
                    }

            // Variaciones estructuradas: solo cambia la cola de los compases que repiten
            const bool vary = bar >= 2 && ! barHits.empty() && unit() < s.variation;
            const int kind = (int) pick (3);
            const int tailStart = origin + 3 * beatTicks;
            if (vary && kind == 0 && barHits.back().tick <= origin + barTicks - 2 * step)
                barHits.push_back ({ origin + barTicks - step, 0 });            // anacrusa
            if (vary && kind == 1 && barHits.size() > 2 && barHits.back().tick >= tailStart && ! barHits.back().kick)
                barHits.pop_back();                                             // silencio

            if (s.mode == experimental && closing && s.bpm <= 170.0 && barHits.back().tick <= origin + barTicks - step)
            {
                const int last = barHits.back().tick;                           // redoble de fusas
                barHits.push_back ({ last + step / 2, 0 });
            }

            // Con melodía: hay un golpe donde la melodía cambia de nota
            if (! s.guide.empty())
                for (int t = origin; t < origin + barTicks; t += beatTicks / 2)
                {
                    const int i = t / (beatTicks / 2), n = (int) s.guide.size();
                    const bool changes = t == origin || s.guide[(size_t) (i % n)] != s.guide[(size_t) ((i - 1) % n)];
                    if (changes && std::none_of (barHits.begin(), barHits.end(),
                                                 [t] (const Hit& h) { return std::abs (h.tick - t) <= step; }))
                        barHits.push_back ({ t, 0, true });
                }
            std::sort (barHits.begin(), barHits.end(), [] (const Hit& x, const Hit& y) { return x.tick < y.tick; });

            // Melodía del compás
            const int root = roots[(size_t) place];
            const int nextRoot = roots[(size_t) ((bar + 1) % std::min (4, s.bars))];
            const auto& contour = style.contours[secondIdea ? motifB : motifA];
            size_t weak = 0;

            for (size_t i = 0; i < barHits.size(); ++i)
            {
                auto& h = barHits[i];
                h.accent = h.accent || i == 0;

                if (! s.guide.empty())          // sigue la nota de tu melodía
                {
                    h.degree = h.octave ? 7 : 0;
                    continue;
                }

                h.degree = (h.accent || (s.mode == safe && h.kick)) ? root : root + contour[weak++ % contour.size()];
                if (h.octave)
                    h.degree = root + 7;
                if (vary && kind == 2 && h.tick >= tailStart && ! h.accent)
                    h.degree += 7;                                              // cola una octava arriba
                if (s.mode == experimental && answering && ! h.accent && weak % 3 == 0)
                    h.degree += 7;
            }

            // Resolución: la última nota débil se acerca por grado a la siguiente fundamental
            if (s.guide.empty() && barHits.size() > 1 && ! barHits.back().accent && (answering || closing))
                barHits.back().degree = nextRoot + (s.mode == safe || unit() < 0.6f ? 1 : -1);

            for (auto h : barHits)
            {
                h.degree = std::clamp (h.degree, -4, 11);
                hits.push_back (h);
            }
        }

        std::sort (hits.begin(), hits.end(), [] (const Hit& x, const Hit& y) { return x.tick < y.tick; });

        // Dos golpes casi encima se funden en uno (gana el kick y después el acento)
        std::vector<Hit> clean;
        for (const auto& h : hits)
        {
            if (clean.empty() || h.tick - clean.back().tick >= 3)
                clean.push_back (h);
            else if ((h.kick && ! clean.back().kick) || (h.accent && ! clean.back().accent && ! clean.back().kick))
                clean.back() = h;
        }
        hits = clean;

        // ---- Slides: siempre en los mismos lugares musicales, sin azar ----
        // 1) final de la frase  2) final de la respuesta  3) último contratiempo de cada compás
        // 4) primer contratiempo de cada compás. Slide Density decide hasta qué nivel se usa
        const int limit = style.maxShare < 0.5f ? 2 : 4;            // estilos sobrios: menos slides
        const int levelWanted = s.slides <= 0.01f ? 0 : std::min (limit, 1 + (int) (s.slides * 3.999f));

        auto canSlide = [&hits] (size_t i)
        {
            return i > 0 && hits[i].tick - hits[i - 1].tick <= 2 * beatTicks
                   && ! hits[i - 1].slide && ! (i + 1 < hits.size() && hits[i + 1].slide);
        };

        for (int level = 1; level <= levelWanted; ++level)
            for (int bar = 0; bar < s.bars; ++bar)
            {
                const bool closing = bar % 4 == 3 || bar == s.bars - 1;
                if ((level == 1 && ! closing) || (level == 2 && (closing || bar % 2 == 0)))
                    continue;

                std::vector<size_t> offbeats;
                for (size_t i = 1; i < hits.size(); ++i)
                    if (hits[i].tick / barTicks == bar && hits[i].tick % barTicks != 0)
                        offbeats.push_back (i);
                if (level == 4)
                    std::sort (offbeats.begin(), offbeats.end());
                else
                    std::reverse (offbeats.begin(), offbeats.end());

                for (size_t i : offbeats)
                    if (hits[i].slide) break;
                    else if (canSlide (i)) { hits[i].slide = true; break; }
            }

        // Destino: una segunda (intensidad baja), la quinta (media) o la octava (alta)
        const int reach = s.intensity < 0.25f ? 1 : s.intensity < 0.55f ? 4 : 7;

        // Nota real (semitonos) de cada golpe
        std::vector<int> pitches;
        for (const auto& h : hits)
        {
            if (s.guide.empty())
                pitches.push_back (pitchFor (s, h.degree));
            else
            {
                // +step: una nota anticipada toma ya la nota que viene
                const int pc = s.guide[(size_t) ((h.tick + step) / (beatTicks / 2)) % s.guide.size()];
                pitches.push_back (36 + pc - (pc > 6 ? 12 : 0) + s.octave * 12 + (h.degree >= 7 ? 12 : 0));
            }
        }

        for (size_t i = 1; i < hits.size(); ++i)
        {
            if (! hits[i].slide)
                continue;

            // Si la nota ya cambia respecto a la anterior en tu melodía, el slide va a esa nota
            const bool melodyMoves = ! s.guide.empty() && pitches[i] % 12 != pitches[i - 1] % 12;
            if (! melodyMoves)
            {
                int target;
                if (s.guide.empty())
                    target = pitchFor (s, hits[i - 1].degree + reach);
                else
                    target = pitches[i - 1] + (reach == 7 ? 12 : reach == 4 ? 7 : 5);
                pitches[i] = target > pitchFor (s, 11) + 2 ? pitches[i - 1] - 12 : target;
            }
            if (pitches[i] == pitches[i - 1])
                pitches[i] += 12;
        }

        // Slide Length: el slide entra antes (sin mover acentos ni golpes de kick)
        for (size_t i = 1; i < hits.size(); ++i)
            if (hits[i].slide && ! hits[i].accent && ! hits[i].kick && hits[i].tick % step == 0)
            {
                const int room = std::clamp ((hits[i].tick - hits[i - 1].tick - 2 * step) / step, 0, 2);
                hits[i].tick -= step * (int) std::lround (s.length * (float) room);
            }

        Pattern pattern;
        pattern.bars = s.bars;
        pattern.nextId = firstId;

        for (size_t i = 0; i < hits.size(); ++i)
        {
            const double start = hits[i].tick / (double) beatTicks;
            const double next = i + 1 < hits.size() ? hits[i + 1].tick / (double) beatTicks : pattern.beats();
            const double gap = next - start;
            const double hold = hits[i].accent ? style.maxHold : style.maxHold * 0.6;
            double length = std::max (0.125, std::min (gap * style.gate, hold));

            if (hits[i].slide)
                length = std::max (length, std::min (gap, 0.25 + s.length * 1.5));
            if (i + 1 < hits.size() && hits[i + 1].slide)
                length = gap + 0.125;                       // montada sobre la siguiente

            if (pattern.add (pitches[i], start, length) < 0)
                break;
        }
        return pattern;
    }
}
