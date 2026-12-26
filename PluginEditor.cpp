#include "PluginEditor.h"
#include "Generator.h"

namespace
{
    const juce::Colour background { 0xff0b0809 };
    const juce::Colour red        { 0xffe8101f };
    const char* const ids[]   { "sub", "punch", "glide", "decay", "tone", "drive", "pitch", "volume",
                                "density", "variation", "slides", "intensity", "slidelen" };
    const char* const names[] { "SUB", "PUNCH", "GLIDE", "DECAY", "TONE", "DRIVE", "PITCH", "VOLUME",
                                "DENSITY", "VARIATION", "SLIDE DENSITY", "SLIDE INTENS.", "SLIDE LENGTH" };
    const char* const choiceIds[] { "style", "key", "scale", "octave", "mode" };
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

    for (size_t i = 0; i < (size_t) numChoices; ++i)
    {
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (p.parameters.getParameter (choiceIds[i]));
        choices[i].addItemList (parameter->choices, 1);
        choiceLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            p.parameters, choiceIds[i], choices[i]);
        addAndMakeVisible (choices[i]);
    }

    if (! p.parameters.state.hasProperty ("appliedStyle"))
        p.parameters.state.setProperty ("appliedStyle", choices[0].getSelectedItemIndex(), nullptr);

    kickButton.onClick     = [this] { toggleKick(); };
    quantizeButton.onClick = [this] { quantizeNotes(); };
    randomButton.onClick   = [this] { randomize(); };
    detectButton.onClick   = [this] { toggleDetect(); };
    saveButton.onClick     = [this] { saveMidi(); };
    dragButton.makeFile    = [this] { return temporaryMidi(); };

    const char* const feelIds[] { "humanize", "velocity" };
    const char* const feelNames[] { "HUMANIZE", "VELOCITY" };
    for (size_t i = 0; i < 2; ++i)
    {
        feel[i].setSliderStyle (juce::Slider::LinearHorizontal);
        feel[i].setTextBoxStyle (juce::Slider::TextBoxRight, false, 54, 24);
        feel[i].setColour (juce::Slider::trackColourId, red);
        feel[i].setColour (juce::Slider::thumbColourId, juce::Colours::white);
        feelLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            p.parameters, feelIds[i], feel[i]);
        feel[i].setTextValueSuffix (" %");
        feel[i].updateText();
        feelLabels[i].setText (feelNames[i], juce::dontSendNotification);
        addAndMakeVisible (feel[i]);
        addAndMakeVisible (feelLabels[i]);
    }

    for (auto* c : std::initializer_list<juce::Component*> { &quantizeButton, &randomButton, &detectButton,
                                                            &saveButton, &dragButton })
        addAndMakeVisible (c);
    addAndMakeVisible (kickButton);

    status.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (status);

    choices[0].onChange    = [this] { applyStyle(); };
    generateButton.onClick = [this] { generatePattern(); };
    undoButton.onClick     = [this] { undo(); };
    clearButton.onClick    = [this] { history.push_back (roll.current()); roll.clear(); };

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &clearButton, &undoButton,
                                                            &generateButton, &snapBox, &barsBox, &roll })
        addAndMakeVisible (c);

    setSize (1100, 730);
    startTimerHz (30);
}

Drill808Editor::~Drill808Editor()
{
    drill.keyListening = false;
    if (drill.kickCapture.load())
        toggleKick();
    drill.setKeyNote (-1);
    setLookAndFeel (nullptr);
}

// Al elegir otro preset se cargan sus valores de partida (luego puedes cambiarlos)
void Drill808Editor::applyStyle()
{
    const int index = choices[0].getSelectedItemIndex();
    if (index < 0 || index == (int) drill.parameters.state.getProperty ("appliedStyle", -1))
        return;

    drill.parameters.state.setProperty ("appliedStyle", index, nullptr);
    const auto& style = gen::styles()[(size_t) index];

    auto set = [this] (const char* id, float value)
    {
        auto* parameter = drill.parameters.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    set ("density", style.density);
    set ("variation", style.variation);
    set ("slides", style.slides);
    set ("intensity", style.intensity);
    set ("slidelen", style.length);
    set ("glide", style.glideMs);
}

void Drill808Editor::generatePattern()
{
    auto get = [this] (const char* id) { return drill.parameters.getRawParameterValue (id)->load(); };

    gen::Settings s;
    s.style     = (int) get ("style");
    s.key       = (int) get ("key");
    s.minor     = (int) get ("scale") == 0;
    s.octave    = (int) get ("octave") - 1;
    s.bars      = barsBox.getSelectedId();
    s.density   = get ("density") / 100.0f;
    s.variation = get ("variation") / 100.0f;
    s.slides    = get ("slides") / 100.0f;
    s.intensity = get ("intensity") / 100.0f;
    s.length    = get ("slidelen") / 100.0f;
    s.mode      = (int) get ("mode");
    s.bpm       = drill.getTempo();

    // Un kick de 1 o 2 compases se repite hasta llenar el patrón
    const auto kick = storedKick();
    if (! kick.empty())
    {
        int bars = 1;
        while (bars < 8 && bars * gen::barTicks <= kick.back())
            bars *= 2;
        for (int offset = 0; offset < s.bars * gen::barTicks; offset += bars * gen::barTicks)
            for (int tick : kick)
                if (offset + tick < s.bars * gen::barTicks)
                    s.kick.push_back (offset + tick);
    }

    s.seed      = (unsigned) juce::Random::getSystemRandom().nextInt();

    history.push_back (roll.current());
    if (history.size() > 30)
        history.erase (history.begin());

    roll.load (gen::generate (s, roll.current().nextId));
    drill.lastSettings = s;
    drill.lastPattern = roll.current();
}

// ¿El patrón sigue igual que como salió del generador?
bool Drill808Editor::isUnedited() const
{
    const auto now = roll.current();
    const auto& last = drill.lastPattern;

    if (! drill.lastSettings || now.count != last.count || now.bars != last.bars)
        return false;

    for (int i = 0; i < now.count; ++i)
    {
        const auto& a = now.notes[(size_t) i];
        const auto& b = last.notes[(size_t) i];
        if (a.pitch != b.pitch || a.start != b.start || a.length != b.length)
            return false;
    }
    return true;
}

// Al mover una perilla de slide se rehacen solo los slides del patrón actual
void Drill808Editor::updateSlides()
{
    const bool unedited = isUnedited();
    status.setText (unedited ? "Slides en vivo: mueve las perillas de slide"
                             : juce::String::fromUTF8 ("Pulsa GENERATE para usar las perillas de slide"),
                    juce::dontSendNotification);

    if (! unedited)
        return;

    auto get = [this] (const char* id) { return drill.parameters.getRawParameterValue (id)->load() / 100.0f; };
    auto s = *drill.lastSettings;
    const float slides = get ("slides"), intensity = get ("intensity"), length = get ("slidelen");

    if (s.slides == slides && s.intensity == intensity && s.length == length)
        return;

    s.slides = slides;
    s.intensity = intensity;
    s.length = length;
    roll.load (gen::generate (s, roll.current().nextId));
    drill.lastSettings = s;
    drill.lastPattern = roll.current();
}

// Cambia los ajustes del generador dentro de márgenes musicales y genera
void Drill808Editor::randomize()
{
    auto& random = juce::Random::getSystemRandom();
    auto set = [this, &random] (const char* id, int low, int high)
    {
        auto* parameter = drill.parameters.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) (low + random.nextInt (high - low + 1))));
    };

    set ("density", 35, 80);
    set ("variation", 15, 70);
    set ("slides", 25, 85);
    set ("intensity", 30, 90);
    set ("slidelen", 20, 90);
    generatePattern();
}

void Drill808Editor::quantizeNotes()
{
    history.push_back (roll.current());
    roll.load (tools::quantize (roll.current(), roll.getSnap()));
}

// Primer clic: escucha notas MIDI. Segundo clic: elige la tonalidad más probable
void Drill808Editor::toggleDetect()
{
    if (! drill.keyListening.load())
    {
        if (drill.kickCapture.load())
            toggleKick();
        for (auto& count : drill.heardNotes)
            count = 0;
        drill.keyListening = true;
        return;
    }

    drill.keyListening = false;
    std::array<int, 12> heard {};
    for (size_t i = 0; i < 12; ++i)
        heard[i] = drill.heardNotes[i].load();

    const auto key = tools::detectKey (heard);
    messageTime = 240;                       // 8 segundos en pantalla

    if (! key.found)
    {
        message = "Pocas notas: se necesitan 6, con 3 distintas";
        return;
    }

    choices[1].setSelectedItemIndex (key.root);
    choices[2].setSelectedItemIndex (key.minor ? 0 : 1);
    message = "Tonalidad estimada: " + choices[1].getText() + " " + choices[2].getText();
}

bool Drill808Editor::writeMidi (const juce::File& file) const
{
    auto get = [this] (const char* id) { return drill.parameters.getRawParameterValue (id)->load() / 100.0f; };
    const auto pattern = tools::perform (drill.getPattern(), get ("humanize"), get ("velocity"));

    juce::MidiMessageSequence track;
    track.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / drill.getTempo())));

    for (const auto& e : tools::midiEvents (pattern))
        track.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.pitch, e.velocity).withTimeStamp (e.tick)
                             : juce::MidiMessage::noteOff (1, e.pitch).withTimeStamp (e.tick));

    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (tools::ticksPerBeat);
    midi.addTrack (track);

    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && midi.writeTo (out);
}

juce::File Drill808Editor::temporaryMidi() const
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Drill808");
    folder.createDirectory();
    const auto file = folder.getNonexistentChildFile ("Drill808_pattern", ".mid", false);
    return writeMidi (file) ? file : juce::File();
}

void Drill808Editor::saveMidi()
{
    chooser = std::make_unique<juce::FileChooser> (
        "Guardar patron MIDI",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Drill808_pattern.mid"),
        "*.mid");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult() == juce::File())
                                  return;
                              message = writeMidi (fc.getResult().withFileExtension ("mid"))
                                            ? "MIDI guardado" : "No se pudo guardar el MIDI";
                              messageTime = 150;
                          });
}

std::vector<int> Drill808Editor::storedKick() const
{
    std::vector<int> ticks;
    for (const auto& text : juce::StringArray::fromTokens (drill.parameters.state.getProperty ("kick").toString(), ",", ""))
        if (text.isNotEmpty())
            ticks.push_back (text.getIntValue());
    return ticks;
}

// Primer clic: empieza a escuchar. Segundo clic: guarda lo escuchado (se guarda con el proyecto)
void Drill808Editor::toggleKick()
{
    if (! drill.kickCapture.load())
    {
        for (auto& slot : drill.kickHits)
            slot = false;
        drill.keyListening = false;
        drill.kickCapture = true;
        return;
    }

    drill.kickCapture = false;
    juce::StringArray ticks;
    for (int i = 0; i < Drill808Processor::kickSlots; ++i)
        if (drill.kickHits[(size_t) i].load())
            ticks.add (juce::String (i));
    drill.parameters.state.setProperty ("kick", ticks.joinIntoString (","), nullptr);
}

void Drill808Editor::undo()
{
    if (history.empty())
        return;

    roll.load (history.back());
    history.pop_back();
}

void Drill808Editor::timerCallback()
{
    playButton.setButtonText (drill.isPreviewing() ? "STOP" : "PLAY");
    barsBox.setSelectedId (roll.refresh(), juce::dontSendNotification);
    updateSlides();

    const auto kicks = (int) storedKick().size();
    kickButton.setButtonText (drill.kickCapture.load() ? "PARAR CAPTURA"
                              : kicks > 0 ? "KICK: " + juce::String (kicks) + " golpes" : "CAPTURAR KICK");
    if (drill.kickCapture.load())
        status.setText (juce::String::fromUTF8 ("Dale Play en FL con las notas del kick"), juce::dontSendNotification);

    detectButton.setButtonText (drill.keyListening.load() ? "TERMINAR" : "AUTO DETECT");
    if (drill.keyListening.load())
        status.setText ("Toca o reproduce tu melodia en este canal", juce::dontSendNotification);
    else if (messageTime > 0)
    {
        --messageTime;
        status.setText (message, juce::dontSendNotification);
    }
}

void Drill808Editor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (red);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (6.0f), 8.0f, 1.5f);

    g.setFont (juce::Font (juce::FontOptions (54.0f, juce::Font::bold | juce::Font::italic)));
    g.drawText ("Drill808", 24, 14, 320, 58, juce::Justification::left);
    g.setFont (juce::Font (juce::FontOptions (34.0f, juce::Font::italic)));
    g.drawText ("y1had", getWidth() - 150, 24, 130, 40, juce::Justification::right);

    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText ("KEY", 380, 20, 100, 18, juce::Justification::left);
    g.drawText ("SCALE", 490, 20, 130, 18, juce::Justification::left);
    g.drawText ("OCTAVE", 630, 20, 100, 18, juce::Justification::left);
    g.drawText ("DRILL STYLE PRESETS  /  MODE", 16, 212, 300, 18, juce::Justification::left);
    g.drawRoundedRectangle (10.0f, 206.0f, (float) getWidth() - 20.0f, 126.0f, 8.0f, 1.0f);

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
    auto place = [this] (int i, int x, int y, int width)
    {
        const auto k = (size_t) i;
        labels[k].setBounds (x, y, width, 18);
        knobs[k].setBounds (x, y + 18, width, 90);
    };

    const int width = (getWidth() - 32) / 8;
    for (int i = 0; i < 8; ++i)
        place (i, 16 + i * width, 94, width);

    for (int i = 8; i < numKnobs; ++i)                  // perillas del generador
        place (i, 540 + (i - 8) * 109, 214, 109);

    choices[0].setBounds (16, 234, 250, 34);
    choices[4].setBounds (276, 234, 240, 34);
    generateButton.setBounds (16, 278, 500, 44);
    choices[1].setBounds (380, 40, 100, 30);
    choices[2].setBounds (490, 40, 130, 30);
    choices[3].setBounds (630, 40, 100, 30);

    playButton.setBounds (16, 340, 110, 32);
    clearButton.setBounds (136, 340, 110, 32);
    undoButton.setBounds (256, 340, 110, 32);
    kickButton.setBounds (376, 340, 160, 32);
    status.setBounds (540, 340, getWidth() - 834, 32);
    snapBox.setBounds (getWidth() - 286, 340, 140, 32);
    barsBox.setBounds (getWidth() - 136, 340, 120, 32);
    detectButton.setBounds (746, 40, 150, 30);

    quantizeButton.setBounds (16, 376, 110, 32);
    randomButton.setBounds (136, 376, 120, 32);
    dragButton.setBounds (266, 376, 160, 32);
    saveButton.setBounds (436, 376, 140, 32);
    for (int i = 0; i < 2; ++i)
    {
        feelLabels[(size_t) i].setBounds (590 + i * 250, 376, 84, 32);
        feel[(size_t) i].setBounds (674 + i * 250, 376, 160, 32);
    }

    roll.setBounds (16, 414, getWidth() - 32, getHeight() - 450);
}
