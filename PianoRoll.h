#pragma once
#include "PluginProcessor.h"

// El piano roll: dibuja las notas y permite editarlas con el ratón
class PianoRoll : public juce::Component
{
public:
    explicit PianoRoll (Drill808Processor& p) : drill (p), pattern (p.getPattern()),
                                                seen (p.getPatternVersion()) {}

    void setSnap (double beats)     { snap = beats; repaint(); }
    double getSnap() const          { return snap; }
    void setBars (int bars)         { pattern.bars = bars; commit(); }
    void clear()                    { pattern.count = 0; dragged = -1; commit(); }

    Pattern current() const         { return pattern; }

    // Sustituye el patrón (generador o deshacer) y lo deja a la vista
    void load (const Pattern& next)
    {
        const unsigned id = juce::jmax (pattern.nextId, next.nextId);
        pattern = next;
        pattern.nextId = id;
        dragged = -1;

        if (pattern.count > 0)
        {
            int low = 127, high = 0;
            for (int i = 0; i < pattern.count; ++i)
            {
                low = juce::jmin (low, pattern.notes[(size_t) i].pitch);
                high = juce::jmax (high, pattern.notes[(size_t) i].pitch);
            }
            lowPitch = juce::jlimit (12, 72, (low + high) / 2 - rows / 2);
        }
        commit();
    }

    // Se llama 30 veces por segundo: recoge cambios y mueve el cursor
    int refresh()
    {
        if (seen != drill.getPatternVersion())
        {
            seen = drill.getPatternVersion();
            pattern = drill.getPattern();
            dragged = -1;
        }
        repaint();
        return pattern.bars;
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour red { 0xffe8101f };
        g.fillAll (juce::Colour (0xff0c090a));

        for (int row = 0; row < rows; ++row)
        {
            const int pitch = topPitch() - row;
            const bool black = juce::MidiMessage::isMidiNoteBlack (pitch);
            const float y = yFor (pitch), h = rowHeight();

            g.setColour (juce::Colour (black ? 0xff0e0b0c : 0xff161213));
            g.fillRect ((float) keyWidth, y, gridWidth(), h - 1.0f);
            if (pitch % 12 == 0)
            {
                g.setColour (red.withAlpha (0.07f));
                g.fillRect ((float) keyWidth, y, gridWidth(), h - 1.0f);
            }

            g.setColour (juce::Colour (0xffb4b0b1));                    // tecla blanca
            g.fillRect (2.0f, y, 60.0f, black ? h : h - 1.0f);
            if (black)
            {
                g.setColour (juce::Colour (0xff0a0809));                // tecla negra
                g.fillRoundedRectangle (2.0f, y, 38.0f, h - 1.0f, 2.0f);
            }
            if (pitch % 12 == 0)   // FL Studio llama C3 a la nota 36
            {
                g.setColour (juce::Colour (0xff8a0f16));
                g.fillRect (2.0f, y, 56.0f, h - 1.0f);
                g.setColour (juce::Colours::white);
                g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
                g.drawText ("C" + juce::String (pitch / 12), 66, (int) y, 30, (int) h, juce::Justification::centredLeft);
            }
        }

        for (int i = 0; i * snap <= pattern.beats() + 0.001; ++i)
        {
            const double beat = i * snap;
            const bool bar  = std::abs (std::remainder (beat, 4.0)) < 0.001;
            const bool main = std::abs (std::remainder (beat, 1.0)) < 0.001;
            g.setColour (juce::Colour (bar ? 0xff8a8486 : main ? 0xff3d3436 : 0xff221c1e));
            g.fillRect (xFor (beat), (float) (bar || main ? 10 : ruler), 1.0f, (float) getHeight());
        }

        g.setColour (juce::Colours::white);                             // regla: compás.negra
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        const int every = pattern.bars > 4 ? 4 : 1;
        for (int beat = 0; beat < (int) pattern.beats(); beat += every)
            g.drawText (juce::String (beat / 4 + 1) + "." + juce::String (beat % 4 + 1),
                        (int) xFor (beat) + 5, 8, 40, 18, juce::Justification::centredLeft);

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (keyWidth, 0, getWidth() - keyWidth, getHeight());

        const double glide = drill.parameters.getRawParameterValue ("glide")->load()
                             * drill.getTempo() / 60000.0;

        for (int i = 0; i < pattern.count; ++i)
        {
            const auto& n = pattern.notes[(size_t) i];
            g.setColour (red.withAlpha (0.25f));                        // brillo neón
            g.fillRoundedRectangle (boundsOf (n).expanded (1.5f, 1.0f), 4.0f);
            g.setColour (red);
            g.fillRoundedRectangle (boundsOf (n).reduced (0.5f, 1.0f), 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.fillRect (boundsOf (n).removeFromRight (3.0f).reduced (0.0f, 3.0f));
        }

        // Curvas de slide: una nota empieza mientras otra sigue sonando
        for (int i = 0; i < pattern.count; ++i)
        {
            const auto& to = pattern.notes[(size_t) i];
            const Note* from = nullptr;

            for (int j = 0; j < pattern.count; ++j)
            {
                const auto& n = pattern.notes[(size_t) j];
                if (n.start < to.start && n.start + n.length > to.start + 0.0001
                    && (from == nullptr || n.start > from->start))
                    from = &n;
            }

            if (from == nullptr)
                continue;

            drawSlide (g, to.start, from->pitch, to.pitch, glide);

            // Si la nota de arriba termina antes, el sonido regresa
            if (to.start + to.length < from->start + from->length)
                drawSlide (g, to.start + to.length, to.pitch, from->pitch, glide);
        }

        if (const double position = drill.getPlayPosition(); position >= 0.0)
        {
            g.setColour (juce::Colours::white);
            g.fillRect (xFor (position), 0.0f, 1.5f, (float) getHeight());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = -1;

        if (e.y < ruler)
            return;

        if (e.x < keyWidth)
        {
            drill.setKeyNote (pitchAt (e.position.y));
            return;
        }

        const int hit = noteAt (e.position);

        if (e.mods.isPopupMenu())
        {
            if (hit >= 0) { pattern.remove (hit); commit(); }
            return;
        }

        if (hit >= 0)
        {
            const auto area = boundsOf (pattern.notes[(size_t) hit]);
            resizing = e.position.x > area.getRight() - juce::jmin (8.0f, area.getWidth() / 3.0f);
            dragged = hit;
            grabOffset = beatAt (e.position.x) - pattern.notes[(size_t) hit].start;
        }
        else
        {
            const double start = std::floor (beatAt (e.position.x) / snap + 0.0001) * snap;
            const double length = juce::jmin (lastLength, pattern.beats() - start);
            dragged = pattern.add (pitchAt (e.position.y), start, length);
            resizing = false;
            grabOffset = beatAt (e.position.x) - start;
            commit();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.x < keyWidth && dragged < 0)
        {
            drill.setKeyNote (pitchAt (e.position.y));
            return;
        }

        if (dragged < 0 || ! e.mouseWasDraggedSinceMouseDown())
            return;

        auto& n = pattern.notes[(size_t) dragged];

        if (resizing)
        {
            const double end = snapped (beatAt (e.position.x));
            n.length = juce::jlimit (snap, juce::jmax (snap, pattern.beats() - n.start), end - n.start);
            lastLength = n.length;
        }
        else
        {
            n.start = juce::jlimit (0.0, juce::jmax (0.0, pattern.beats() - n.length),
                                    snapped (beatAt (e.position.x) - grabOffset));
            n.pitch = pitchAt (e.position.y);
        }
        commit();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        drill.setKeyNote (-1);
        dragged = -1;
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        lowPitch = juce::jlimit (12, 72, lowPitch + (wheel.deltaY > 0 ? 2 : -2));
        repaint();
    }

private:
    static constexpr int rows = 21, keyWidth = 100, ruler = 30;

    int topPitch() const            { return lowPitch + rows - 1; }
    float rowHeight() const         { return (float) (getHeight() - ruler) / (float) rows; }
    float gridWidth() const         { return (float) (getWidth() - keyWidth); }
    float xFor (double beat) const  { return (float) keyWidth + (float) (beat / pattern.beats()) * gridWidth(); }
    double snapped (double b) const { return std::round (b / snap) * snap; }
    float yFor (int pitch) const    { return (float) ruler + (float) (topPitch() - pitch) * rowHeight(); }

    double beatAt (float x) const
    {
        return juce::jlimit (0.0, pattern.beats() - 0.001,
                             (double) ((x - (float) keyWidth) / gridWidth()) * pattern.beats());
    }

    int pitchAt (float y) const
    {
        return juce::jlimit (lowPitch, topPitch(), topPitch() - (int) ((y - (float) ruler) / rowHeight()));
    }

    juce::Rectangle<float> boundsOf (const Note& n) const
    {
        return { xFor (n.start), yFor (n.pitch), xFor (n.start + n.length) - xFor (n.start), rowHeight() };
    }

    int noteAt (juce::Point<float> point) const
    {
        for (int i = pattern.count; --i >= 0;)
            if (pattern.notes[(size_t) i].start < pattern.beats()
                && boundsOf (pattern.notes[(size_t) i]).contains (point))
                return i;
        return -1;
    }

    void drawSlide (juce::Graphics& g, double beat, int fromPitch, int toPitch, double glide)
    {
        const float x1 = xFor (beat), x2 = xFor (beat + glide);
        const float y1 = yFor (fromPitch) + rowHeight() / 2.0f, y2 = yFor (toPitch) + rowHeight() / 2.0f;
        juce::Path path;
        path.startNewSubPath (x1, y1);
        path.cubicTo ((x1 + x2) / 2.0f, y1, (x1 + x2) / 2.0f, y2, x2, y2);
        g.setColour (juce::Colour (0xffff3440));
        g.strokePath (path, juce::PathStrokeType (2.0f));
    }

    void commit()
    {
        drill.setPattern (pattern);
        seen = drill.getPatternVersion();
        repaint();
    }

    Drill808Processor& drill;
    Pattern pattern;
    int seen = 0, dragged = -1, lowPitch = 29;
    bool resizing = false;
    double snap = 0.25, lastLength = 0.5, grabOffset = 0.0;
};
