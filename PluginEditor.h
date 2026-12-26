#pragma once
#include <array>
#include "PianoRoll.h"

// Aspecto de las perillas: negras con arco rojo
class RedKnobs : public juce::LookAndFeel_V4
{
public:
    RedKnobs();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float position, float startAngle, float endAngle,
                           juce::Slider&) override;
};

// Botón que permite arrastrar el patrón como archivo MIDI hasta FL Studio
class MidiDragButton : public juce::TextButton
{
public:
    MidiDragButton() : juce::TextButton ("ARRASTRAR MIDI") {}
    std::function<juce::File()> makeFile;

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6 || ! makeFile)
            return;

        const auto file = makeFile();
        if (file.existsAsFile())
        {
            dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        dragging = false;
        juce::TextButton::mouseUp (e);
    }

private:
    bool dragging = false;
};

// La ventana del plugin. Sigue siendo provisional hasta la etapa 6.
class Drill808Editor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit Drill808Editor (Drill808Processor&);
    ~Drill808Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int numKnobs = 13;      // 8 de sonido + 5 del generador
    static constexpr int numChoices = 5;
    void timerCallback() override;
    void applyStyle();
    void generatePattern();
    void undo();
    void updateSlides();
    void toggleKick();
    std::vector<int> storedKick() const;
    void randomize();
    void quantizeNotes();
    void toggleDetect();
    bool writeMidi (const juce::File&) const;
    juce::File temporaryMidi() const;
    void saveMidi();
    bool isUnedited() const;

    Drill808Processor& drill;

    RedKnobs look;
    std::array<juce::Slider, numKnobs> knobs;
    std::array<juce::Label, numKnobs> labels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> links;
    PianoRoll roll;
    juce::TextButton playButton { "PLAY" }, clearButton { "BORRAR" };
    juce::ComboBox snapBox, barsBox;
    juce::TextButton generateButton { "GENERATE PATTERN" }, undoButton { "DESHACER" };
    std::array<juce::ComboBox, numChoices> choices;      // estilo, tono, escala, octava
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, numChoices> choiceLinks;
    std::vector<Pattern> history;
    juce::Label status;
    juce::TextButton kickButton { "CAPTURAR KICK" };
    juce::TextButton quantizeButton { "QUANTIZE" }, randomButton { "RANDOMIZE" },
                     detectButton { "AUTO DETECT" }, saveButton { "GUARDAR .MID" };
    MidiDragButton dragButton;
    std::array<juce::Slider, 2> feel;          // humanize y velocity
    std::array<juce::Label, 2> feelLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 2> feelLinks;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
    int messageTime = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drill808Editor)
};
