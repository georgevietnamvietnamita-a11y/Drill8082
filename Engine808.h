#pragma once
#include <algorithm>
#include <cmath>

// Motor de sonido 808 (una voz, con slides). No depende de JUCE.
class Engine808
{
public:
    struct Settings
    {
        float sub = 1.0f, punch = 0.7f, tone = 0.5f, drive = 0.3f;   // 0 a 1
        float glideMs = 80.0f;        // duración del slide
        float decaySeconds = 1.5f;    // cuánto tarda en apagarse
        float pitch = 0.0f;           // semitonos
        float volumeDb = -6.0f;
    };

    void prepare (double newSampleRate)
    {
        rate = newSampleRate;
        heldCount = 0;
        amp = lowpass = punchAmount = 0.0f;
        phase = 0.0;
        attacking = gate = false;
        snap = true;
    }

    void setSettings (const Settings& s) { target = s; }

    // Si una nota empieza antes de soltar la anterior, hay SLIDE
    void noteOn (int note, float velocity)
    {
        const bool slide = heldCount > 0;
        remove (note);
        if (heldCount == maxHeld)
            remove (held[0]);
        held[heldCount++] = note;

        if (slide)
        {
            glideTo (note);
            return;
        }

        if (amp < 0.001f)
            phase = 0.0;

        currentNote = targetNote = (float) note;
        glideSamples = 0;
        level = velocity;
        attacking = gate = true;
        punchAmount = 1.0f;
    }

    void noteOff (int note)
    {
        const bool wasSounding = heldCount > 0 && held[heldCount - 1] == note;
        remove (note);

        if (heldCount == 0)
            gate = false;
        else if (wasSounding)
            glideTo (held[heldCount - 1]);   // regresa a la nota que sigue pulsada
    }

    void allNotesOff() { heldCount = 0; gate = false; }

    float nextSample()
    {
        smooth();

        if (glideSamples > 0)
        {
            currentNote += glideStep;
            if (--glideSamples == 0)
                currentNote = targetNote;
        }

        // Envolvente de volumen
        if (! gate)
            amp *= coefficient (0.03);
        else if (attacking)
        {
            amp += (float) (1.0 / (0.003 * rate));
            if (amp >= 1.0f) { amp = 1.0f; attacking = false; }
        }
        else
            amp *= coefficient (now.decaySeconds / 6.9);   // cae 60 dB

        punchAmount *= coefficient (0.025);

        const double semitones = currentNote + now.pitch + 24.0f * now.punch * punchAmount;
        const double hz = 440.0 * std::pow (2.0, (semitones - 69.0) / 12.0);
        phase += twoPi * std::min (hz, rate * 0.45) / rate;
        if (phase >= twoPi)
            phase -= twoPi;

        const float sine = (float) std::sin (phase);

        // Saturación / distorsión
        const float gain = 1.0f + now.drive * 14.0f + now.tone * 3.0f;
        const float driven = std::tanh (gain * sine) / std::tanh (gain);

        // TONE: filtro que abre o cierra el brillo
        const float cutoff = 100.0f * std::pow (80.0f, now.tone);
        lowpass += (1.0f - (float) std::exp (-twoPi * cutoff / rate)) * (driven - lowpass);

        // SUB: cuánto grave limpio frente a armónicos
        const float clean = 0.75f * now.sub;
        const float mixed = lowpass * (1.0f - clean) + sine * clean;

        const float volume = std::pow (10.0f, now.volumeDb / 20.0f);
        return mixed * amp * level * volume;
    }

private:
    static constexpr double twoPi = 6.283185307179586;
    static constexpr int maxHeld = 16;

    float coefficient (double seconds) const { return (float) std::exp (-1.0 / (seconds * rate)); }

    void remove (int note)
    {
        heldCount = (int) (std::remove (held, held + heldCount, note) - held);
    }

    void glideTo (int note)
    {
        targetNote = (float) note;
        glideSamples = std::max (1, (int) (target.glideMs * 0.001 * rate));
        glideStep = (targetNote - currentNote) / (float) glideSamples;
    }

    // Suaviza los cambios de las perillas para que no hagan "clics"
    void smooth()
    {
        const float k = snap ? 1.0f : (float) (1.0 / (0.01 * rate));
        snap = false;
        auto follow = [k] (float& value, float goal) { value += k * (goal - value); };
        follow (now.sub, target.sub);
        follow (now.punch, target.punch);
        follow (now.tone, target.tone);
        follow (now.drive, target.drive);
        follow (now.pitch, target.pitch);
        follow (now.volumeDb, target.volumeDb);
        now.decaySeconds = target.decaySeconds;
    }

    Settings target, now;
    double rate = 44100.0, phase = 0.0;
    int held[maxHeld] {};
    int heldCount = 0, glideSamples = 0;
    float currentNote = 36.0f, targetNote = 36.0f, glideStep = 0.0f;
    float amp = 0.0f, level = 0.0f, lowpass = 0.0f, punchAmount = 0.0f;
    bool attacking = false, gate = false, snap = true;
};
