#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff0b0809 };
    const juce::Colour red        { 0xffe8101f };
    const char* const ids[]   { "sub", "punch", "glide", "decay", "tone", "drive", "pitch", "volume" };
    const char* const names[] { "SUB", "PUNCH", "GLIDE", "DECAY", "TONE", "DRIVE", "PITCH", "VOLUME" };
}

RedKnobs::RedKnobs()
{
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::lightgrey);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, red);
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff160d0f));
    setColour (juce::ComboBox::outlineColourId, red.withAlpha (0.6f));
    setColour (juce::ComboBox::arrowColourId, red);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff160d0f));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, red);
}

void RedKnobs::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                 float position, float startAngle, float endAngle, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (8.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) / 2.0f;
    const auto centre = area.getCentre();
    const float angle = startAngle + position * (endAngle - startAngle);

    g.setColour (juce::Colour (0xff1c1718));
    g.fillEllipse (centre.x - radius + 6, centre.y - radius + 6, radius * 2 - 12, radius * 2 - 12);

    auto arc = [&] (float from, float to, juce::Colour colour)
    {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (5.0f));
    };

    arc (startAngle, endAngle, juce::Colour (0xff33161a));
    arc (startAngle, angle, red);

    g.setColour (juce::Colours::white);
    g.drawLine ({ centre.getPointOnCircumference (radius * 0.25f, angle),
                  centre.getPointOnCircumference (radius * 0.7f, angle) }, 2.5f);
}

Drill808Editor::Drill808Editor (Drill808Processor& p)
    : AudioProcessorEditor (p), drill (p), roll (p)
{
    setLookAndFeel (&look);

    for (size_t i = 0; i < (size_t) numKnobs; ++i)
    {
        knobs[i].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knobs[i].setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
        addAndMakeVisible (knobs[i]);

        labels[i].setText (names[i], juce::dontSendNotification);
        labels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (labels[i]);

        links[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            p.parameters, ids[i], knobs[i]);
        knobs[i].setTextValueSuffix (" " + p.parameters.getParameter (ids[i])->getLabel());
        knobs[i].updateText();
    }

    playButton.onClick  = [this] { drill.setPreview (! drill.isPreviewing()); };
    clearButton.onClick = [this] { roll.clear(); };

    snapBox.addItemList ({ "1/8", "1/16", "1/32", "1/8 tresillo" }, 1);
    snapBox.onChange = [this]
    {
        const double values[] { 0.5, 0.25, 0.125, 1.0 / 3.0 };
        roll.setSnap (values[juce::jlimit (0, 3, snapBox.getSelectedItemIndex())]);
    };
    snapBox.setSelectedItemIndex (1);

    for (int bars : { 1, 2, 4, 8 })
        barsBox.addItem (juce::String (bars) + (bars == 1 ? " bar" : " bars"), bars);
    barsBox.setSelectedId (p.getPattern().bars, juce::dontSendNotification);
    barsBox.onChange = [this] { roll.setBars (barsBox.getSelectedId()); };

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &clearButton, &snapBox, &barsBox, &roll })
        addAndMakeVisible (c);

    setSize (1100, 660);
    startTimerHz (30);
}

Drill808Editor::~Drill808Editor()
{
    drill.setKeyNote (-1);
    setLookAndFeel (nullptr);
}

void Drill808Editor::timerCallback()
{
    playButton.setButtonText (drill.isPreviewing() ? "STOP" : "PLAY");
    barsBox.setSelectedId (roll.refresh(), juce::dontSendNotification);
}

void Drill808Editor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (red);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (6.0f), 8.0f, 1.5f);

    g.setFont (juce::Font (juce::FontOptions (54.0f, juce::Font::bold | juce::Font::italic)));
    g.drawText ("Drill808", 24, 14, 320, 58, juce::Justification::left);
    g.setFont (juce::Font (juce::FontOptions (34.0f, juce::Font::italic)));
    g.drawText ("y1had", getWidth() - 180, 24, 150, 40, juce::Justification::right);

    g.setColour (juce::Colours::lightgrey);
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawText ("P A T T E R N   G E N E R A T O R", 30, 70, 320, 18, juce::Justification::left);
    g.drawText (juce::String::fromUTF8 ("Clic: crear o mover  \xc2\xb7  Borde derecho: alargar  \xc2\xb7  "
                                        "Clic derecho: borrar  \xc2\xb7  Rueda: subir o bajar  \xc2\xb7  "
                                        "Montar una nota sobre la siguiente: slide"),
                16, getHeight() - 30, getWidth() - 32, 20, juce::Justification::centred);
}

void Drill808Editor::resized()
{
    const int width = (getWidth() - 32) / numKnobs;

    for (int i = 0; i < numKnobs; ++i)
    {
        const auto k = (size_t) i;
        labels[k].setBounds (16 + i * width, 94, width, 18);
        knobs[k].setBounds (16 + i * width, 112, width, 90);
    }

    playButton.setBounds (16, 212, 110, 32);
    clearButton.setBounds (136, 212, 110, 32);
    snapBox.setBounds (getWidth() - 286, 212, 140, 32);
    barsBox.setBounds (getWidth() - 136, 212, 120, 32);
    roll.setBounds (16, 252, getWidth() - 32, getHeight() - 288);
}
