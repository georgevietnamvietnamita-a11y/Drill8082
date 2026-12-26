#pragma once
#include <array>
#include "PianoRoll.h"

// Aspecto Drill808: perillas, botones y listas en negro y rojo
class DrillLook : public juce::LookAndFeel_V4
{
public:
    DrillLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float position, float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int height) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

// Botón que permite arrastrar el patrón como archivo MIDI hasta FL Studio
class MidiDragButton : public juce::TextButton
{
public:
    MidiDragButton() : juce::TextButton ("DRAG MIDI") {}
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

// Lista SLIDE PATTERNS (AUTO)
class SlideList : public juce::Component
{
public:
    std::function<void (int)> choose;
    void setSelected (int index)    { if (index != selected) { selected = index; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (choose)
            choose (juce::jlimit (0, 7, e.y * 8 / juce::jmax (1, getHeight())));
    }

private:
    int selected = 0;
};

// Toda la interfaz, dibujada a 1346 x 758 como la imagen de referencia
class Drill808Panel : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      private juce::Timer
{
public:
    static constexpr int designWidth = 1346, designHeight = 758;

    explicit Drill808Panel (Drill808Processor&);
    ~Drill808Panel() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;

private:
    static constexpr int numKnobs = 15;
    static constexpr int numChoices = 6;     // estilo, tono, escala, octava, modo, sonido
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void applyStyle();
    void applySound();
    void setValue (const char* id, float value);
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
    void showSettings (bool);
    void chooseFile (bool melody);
    void useSample (const juce::File&);
    void useMelody (const juce::File&);
    void removeSample();
    void showMessage (const juce::String&);

    struct Drawer : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            g.setColour (juce::Colour (0xf8140c0e));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 9.0f);
            g.setColour (juce::Colour (0xffe8101f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 9.0f, 1.5f);
            g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
            const char* const names[] { "DRIVE", "PITCH", "VOLUME" };
            for (int i = 0; i < 3; ++i)
                g.drawText (names[i], 18 + i * 100, 8, 84, 18, juce::Justification::centred);
        }
    };

    Drawer drawer;
    Drill808Processor& drill;
    juce::Image headerArt, badgeArt;

    std::array<juce::Slider, numKnobs> knobs;
    std::array<std::unique_ptr<Attachment>, numKnobs> links;
    std::array<juce::ComboBox, numChoices> choices;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, numChoices> choiceLinks;
    std::array<juce::TextButton, 3> modeButtons;

    PianoRoll roll;
    SlideList slideList;
    juce::ComboBox snapBox, barsBox;
    juce::TextButton playButton { "PLAY" }, undoButton { "UNDO" }, clearButton { "CLEAR" },
                     randomButton { "RANDOMIZE" }, kickButton { "KICK" }, saveButton { "SAVE MIDI" },
                     detectButton { "AUTO DETECT" }, generateButton { "GENERATE PATTERN" },
                     quantizeButton { "APLICAR" }, previousStyle { "<" }, nextStyle { ">" },
                     gearButton { "" };
    MidiDragButton dragButton;
    juce::TextButton load808Button { "LOAD 808" }, synthButton { "SYNTH" },
                     melodyButton { "LOAD MELODY" }, noMelodyButton { "X" };
    juce::ComboBox rootBox;
    juce::Label status;
    std::vector<Pattern> history;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
    int messageTime = 0;
    bool settingsOpen = false;
    int dragZone = 0;          // 0 nada, 1 melodia, 2 sonido 808

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drill808Panel)
};

// La ventana: escala la interfaz y permite cambiar su tamaño
class Drill808Editor : public juce::AudioProcessorEditor
{
public:
    explicit Drill808Editor (Drill808Processor&);
    ~Drill808Editor() override;
    void resized() override;

private:
    DrillLook look;
    std::unique_ptr<Drill808Panel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drill808Editor)
};
