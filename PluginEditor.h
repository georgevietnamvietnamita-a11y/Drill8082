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
    static constexpr int numChoices = 4;
    void timerCallback() override;
    void applyStyle();
    void generatePattern();
    void undo();
    void updateSlides();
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drill808Editor)
};
