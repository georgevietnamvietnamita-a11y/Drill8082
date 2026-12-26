#include "PluginProcessor.h"
#include "Analysis.h"
#include "PluginEditor.h"
#include "Generator.h"

Drill808Processor::Drill808Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "DRILL808", createLayout())
{
    formats.registerBasicFormats();
}

juce::AudioProcessorValueTreeState::ParameterLayout Drill808Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto add = [&layout] (const char* id, const char* name, float min, float max,
                          float value, float step, const char* unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (min, max, step), value,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };

    add ("sub",    "Sub",    0.0f,   100.0f, 100.0f, 1.0f,  "%");
    add ("punch",  "Punch",  0.0f,   100.0f, 70.0f,  1.0f,  "%");
    add ("glide",  "Glide",  5.0f,   500.0f, 130.0f,  1.0f,  "ms");
    add ("decay",  "Decay",  0.1f,   6.0f,   1.5f,   0.01f, "s");
    add ("tone",   "Tone",   0.0f,   100.0f, 50.0f,  1.0f,  "%");
    add ("drive",  "Drive",  0.0f,   100.0f, 30.0f,  1.0f,  "%");
    add ("pitch",  "Pitch",  -12.0f, 12.0f,  0.0f,   1.0f,  "st");
    add ("volume", "Volume", -36.0f, 0.0f,   -6.0f,  0.1f,  "dB");

    // Ajustes del generador (se guardan con el proyecto)
    add ("density",   "Density",         0.0f, 100.0f, 55.0f, 1.0f, "%");
    add ("variation", "Variation",       0.0f, 100.0f, 35.0f, 1.0f, "%");
    add ("slides",    "Slide Density",   0.0f, 100.0f, 50.0f, 1.0f, "%");
    add ("intensity", "Slide Intensity", 0.0f, 100.0f, 70.0f, 1.0f, "%");
    add ("slidelen",  "Slide Length",    0.0f, 100.0f, 75.0f, 1.0f, "%");
    add ("humanize",  "Humanize",        0.0f, 100.0f, 0.0f,  1.0f, "%");
    add ("velocity",  "Velocity",        10.0f, 100.0f, 100.0f, 1.0f, "%");

    auto choice = [&layout] (const char* id, const char* name, juce::StringArray items, int value)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 1 }, name, items, value));
    };

    juce::StringArray styleNames;
    for (const auto& style : gen::styles())
        styleNames.add (style.name);

    choice ("style",  "Style",  styleNames, 0);
    choice ("key",    "Key",    { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    choice ("scale",  "Scale",  { "Minor", "Major" }, 0);
    choice ("mode",   "Mode",   { "Safe", "Creative", "Experimental" }, 1);
    choice ("sound",  "808 Type", { "Drill Classic", "Heavy Distorted", "Clean Sub", "Punchy Short", "Long Slide" }, 0);
    choice ("octave", "Octave", { "-1", "0", "+1" }, 1);
    return layout;
}

void Drill808Processor::prepareToPlay (double sampleRate, int)
{
    rate = sampleRate;
    engine.prepare (sampleRate);
    sequencer.stop (engine);
    soundingKey = -1;
}

bool Drill808Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void Drill808Processor::updateSettings()
{
    auto get = [this] (const char* id) { return parameters.getRawParameterValue (id)->load(); };

    Engine808::Settings s;
    s.sub          = get ("sub") / 100.0f;
    s.punch        = get ("punch") / 100.0f;
    s.tone         = get ("tone") / 100.0f;
    s.drive        = get ("drive") / 100.0f;
    s.glideMs      = get ("glide");
    s.decaySeconds = get ("decay");
    s.pitch        = get ("pitch");
    s.volumeDb     = get ("volume");
    engine.setSettings (s);
}

void Drill808Processor::handleMidi (const juce::MidiMessage& message, int samplePosition)
{
    if (keyListening.load() && message.isNoteOn())
    {
        ++heardNotes[(size_t) (message.getNoteNumber() % 12)];
        return;
    }

    // Mientras se captura el kick, las notas se anotan y no suenan
    if (kickCapture.load() && message.isNoteOn())
    {
        const double beat = blockBeat + samplePosition * beatsPerSample;
        if (transportRunning && beat >= 0.0)
        {
            const int total = (int) playing.beats() * gen::beatTicks;
            const int tick = (int) std::lround (std::fmod (beat, playing.beats()) * gen::beatTicks / 3.0) * 3;
            kickHits[(size_t) (tick % total)] = true;
        }
        return;
    }

    if (message.isNoteOn())
        engine.noteOn (message.getNoteNumber(), message.getFloatVelocity());
    else if (message.isNoteOff())
        engine.noteOff (message.getNoteNumber());
    else if (message.isAllNotesOff() || message.isAllSoundOff())
        engine.allNotesOff();
}

bool Drill808Processor::readAudio (const juce::File& file, std::vector<float>& mono, double& fileRate, double maxSeconds)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->sampleRate <= 0 || reader->lengthInSamples < 64)
        return false;

    const int length = (int) juce::jmin ((juce::int64) (reader->sampleRate * maxSeconds), reader->lengthInSamples);
    juce::AudioBuffer<float> buffer ((int) reader->numChannels, length);
    if (! reader->read (&buffer, 0, length, 0, true, true))
        return false;

    mono.assign ((size_t) length, 0.0f);
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        for (int i = 0; i < length; ++i)
            mono[(size_t) i] += buffer.getSample (c, i) / (float) buffer.getNumChannels();

    fileRate = reader->sampleRate;
    return true;
}

bool Drill808Processor::loadSample (const juce::File& file)
{
    auto sample = std::make_shared<Sample808>();
    if (! readAudio (file, sample->data, sample->rate, 20.0))
        return false;

    const float detected = analysis::detectPitch (sample->data, sample->rate);
    const bool samePath = parameters.state.getProperty ("samplePath").toString() == file.getFullPathName();
    sample->root = samePath && parameters.state.hasProperty ("sampleRoot")
                       ? (float) (double) parameters.state.getProperty ("sampleRoot")
                       : (detected > 0 ? detected : 36.0f);

    parameters.state.setProperty ("samplePath", file.getFullPathName(), nullptr);
    parameters.state.setProperty ("sampleRoot", (double) sample->root.load(), nullptr);

    loaded.erase (std::remove_if (loaded.begin(), loaded.end(),
                                  [] (const auto& s) { return s.use_count() == 1; }), loaded.end());
    loaded.push_back (sample);

    const juce::SpinLock::ScopedLockType guard (sampleLock);
    sharedSample = sample;
    return true;
}

void Drill808Processor::clearSample()
{
    parameters.state.removeProperty ("samplePath", nullptr);
    parameters.state.removeProperty ("sampleRoot", nullptr);
    const juce::SpinLock::ScopedLockType guard (sampleLock);
    sharedSample = nullptr;
}

std::shared_ptr<Sample808> Drill808Processor::getSample() const
{
    const juce::SpinLock::ScopedLockType guard (sampleLock);
    return sharedSample;
}

Pattern Drill808Processor::getPattern() const
{
    const juce::SpinLock::ScopedLockType guard (lock);
    return shared;
}

void Drill808Processor::setPattern (const Pattern& pattern)
{
    const juce::SpinLock::ScopedLockType guard (lock);
    shared = pattern;
    ++version;
}

void Drill808Processor::render (juce::AudioBuffer<float>& buffer, int start, int end)
{
    for (int i = start; i < end; ++i)
    {
        if (transportRunning)
        {
            const double beat = blockBeat + i * beatsPerSample;
            const double position = beat < 0.0 ? -1.0 : std::fmod (beat, playing.beats());
            sequencer.advance (playing, position, engine);
        }

        const float sample = engine.nextSample();

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample (channel, i, sample);
    }
}

void Drill808Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    updateSettings();

    {
        const juce::SpinLock::ScopedTryLockType guard (sampleLock);
        if (guard.isLocked())
            audioSample = sharedSample;
    }
    engine.setSample (audioSample.get());

    const float humanize = parameters.getRawParameterValue ("humanize")->load() / 100.0f;
    const float velocity = parameters.getRawParameterValue ("velocity")->load() / 100.0f;

    if (audioVersion != version.load() || humanize != humanizeUsed || velocity != velocityUsed)
    {
        const juce::SpinLock::ScopedTryLockType guard (lock);
        if (guard.isLocked())
        {
            playing = tools::perform (shared, humanize, velocity);
            audioVersion = version.load();
            humanizeUsed = humanize;
            velocityUsed = velocity;
        }
    }

    // Tempo y Play de FL Studio; si FL está parado, manda el botón PLAY del plugin
    double bpm = tempo.load(), hostBeat = 0.0;
    bool hostPlaying = false;

    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            bpm = info->getBpm().orFallback (bpm);
            hostBeat = info->getPpqPosition().orFallback (0.0);
            hostPlaying = info->getIsPlaying();
        }

    tempo = bpm;
    beatsPerSample = bpm / 60.0 / rate;
    const bool previewing = preview.load() && ! hostPlaying;

    if (! previewing)
        previewBeat = 0.0;

    blockBeat = hostPlaying ? hostBeat : previewBeat;
    transportRunning = hostPlaying || previewing;

    if (! transportRunning)
        sequencer.stop (engine);

    // Teclas del piano roll
    if (const int key = keyNote.load(); key != soundingKey)
    {
        if (soundingKey >= 0) engine.noteOff (soundingKey);
        if (key >= 0)         engine.noteOn (key, 1.0f);
        soundingKey = key;
    }

    // Cada nota MIDI empieza en el momento exacto dentro del bloque
    int position = 0;
    for (const auto metadata : midi)
    {
        const int eventPosition = juce::jlimit (0, buffer.getNumSamples(), metadata.samplePosition);
        render (buffer, position, eventPosition);
        handleMidi (metadata.getMessage(), eventPosition);
        position = eventPosition;
    }
    render (buffer, position, buffer.getNumSamples());

    if (previewing)
        previewBeat += buffer.getNumSamples() * beatsPerSample;

    playPosition = transportRunning && blockBeat >= 0.0 ? std::fmod (blockBeat, playing.beats()) : -1.0;
}

void Drill808Processor::getStateInformation (juce::MemoryBlock& data)
{
    auto xml = parameters.copyState().createXml();
    if (xml == nullptr)
        return;

    const auto pattern = getPattern();
    auto* list = xml->createNewChildElement ("PATTERN");
    list->setAttribute ("bars", pattern.bars);

    for (int i = 0; i < pattern.count; ++i)
    {
        const auto& n = pattern.notes[(size_t) i];
        auto* item = list->createNewChildElement ("NOTE");
        item->setAttribute ("pitch", n.pitch);
        item->setAttribute ("start", n.start);
        item->setAttribute ("length", n.length);
    }

    copyXmlToBinary (*xml, data);
}

void Drill808Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    if (auto* list = xml->getChildByName ("PATTERN"))
    {
        Pattern pattern;
        pattern.nextId = getPattern().nextId;
        pattern.bars = juce::jlimit (1, 8, list->getIntAttribute ("bars", 4));

        for (auto* item : list->getChildIterator())
            pattern.add (juce::jlimit (0, 127, item->getIntAttribute ("pitch", 36)),
                         item->getDoubleAttribute ("start"),
                         item->getDoubleAttribute ("length", 0.5));

        setPattern (pattern);
        xml->removeChildElement (list, true);
    }

    parameters.replaceState (juce::ValueTree::fromXml (*xml));

    // Recupera tu sample si el archivo sigue en el mismo sitio
    const auto path = parameters.state.getProperty ("samplePath").toString();
    if (path.isEmpty() || ! juce::File (path).existsAsFile() || ! loadSample (juce::File (path)))
    {
        const juce::SpinLock::ScopedLockType guard (sampleLock);
        sharedSample = nullptr;
    }
}

juce::AudioProcessorEditor* Drill808Processor::createEditor()
{
    return new Drill808Editor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Drill808Processor();
}
