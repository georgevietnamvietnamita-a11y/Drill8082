#include "PluginEditor.h"
#include "Art.h"
#include "Analysis.h"

namespace
{
    const juce::Colour black { 0xff0a0708 }, panelFill { 0xff110b0d }, red { 0xffe8101f },
                       line { 0xff5a1218 }, grey { 0xffb9b4b5 };

    juce::Font bold (float size)    { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }

    struct Knob { const char* id; int x, y, w, h; bool textRight; };

    // Las tres últimas viven en el panel del engranaje
    const Knob knobList[] {
        { "glide",     1099, 188,  70, 66, false }, { "variation", 1228, 188, 70, 66, false },
        { "intensity", 1236, 503,  88, 32, true  }, { "slidelen",  1236, 535, 88, 32, true  },
        { "slides",    1236, 567,  88, 32, true  }, { "humanize",   148, 672, 104, 42, true },
        { "velocity",   258, 672, 100, 42, true }, { "density",    510, 672, 104, 42, true },
        { "punch",      724, 664,  52, 64, false }, { "decay",      798, 664, 52, 64, false },
        { "tone",       872, 664,  52, 64, false }, { "sub",        946, 664, 52, 64, false },
        { "drive",       32,  68,  80, 78, false }, { "pitch",      132,  68, 80, 78, false },
        { "volume",     232,  68,  80, 78, false } };

    constexpr int firstHidden = 12;
    const char* const choiceIds[] { "style", "key", "scale", "octave", "mode", "sound" };

    struct Sound { float sub, punch, tone, drive, decay; };
    const Sound sounds[] { { 100, 70, 50, 30, 1.5f }, { 60, 75, 70, 80, 1.5f }, { 100, 35, 25, 5, 2.5f },
                           { 90, 100, 55, 40, 0.6f }, { 100, 55, 45, 25, 4.0f } };

    void box (juce::Graphics& g, juce::Rectangle<float> area)
    {
        g.setColour (panelFill);
        g.fillRoundedRectangle (area, 9.0f);
        g.setColour (line);
        g.drawRoundedRectangle (area, 9.0f, 1.3f);
    }

    void text (juce::Graphics& g, const juce::String& s, int x, int y, int w, float size, juce::Colour colour,
               juce::Justification where = juce::Justification::centredLeft)
    {
        g.setColour (colour);
        g.setFont (bold (size));
        g.drawText (s, x, y, w, 20, where);
    }
}

DrillLook::DrillLook()
{
    setColour (juce::Slider::textBoxTextColourId, grey);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, grey);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff140c0e));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff8a1018));
}

void DrillLook::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                  float position, float startAngle, float endAngle, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) / 2.0f;
    const auto centre = area.getCentre();
    const float angle = startAngle + position * (endAngle - startAngle);
    const float inner = radius * 0.72f;

    g.setGradientFill ({ juce::Colour (0xff2b2628), centre.x, centre.y - inner,
                         juce::Colour (0xff070506), centre.x, centre.y + inner, false });
    g.fillEllipse (centre.x - inner, centre.y - inner, inner * 2, inner * 2);

    auto arc = [&] (float to, juce::Colour colour, float thickness)
    {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f, 0.0f, startAngle, to, true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (thickness));
    };
    arc (endAngle, juce::Colour (0xff3a1217), 3.0f);
    arc (angle, red.withAlpha (0.3f), 6.0f);          // brillo neón
    arc (angle, red, 3.0f);

    g.setColour (juce::Colours::white);
    g.drawLine ({ centre.getPointOnCircumference (inner * 0.35f, angle),
                  centre.getPointOnCircumference (inner * 0.9f, angle) }, 1.8f);
}

void DrillLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() || down ? juce::Colour (0xffb30f1a)
                                            : juce::Colour (over ? 0xff2a1114 : 0xff140c0e));
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (red.withAlpha (over || b.getToggleState() ? 1.0f : 0.55f));
    g.drawRoundedRectangle (area, 6.0f, 1.2f);
}

void DrillLook::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&)
{
    const auto area = juce::Rectangle<int> (width, height).toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff100a0c));
    g.fillRoundedRectangle (area, 7.0f);
    g.setColour (red.withAlpha (0.55f));
    g.drawRoundedRectangle (area, 7.0f, 1.2f);

    const float x = (float) width - 18.0f, y = (float) height / 2.0f;
    juce::Path arrow;
    arrow.startNewSubPath (x - 5.0f, y - 2.5f);
    arrow.lineTo (x, y + 3.0f);
    arrow.lineTo (x + 5.0f, y - 2.5f);
    g.setColour (red);
    g.strokePath (arrow, juce::PathStrokeType (2.4f));
}

juce::Font DrillLook::getTextButtonFont (juce::TextButton&, int height) { return bold (height > 40 ? 18.0f : 13.0f); }
juce::Font DrillLook::getComboBoxFont (juce::ComboBox&)                 { return juce::Font (juce::FontOptions (15.0f)); }

void DrillLook::positionComboBoxText (juce::ComboBox& b, juce::Label& label)
{
    label.setBounds (4, 1, b.getWidth() - 30, b.getHeight() - 2);
    label.setFont (getComboBoxFont (b));
}

void SlideList::paint (juce::Graphics& g)
{
    const float row = (float) getHeight() / 8.0f;

    for (int i = 0; i < 8; ++i)
    {
        const auto area = juce::Rectangle<float> (0.0f, (float) i * row, (float) getWidth(), row);
        const bool on = i == selected;

        if (on)
        {
            g.setColour (juce::Colour (0xff4a0a10));
            g.fillRoundedRectangle (area.reduced (1.0f), 5.0f);
            g.setColour (red);
            g.drawRoundedRectangle (area.reduced (1.0f), 5.0f, 1.0f);
            g.fillEllipse (area.getRight() - 18.0f, area.getCentreY() - 4.0f, 8.0f, 8.0f);
        }

        // Dibujito de slide, distinto en cada preset
        juce::Path icon;
        float x = 10.0f, y = area.getCentreY() + (i % 2 == 0 ? 3.0f : -1.0f);
        icon.startNewSubPath (x, y);
        for (int step = 0; step < 3; ++step)
        {
            const float nextY = area.getCentreY() + (float) ((i * 5 + step * 7) % 11 - 5);
            icon.lineTo (x + 7.0f, y);
            icon.cubicTo (x + 10.0f, y, x + 9.0f, nextY, x + 12.0f, nextY);
            x += 12.0f;
            y = nextY;
        }
        g.setColour (on ? red : juce::Colour (0xff8f898b));
        g.strokePath (icon, juce::PathStrokeType (on ? 2.2f : 1.3f));

        g.setColour (on ? juce::Colours::white : grey);
        g.setFont (juce::Font (juce::FontOptions (14.0f)));
        g.drawText (gen::styles()[(size_t) i].name, area.withTrimmedLeft (58.0f), juce::Justification::centredLeft);
    }
}

Drill808Panel::Drill808Panel (Drill808Processor& p)
    : drill (p),
      headerArt (juce::ImageFileFormat::loadFrom (art::header, sizeof (art::header))),
      badgeArt (juce::ImageFileFormat::loadFrom (art::badge, sizeof (art::badge))),
      roll (p)
{
    addAndMakeVisible (roll);
    addAndMakeVisible (slideList);
    roll.setBounds (12, 270, 1078, 328);
    slideList.setBounds (1108, 312, 217, 182);
    slideList.choose = [this] (int index) { choices[0].setSelectedItemIndex (index); };

    auto place = [this] (juce::Component& c, int x, int y, int w, int h)
    {
        addAndMakeVisible (c);
        c.setBounds (x, y, w, h);
    };

    place (playButton, 140, 6, 70, 26);    place (undoButton, 214, 6, 70, 26);
    place (clearButton, 288, 6, 70, 26);   place (randomButton, 362, 6, 100, 26);
    place (kickButton, 466, 6, 130, 26);   place (dragButton, 600, 6, 112, 26);
    place (saveButton, 716, 6, 100, 26);   place (status, 826, 6, 505, 26);
    place (detectButton, 842, 67, 131, 35);
    place (generateButton, 769, 192, 268, 47);
    generateButton.setColour (juce::TextButton::textColourOffId, red);
    generateButton.setButtonText ("      GENERATE PATTERN");
    place (previousStyle, 256, 198, 28, 36); place (nextStyle, 450, 198, 28, 36);
    place (quantizeButton, 30, 710, 86, 18);
    status.setJustificationType (juce::Justification::centredRight);
    status.setColour (juce::Label::textColourId, grey);

    // Listas desplegables
    const juce::Rectangle<int> choiceBounds[] { { 284, 198, 166, 36 }, { 479, 67, 198, 35 }, { 679, 67, 145, 35 },
                                                { 612, 674, 66, 34 }, { 0, 0, 0, 0 }, { 30, 197, 186, 38 } };
    for (size_t i = 0; i < (size_t) numChoices; ++i)
    {
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (p.parameters.getParameter (choiceIds[i]));
        auto items = parameter->choices;
        if (i == 1) for (auto& item : items) item = "Project Key: " + item;
        if (i == 2) for (auto& item : items) item = "Scale: " + item;

        choices[i].addItemList (items, 1);
        choiceLinks[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            p.parameters, choiceIds[i], choices[i]);

        if (i != 4)     // el modo se elige con tres botones
            place (choices[i], choiceBounds[i].getX(), choiceBounds[i].getY(),
                   choiceBounds[i].getWidth(), choiceBounds[i].getHeight());
    }

    const char* const modeNames[] { "SAFE", "CREATIVE", "EXPERIM." };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = modeButtons[(size_t) i];
        b.setButtonText (modeNames[i]);
        b.onClick = [this, i] { choices[4].setSelectedItemIndex (i); };
        place (b, 500 + i * 68, 198, 68, 38);
    }

    snapBox.addItemList ({ "1/8", "1/16", "1/32", "1/8T" }, 1);
    snapBox.onChange = [this]
    {
        const double values[] { 0.5, 0.25, 0.125, 1.0 / 3.0 };
        roll.setSnap (values[juce::jlimit (0, 3, snapBox.getSelectedItemIndex())]);
    };
    snapBox.setSelectedItemIndex (1);
    place (snapBox, 30, 672, 86, 34);

    for (int bars : { 1, 2, 4, 8 })
        barsBox.addItem (juce::String (bars) + (bars == 1 ? " Bar" : " Bars"), bars);
    barsBox.setSelectedId (p.getPattern().bars, juce::dontSendNotification);
    barsBox.onChange = [this] { roll.setBars (barsBox.getSelectedId()); };
    place (barsBox, 387, 672, 100, 34);

    addChildComponent (drawer);
    drawer.setBounds (12, 40, 318, 112);

    for (size_t i = 0; i < (size_t) numKnobs; ++i)
    {
        const auto& k = knobList[i];
        auto& knob = knobs[i];
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (k.textRight ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow,
                              false, k.textRight ? 52 : k.w, 18);
        links[i] = std::make_unique<Attachment> (p.parameters, k.id, knob);
        const auto unit = p.parameters.getParameter (k.id)->getLabel();
        knob.setTextValueSuffix (unit == "%" ? unit : " " + unit);
        knob.updateText();
        knob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        knob.setColour (juce::Slider::textBoxTextColourId, grey);
        knob.setBounds (k.x, k.y, k.w, k.h);
        if ((int) i < firstHidden)
            addAndMakeVisible (knob);
        else
            addChildComponent (knob);
    }

    if (! p.parameters.state.hasProperty ("appliedStyle"))
        p.parameters.state.setProperty ("appliedStyle", choices[0].getSelectedItemIndex(), nullptr);
    if (! p.parameters.state.hasProperty ("appliedSound"))
        p.parameters.state.setProperty ("appliedSound", choices[5].getSelectedItemIndex(), nullptr);

    choices[0].onChange    = [this] { applyStyle(); };
    choices[5].onChange    = [this] { applySound(); };
    previousStyle.onClick  = [this] { choices[0].setSelectedItemIndex ((choices[0].getSelectedItemIndex() + 7) % 8); };
    nextStyle.onClick      = [this] { choices[0].setSelectedItemIndex ((choices[0].getSelectedItemIndex() + 1) % 8); };
    playButton.onClick     = [this] { drill.setPreview (! drill.isPreviewing()); };
    generateButton.onClick = [this] { generatePattern(); };
    undoButton.onClick     = [this] { undo(); };
    clearButton.onClick    = [this] { history.push_back (roll.current()); roll.clear(); };
    kickButton.onClick     = [this] { toggleKick(); };
    quantizeButton.onClick = [this] { quantizeNotes(); };
    randomButton.onClick   = [this] { randomize(); };
    detectButton.onClick   = [this] { toggleDetect(); };
    saveButton.onClick     = [this] { saveMidi(); };
    dragButton.makeFile    = [this] { return temporaryMidi(); };
    gearButton.onClick     = [this] { showSettings (! settingsOpen); };
    gearButton.setAlpha (0.0f);                 // el engranaje se dibuja encima
    place (gearButton, 8, 4, 30, 30);

    place (load808Button, 30, 237, 84, 19);
    place (synthButton, 118, 237, 52, 19);
    place (melodyButton, 984, 67, 150, 35);
    place (noMelodyButton, 1138, 67, 32, 35);

    for (int note = 12; note < 72; ++note)           // nota original del sample
        rootBox.addItem (juce::MidiMessage::getMidiNoteName (note, true, true, 5), note);
    place (rootBox, 174, 235, 74, 22);
    rootBox.onChange = [this]
    {
        if (auto sample = drill.getSample())
            if (rootBox.getSelectedId() > 0)
            {
                sample->root = (float) rootBox.getSelectedId();
                drill.parameters.state.setProperty ("sampleRoot", (double) rootBox.getSelectedId(), nullptr);
            }
    };

    load808Button.onClick  = [this] { chooseFile (false); };
    melodyButton.onClick   = [this] { chooseFile (true); };
    synthButton.onClick    = [this] { removeSample(); };
    noMelodyButton.onClick = [this]
    {
        drill.parameters.state.removeProperty ("guide8", nullptr);
        showMessage ("Melodia quitada");
    };

    setSize (designWidth, designHeight);
    startTimerHz (30);
}

Drill808Panel::~Drill808Panel()
{
    drill.keyListening = false;
    if (drill.kickCapture.load())
        toggleKick();
    drill.setKeyNote (-1);
}

void Drill808Panel::showSettings (bool open)
{
    settingsOpen = open;
    drawer.setVisible (open);
    drawer.toFront (false);
    for (int i = firstHidden; i < numKnobs; ++i)
    {
        knobs[(size_t) i].setVisible (open);
        knobs[(size_t) i].toFront (false);
    }
    repaint();
}

void Drill808Panel::setValue (const char* id, float value)
{
    auto* parameter = drill.parameters.getParameter (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

// 808 TYPE / STYLE: cambia el carácter del sonido
void Drill808Panel::applySound()
{
    const int index = choices[5].getSelectedItemIndex();
    if (index < 0 || index == (int) drill.parameters.state.getProperty ("appliedSound", -1))
        return;

    drill.parameters.state.setProperty ("appliedSound", index, nullptr);
    const auto& s = sounds[index];
    setValue ("sub", s.sub);
    setValue ("punch", s.punch);
    setValue ("tone", s.tone);
    setValue ("drive", s.drive);
    setValue ("decay", s.decay);
}

// Al elegir otro preset se cargan sus valores de partida (luego puedes cambiarlos)
void Drill808Panel::applyStyle()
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

void Drill808Panel::generatePattern()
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

    for (const auto& note : juce::StringArray::fromTokens (drill.parameters.state.getProperty ("guide8").toString(), ",", ""))
        if (note.isNotEmpty())
            s.guide.push_back (note.getIntValue());

    s.seed      = (unsigned) juce::Random::getSystemRandom().nextInt();

    history.push_back (roll.current());
    if (history.size() > 30)
        history.erase (history.begin());

    roll.load (gen::generate (s, roll.current().nextId));
    drill.lastSettings = s;
    drill.lastPattern = roll.current();
}

// ¿El patrón sigue igual que como salió del generador?
bool Drill808Panel::isUnedited() const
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
void Drill808Panel::updateSlides()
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
void Drill808Panel::randomize()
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

void Drill808Panel::quantizeNotes()
{
    history.push_back (roll.current());
    roll.load (tools::quantize (roll.current(), roll.getSnap()));
}

// Primer clic: escucha notas MIDI. Segundo clic: elige la tonalidad más probable
void Drill808Panel::toggleDetect()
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
    message = "Tonalidad estimada: " + choices[1].getText().fromFirstOccurrenceOf (": ", false, false)
              + (key.minor ? " Minor" : " Major");
}

bool Drill808Panel::writeMidi (const juce::File& file) const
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

juce::File Drill808Panel::temporaryMidi() const
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Drill808");
    folder.createDirectory();
    const auto file = folder.getNonexistentChildFile ("Drill808_pattern", ".mid", false);
    return writeMidi (file) ? file : juce::File();
}

void Drill808Panel::saveMidi()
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

std::vector<int> Drill808Panel::storedKick() const
{
    std::vector<int> ticks;
    for (const auto& text : juce::StringArray::fromTokens (drill.parameters.state.getProperty ("kick").toString(), ",", ""))
        if (text.isNotEmpty())
            ticks.push_back (text.getIntValue());
    return ticks;
}

// Primer clic: empieza a escuchar. Segundo clic: guarda lo escuchado (se guarda con el proyecto)
void Drill808Panel::toggleKick()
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

void Drill808Panel::undo()
{
    if (history.empty())
        return;

    roll.load (history.back());
    history.pop_back();
}

void Drill808Panel::showMessage (const juce::String& newMessage)
{
    message = newMessage;
    messageTime = 240;
}

void Drill808Panel::chooseFile (bool melody)
{
    chooser = std::make_unique<juce::FileChooser> (melody ? "Elige tu sample de melodia" : "Elige tu sample de 808",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, melody] (const juce::FileChooser& fc)
                          {
                              if (fc.getResult() == juce::File())
                                  return;
                              if (melody) useMelody (fc.getResult());
                              else        useSample (fc.getResult());
                          });
}

void Drill808Panel::useSample (const juce::File& file)
{
    if (! drill.loadSample (file))
    {
        showMessage ("No se pudo leer el audio (prueba con WAV)");
        return;
    }
    // Ajustes neutros para que tu 808 suene como es
    setValue ("sub", 0);
    setValue ("punch", 0);
    setValue ("tone", 100);
    setValue ("drive", 0);
    setValue ("decay", 6);
    showMessage ("808 cargado: " + file.getFileName() + " - revisa su nota");
}

void Drill808Panel::removeSample()
{
    drill.clearSample();
    drill.parameters.state.setProperty ("appliedSound", -1, nullptr);
    applySound();
}

// Detecta tonalidad y notas de la melodia y genera un 808 que las sigue
void Drill808Panel::useMelody (const juce::File& file)
{
    // Los avisos salen en una ventana para que no pasen desapercibidos
    auto alert = [this] (const juce::String& title, const juce::String& body)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, title, body, "OK", this);
        showMessage (title);
    };

    std::vector<float> audio;
    double rate = 0.0;
    if (! drill.readAudio (file, audio, rate, 90.0))
    {
        alert ("No se pudo leer el audio", "Exporta el sample como WAV desde FL Studio y vuelve a cargarlo.");
        return;
    }

    const auto melody = analysis::analyzeMelody (audio, rate, drill.getTempo());
    if (! melody.found)
    {
        alert ("No encontre notas en ese audio", "Usa un loop de melodia sin bateria, de al menos un compas.");
        return;
    }

    juce::StringArray guide;
    for (int note : melody.guide)
        guide.add (juce::String (note));
    drill.parameters.state.setProperty ("guide8", guide.joinIntoString (","), nullptr);

    if (melody.key.found)
    {
        choices[1].setSelectedItemIndex (melody.key.root, juce::sendNotificationSync);
        choices[2].setSelectedItemIndex (melody.key.minor ? 0 : 1, juce::sendNotificationSync);
    }
    int bars = 1;
    while (bars < 8 && bars < melody.bars)
        bars *= 2;
    barsBox.setSelectedId (bars, juce::sendNotificationSync);
    generatePattern();

    // Muestra lo que escuchó, para que puedas compararlo con tu melodía
    static const char* const noteNames[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::String heard;
    for (size_t i = 0; i < melody.guide.size() && i < 64; i += 2)
    {
        if (i % 8 == 0)
            heard << "\nCompas " << (int) (i / 8 + 1) << ":  ";
        heard << noteNames[melody.guide[i]] << "  ";
    }

    alert ("Melodia analizada",
           juce::String ("Tonalidad: ") + (melody.key.found ? juce::String (noteNames[melody.key.root])
                                                                 + (melody.key.minor ? " menor" : " mayor")
                                                           : juce::String ("sin determinar"))
               + "\nTempo usado: " + juce::String (juce::roundToInt (melody.bpm)) + " BPM"
               + "\n\nNotas por negra:" + heard);
}

bool Drill808Panel::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}

namespace
{
    // Solo el recuadro 808 TYPE carga un sonido; todo lo demas escanea la melodia
    const juce::Rectangle<int> soundZone { 12, 160, 244, 100 };
}

void Drill808Panel::fileDragEnter (const juce::StringArray& files, int x, int y)  { fileDragMove (files, x, y); }

void Drill808Panel::fileDragMove (const juce::StringArray&, int x, int y)
{
    const int zone = soundZone.contains (x, y) ? 2 : 1;
    if (zone != dragZone)
    {
        dragZone = zone;
        repaint();
    }
}

void Drill808Panel::fileDragExit (const juce::StringArray&)
{
    dragZone = 0;
    repaint();
}

void Drill808Panel::filesDropped (const juce::StringArray& files, int x, int y)
{
    dragZone = 0;
    repaint();

    if (soundZone.contains (x, y))
        useSample (juce::File (files[0]));
    else
        useMelody (juce::File (files[0]));
}

void Drill808Panel::timerCallback()
{
    const auto sample = drill.getSample();
    rootBox.setVisible (sample != nullptr);
    synthButton.setEnabled (sample != nullptr);
    load808Button.setToggleState (sample != nullptr, juce::dontSendNotification);
    if (sample != nullptr)
        rootBox.setSelectedId (juce::roundToInt (sample->root.load()), juce::dontSendNotification);

    const bool hasMelody = drill.parameters.state.hasProperty ("guide8");
    melodyButton.setButtonText (hasMelody ? "MELODY ON" : "LOAD MELODY");
    melodyButton.setToggleState (hasMelody, juce::dontSendNotification);
    noMelodyButton.setVisible (hasMelody);

    playButton.setButtonText (drill.isPreviewing() ? "STOP" : "PLAY");
    barsBox.setSelectedId (roll.refresh(), juce::dontSendNotification);
    slideList.setSelected (choices[0].getSelectedItemIndex());

    for (int i = 0; i < 3; ++i)
        modeButtons[(size_t) i].setToggleState (i == choices[4].getSelectedItemIndex(), juce::dontSendNotification);

    updateSlides();

    const auto kicks = (int) storedKick().size();
    kickButton.setButtonText (drill.kickCapture.load() ? "STOP KICK"
                              : kicks > 0 ? "KICK: " + juce::String (kicks) : "CAPTURE KICK");
    if (drill.kickCapture.load())
        status.setText ("Dale Play en FL con las notas del kick", juce::dontSendNotification);

    detectButton.setButtonText (drill.keyListening.load() ? "TERMINAR" : "AUTO DETECT");
    if (drill.keyListening.load())
        status.setText ("Toca o reproduce tu melodia en este canal", juce::dontSendNotification);
    else if (messageTime > 0)
    {
        --messageTime;
        status.setText (message, juce::dontSendNotification);
    }
}

void Drill808Panel::paint (juce::Graphics& g)
{
    g.fillAll (black);
    text (g, "Drill808", 46, 9, 90, 16.0f, grey);
    g.drawImage (headerArt, { 6.0f, 36.0f, 1334.0f, 120.0f });

    box (g, { 12, 160, 718, 99 });
    box (g, { 738, 160, 322, 99 });
    box (g, { 1068, 159, 265, 100 });
    box (g, { 1100, 272, 233, 326 });
    box (g, { 1107, 309, 219, 188 });
    box (g, { 12, 609, 352, 123 });
    box (g, { 373, 609, 320, 123 });
    box (g, { 702, 609, 317, 123 });

    const auto centred = juce::Justification::centred;
    text (g, "808 TYPE / STYLE",        30, 172, 200, 14.0f, red);
    text (g, "DRILL STYLE PRESETS",    260, 173, 220, 14.0f, red);
    text (g, "MODE",                   510, 173,  80, 14.0f, red);
    text (g, "PATTERN GENERATOR",      756, 169, 220, 14.0f, red);
    text (g, "SPEED",                 1099, 167,  70, 14.0f, red, centred);
    text (g, "VARIATION",             1215, 167,  96, 14.0f, red, centred);
    text (g, "SLIDE PATTERNS (AUTO)", 1112, 281, 215, 14.0f, red);
    text (g, "SLIDE INTENSITY",       1112, 509, 122, 13.0f, grey);
    text (g, "SLIDE LENGTH",          1112, 541, 122, 13.0f, grey);
    text (g, "SLIDE DENSITY",         1112, 573, 122, 13.0f, grey);
    text (g, "QUANTIZE & HUMANIZE",     26, 615, 250, 14.0f, red);
    text (g, "QUANTIZE",                30, 648,  90, 12.0f, grey);
    text (g, "HUMANIZE",               148, 648, 100, 12.0f, grey);
    text (g, "VELOCITY",               268, 648, 100, 12.0f, grey);
    text (g, "PATTERN CONTROLS",       386, 615, 200, 14.0f, red);
    text (g, "LENGTH",                 388, 648,  80, 12.0f, grey);
    text (g, "DENSITY",                512, 648,  80, 12.0f, grey);
    text (g, "OCTAVE",                 613, 648,  70, 12.0f, grey);
    text (g, "808 FX",                 714, 615,  80, 14.0f, red);
    const char* const fx[] { "PUNCH", "DECAY", "TONE", "SUB" };
    for (int i = 0; i < 4; ++i)
        text (g, fx[i], 720 + i * 74, 642, 60, 12.0f, grey, centred);

    g.drawImage (badgeArt, { 1033.0f, 612.0f, 297.0f, 118.0f });
    g.setColour (line);
    g.drawRect (getLocalBounds(), 2);
    text (g, "Arrastra tu melodia a la ventana  |  Clic: crear o mover  |  Borde derecho: alargar  |  Clic derecho: borrar  |  Rueda: subir o bajar",
          12, 735, 1322, 12.0f, juce::Colour (0xff6f696b), centred);
}

// El engranaje y el panel de ajustes extra van por encima de todo
void Drill808Panel::paintOverChildren (juce::Graphics& g)
{
    juce::Path gear;
    gear.addStar ({ 23.0f, 19.0f }, 8, 7.0f, 10.5f);
    gear.addEllipse (19.5f, 15.5f, 7.0f, 7.0f);
    gear.setUsingNonZeroWinding (false);
    g.setColour (settingsOpen ? red : grey);
    g.fillPath (gear);

    // Aviso mientras arrastras un archivo encima
    if (dragZone != 0)
    {
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillRect (getLocalBounds());
        g.setFont (bold (30.0f));

        auto zone = [&g, this] (juce::Rectangle<int> area, const juce::String& label, bool active)
        {
            g.setColour (active ? red.withAlpha (0.35f) : juce::Colours::black);
            g.fillRoundedRectangle (area.toFloat(), 10.0f);
            g.setColour (active ? juce::Colours::white : red);
            g.drawRoundedRectangle (area.toFloat(), 10.0f, 2.5f);
            g.drawFittedText (label, area.reduced (8), juce::Justification::centred, 3);
        };
        zone ({ 270, 270, 1060, 328 }, "SUELTA AQUI TU MELODIA\nse escanea y se crea el 808", dragZone == 1);
        g.setFont (bold (20.0f));
        zone (soundZone, "SONIDO 808", dragZone == 2);
        return;
    }

    // Dado del botón GENERATE PATTERN
    g.setColour (red);
    g.drawRoundedRectangle (786.0f, 203.0f, 24.0f, 24.0f, 5.0f, 2.2f);
    for (const auto& dot : { juce::Point<float> (792.0f, 209.0f), { 798.0f, 215.0f }, { 804.0f, 221.0f } })
        g.fillEllipse (dot.x - 2.0f, dot.y - 2.0f, 4.0f, 4.0f);
}

Drill808Editor::Drill808Editor (Drill808Processor& p)
    : AudioProcessorEditor (p)
{
    setLookAndFeel (&look);
    panel = std::make_unique<Drill808Panel> (p);
    addAndMakeVisible (*panel);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) Drill808Panel::designWidth / Drill808Panel::designHeight);
    setResizeLimits (942, 531, 1750, 985);
    setSize (1212, 682);                       // 90 % del tamaño de la imagen
}

Drill808Editor::~Drill808Editor()
{
    panel.reset();
    setLookAndFeel (nullptr);
}

void Drill808Editor::resized()
{
    if (panel != nullptr)
        panel->setTransform (juce::AffineTransform::scale ((float) getWidth() / Drill808Panel::designWidth));
}
