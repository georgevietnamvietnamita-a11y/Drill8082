#pragma once
#include <algorithm>
#include <array>
#include <complex>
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
        double bpm = 0.0;
        std::vector<int> guide;           // nota base (0 = C ... 11 = B) de cada corchea
        bool found = false;
    };

    inline void fft (std::vector<std::complex<double>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const auto wl = std::polar (1.0, -2 * pi / (double) len);
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> w (1.0);
                for (size_t k = 0; k < len / 2; ++k, w *= wl)
                {
                    const auto u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                }
            }
        }
    }

    struct Peak { double note, magnitude; };    // nota MIDI con decimales

    // Supone un loop que empieza en el tiempo 1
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
        if (seconds < 0.8 || projectBpm <= 0)
            return result;

        // Duración: si el loop dura compases exactos cerca del tempo del proyecto, se usa su tempo
        result.bpm = projectBpm;
        for (int bars : { 1, 2, 4, 8, 16, 32 })
        {
            const double bpm = bars * 240.0 / seconds;
            if (std::abs (bpm / projectBpm - 1.0) < 0.06)
                result.bpm = bpm;
        }
        const double slot = sr * 30.0 / result.bpm;          // una corchea en muestras
        const int slots = std::min (256, std::max (1, (int) std::lround ((double) d.size() / slot)));
        result.bars = std::max (1, (slots + 7) / 8);

        constexpr int size = 8192;
        std::vector<std::vector<Peak>> peaks ((size_t) slots);
        double tuneX = 0, tuneY = 0;
        std::vector<double> level ((size_t) slots, 0.0);

        for (int s = 0; s < slots; ++s)
        {
            const int centre = (int) ((s + 0.55) * slot);
            const int length = std::min (size, std::max (3000, (int) slot));
            std::vector<std::complex<double>> a (size, 0.0);
            for (int i = 0; i < length; ++i)
            {
                const int at = centre - length / 2 + i;
                if (at >= 0 && at < (int) d.size())
                {
                    a[(size_t) i] = d[(size_t) at] * (0.5 - 0.5 * std::cos (2 * pi * i / (length - 1)));
                    level[(size_t) s] += std::abs (d[(size_t) at]);
                }
            }
            fft (a);

            std::vector<double> m (size / 2);
            double top = 0;
            for (size_t i = 0; i < m.size(); ++i)
                top = std::max (top, m[i] = std::abs (a[i]));

            for (size_t i = 2; i + 2 < m.size(); ++i)
                if (m[i] > 0.06 * top && m[i] > m[i - 1] && m[i] >= m[i + 1] && top > 1e-3)
                {
                    const double l = std::log (m[i - 1] + 1e-12), c = std::log (m[i] + 1e-12), r = std::log (m[i + 1] + 1e-12);
                    const double shift = (l - 2 * c + r) != 0 ? 0.5 * (l - r) / (l - 2 * c + r) : 0.0;
                    const double hz = (i + shift) * sr / size;
                    if (hz < 50 || hz > 4000)
                        continue;
                    const double note = 69 + 12 * std::log2 (hz / 440.0);
                    peaks[(size_t) s].push_back ({ note, m[i] });
                    tuneX += m[i] * std::cos (2 * pi * note);
                    tuneY += m[i] * std::sin (2 * pi * note);
                }
        }

        const double tuning = std::atan2 (tuneY, tuneX) / (2 * pi);   // samples afinados "raro"
        const double loudest = *std::max_element (level.begin(), level.end());
        std::array<double, 12> chroma {};
        std::vector<int> notes ((size_t) slots, -1);

        for (int s = 0; s < slots; ++s)
        {
            if (level[(size_t) s] < 0.04 * loudest || peaks[(size_t) s].empty())
                continue;

            auto peakNear = [&] (double note)
            {
                double best = 0;
                for (const auto& p : peaks[(size_t) s])
                    if (std::abs (p.note - tuning - note) < 0.55)
                        best = std::max (best, p.magnitude);
                return best;
            };

            double top = 0;
            for (const auto& p : peaks[(size_t) s])
                top = std::max (top, p.magnitude);

            std::array<double, 97> salience {};
            double strongest = 0;
            static const double harmonic[] { 0, 12, 19.02, 24, 27.86 };
            for (int n = 33; n <= 96; ++n)
            {
                const double fundamental = peakNear (n);
                if (fundamental < 0.18 * top)
                    continue;
                double sum = 0, weight = 1;
                for (double h : harmonic)
                {
                    sum += weight * peakNear (n + h);
                    weight *= 0.7;
                }
                salience[(size_t) n] = sum;
                strongest = std::max (strongest, sum);
            }

            for (int n = 33; n <= 96; ++n)
                if (strongest > 0 && salience[(size_t) n] > 0.4 * strongest)
                {
                    chroma[(size_t) (n % 12)] += salience[(size_t) n];
                    if (notes[(size_t) s] < 0)
                        notes[(size_t) s] = n;       // la más grave de las fuertes: bajo o melodía
                }
        }

        int first = -1;
        for (int n : notes)
            if (n >= 0) { first = n % 12; break; }
        if (first < 0)
            return result;

        int previous = first;
        for (int n : notes)
            result.guide.push_back (previous = (n >= 0 ? n % 12 : previous));
        result.found = true;

        double peak = 0;
        for (double c : chroma)
            peak = std::max (peak, c);
        std::array<int, 12> counts {};
        for (size_t i = 0; i < 12; ++i)
            counts[i] = chroma[i] > 0.08 * peak ? (int) std::lround (100 * chroma[i] / peak) : 0;
        result.key = tools::detectKey (counts);

        if (result.key.found)            // menor y relativa mayor: manda la nota inicial
        {
            if (! result.key.minor && first == (result.key.root + 9) % 12)
                result.key = { first, true, true };
            else if (result.key.minor && first == (result.key.root + 3) % 12)
                result.key = { first, false, true };
        }
        return result;
    }
}
