#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "PatternTools.h"

// Análisis de audio: afinación de un 808 y notas de una melodía
namespace analysis
{
    constexpr double pi = 3.14159265358979323846;

    // Nota (MIDI, con decimales) de un 808, por autocorrelación. Devuelve -1 si no hay tono claro
    inline float detectPitch (const std::vector<float>& x, double rate)
    {
        const int step = std::max (1, (int) (rate / 8000.0));
        std::vector<float> d;
        for (size_t i = 0; i + (size_t) step <= x.size() && d.size() < 12000; i += (size_t) step)
        {
            float sum = 0;
            for (int k = 0; k < step; ++k)
                sum += x[i + (size_t) k];
            d.push_back (sum / (float) step);
        }
        const double sr = rate / step;
        const int skip = std::min ((int) (sr * 0.08), (int) d.size() / 4);   // salta el golpe inicial
        const int low = (int) (sr / 250.0), high = (int) (sr / 25.0) + 1;
        const int window = std::min ((int) d.size() - skip - high - 1, (int) (sr * 0.5));
        if (window < high)
            return -1.0f;

        std::vector<double> score ((size_t) high + 1, 0.0);
        double best = 0.0;
        for (int lag = low; lag <= high; ++lag)
        {
            double ab = 0, aa = 0, bb = 0;
            for (int i = skip; i < skip + window; ++i)
            {
                const double a = d[(size_t) i], b = d[(size_t) (i + lag)];
                ab += a * b; aa += a * a; bb += b * b;
            }
            score[(size_t) lag] = aa * bb > 0 ? ab / std::sqrt (aa * bb) : 0.0;
            best = std::max (best, score[(size_t) lag]);
        }
        if (best < 0.5)
            return -1.0f;

        for (int lag = low + 1; lag < high; ++lag)      // el primer pico fuerte es el periodo
        {
            const double p = score[(size_t) lag - 1], c = score[(size_t) lag], n = score[(size_t) lag + 1];
            if (c >= 0.9 * best && c >= p && c >= n)
            {
                const double shift = (p - 2 * c + n) != 0 ? 0.5 * (p - n) / (p - 2 * c + n) : 0.0;
                return (float) (69.0 + 12.0 * std::log2 (sr / (lag + shift) / 440.0));
            }
        }
        return -1.0f;
    }

    struct Melody
    {
        tools::Key key;
        int bars = 0;
        double bpm = 0.0;                 // tempo deducido de la duración del loop
        std::vector<int> guide;           // nota base (0 = C ... 11 = B) de cada medio compás
    };

    // Supone un loop limpio: empieza en el tiempo 1 y dura compases enteros
    inline Melody analyzeMelody (const std::vector<float>& x, double rate, double projectBpm)
    {
        Melody result;
        const int step = std::max (1, (int) std::lround (rate / 11025.0));
        std::vector<float> d;
        for (size_t i = 0; i + (size_t) step <= x.size(); i += (size_t) step)
        {
            float sum = 0;
            for (int k = 0; k < step; ++k)
                sum += x[i + (size_t) k];
            d.push_back (sum / (float) step);
        }
        const double sr = rate / step, seconds = (double) d.size() / sr;
        if (seconds < 1.0)
            return result;

        double closest = 1e9;
        for (int bars : { 1, 2, 4, 8, 16, 32 })
        {
            const double bpm = bars * 240.0 / seconds;
            const double distance = std::abs (std::log2 (bpm / projectBpm));
            if (distance < closest)
            {
                closest = distance;
                result.bars = bars;
                result.bpm = bpm;
            }
        }

        constexpr int size = 4096, lowNote = 36, highNote = 88;
        const int segments = result.bars * 2;
        const double segmentLength = (double) d.size() / segments;
        std::vector<std::array<double, 12>> all ((size_t) segments), bass ((size_t) segments);

        for (int s = 0; s < segments; ++s)
        {
            all[(size_t) s].fill (0);
            bass[(size_t) s].fill (0);
            const int from = (int) (s * segmentLength), to = (int) ((s + 1) * segmentLength);

            for (int start = from; start < to; start += size / 2)
            {
                const int length = std::min (size, to - start);
                if (length < size / 4)
                    break;
                std::array<double, highNote - lowNote + 1> magnitude {};
                for (int note = lowNote; note <= highNote; ++note)      // Goertzel por nota
                {
                    const double w = 2 * pi * 440.0 * std::pow (2.0, (note - 69) / 12.0) / sr;
                    const double k = 2 * std::cos (w);
                    double s1 = 0, s2 = 0;
                    for (int i = 0; i < length; ++i)
                    {
                        const double hann = 0.5 - 0.5 * std::cos (2 * pi * i / (length - 1));
                        const double s0 = d[(size_t) (start + i)] * hann + k * s1 - s2;
                        s2 = s1;
                        s1 = s0;
                    }
                    magnitude[(size_t) (note - lowNote)] = std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - k * s1 * s2)) / size;
                }
                for (size_t n = 1; n + 1 < magnitude.size(); ++n)       // solo picos
                    if (magnitude[n] > magnitude[n - 1] && magnitude[n] >= magnitude[n + 1])
                    {
                        const int note = lowNote + (int) n;
                        all[(size_t) s][(size_t) (note % 12)] += magnitude[n];
                        bass[(size_t) s][(size_t) (note % 12)] += magnitude[n] * std::pow (0.94, note - lowNote);
                    }
            }
        }

        std::array<double, 12> total {};
        double peak = 0;
        for (const auto& segment : all)
            for (size_t i = 0; i < 12; ++i)
                peak = std::max (peak, total[i] += segment[i]);
        if (peak <= 1e-6)
            return result;

        std::array<int, 12> counts {};
        for (size_t i = 0; i < 12; ++i)
            counts[i] = total[i] > 0.12 * peak ? (int) std::lround (100 * total[i] / peak) : 0;
        result.key = tools::detectKey (counts);
        if (! result.key.found)
            return result;

        static const int minorSteps[] { 0, 2, 3, 5, 7, 8, 10 }, majorSteps[] { 0, 2, 4, 5, 7, 9, 11 };
        int previous = result.key.root;
        for (const auto& segment : bass)            // la base de cada tramo, dentro de la escala
        {
            double best = 0;
            int chosen = previous;
            for (int step7 = 0; step7 < 7; ++step7)
            {
                const int pc = (result.key.root + (result.key.minor ? minorSteps : majorSteps)[step7]) % 12;
                if (segment[(size_t) pc] > best)
                {
                    best = segment[(size_t) pc];
                    chosen = pc;
                }
            }
            result.guide.push_back (previous = chosen);
        }

        // Menor y relativa mayor usan las mismas notas: manda la nota con la que empieza el loop
        const int first = result.guide.front();
        if (! result.key.minor && first == (result.key.root + 9) % 12)
            result.key = { first, true, true };
        else if (result.key.minor && first == (result.key.root + 3) % 12)
            result.key = { first, false, true };
        return result;
    }
}
