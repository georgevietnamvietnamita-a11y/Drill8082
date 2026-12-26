#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <array>
#include <optional>
#include "Generator.h"
#include "PatternTools.h"
#include <memory>

// El "cerebro" del plugin: aquí se genera el sonido.
class Drill808Processor : public juce::AudioProcessor
{
public:
    Drill808Processor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }

    const juce::String getName() const override            { return "Drill808"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 0.5; }

    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // FL Studio guarda y recupera aquí las perillas con tu proyecto
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Lo que usa la ventana
    Pattern getPattern() const;
    void setPattern (const Pattern&);
    int getPatternVersion() const                          { return version.load(); }
    void setPreview (bool shouldPlay)                      { preview = shouldPlay; }
    bool isPreviewing() const                              { return preview.load(); }
    void setKeyNote (int note)                             { keyNote = note; }   // -1 = ninguna
    double getPlayPosition() const                         { return playPosition.load(); }
    double getTempo() const                                { return tempo.load(); }

    juce::AudioProcessorValueTreeState parameters;

    // Tu sample de 808
    bool loadSample (const juce::File&);
    void clearSample();
    std::shared_ptr<Sample808> getSample() const;
    bool readAudio (const juce::File&, std::vector<float>& mono, double& rate, double maxSeconds);

    // Último patrón generado: permite que las perillas de slide lo cambien al momento
    std::optional<gen::Settings> lastSettings;
    Pattern lastPattern;

    // Captura del ritmo del kick a partir de las notas MIDI de FL Studio
    static constexpr int kickSlots = 8 * 4 * gen::beatTicks;
    std::atomic<bool> kickCapture { false };
    std::array<std::atomic<bool>, kickSlots> kickHits {};

    // Auto Detect: cuenta las notas MIDI recibidas
    std::atomic<bool> keyListening { false };
    std::array<std::atomic<int>, 12> heardNotes {};

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateSettings();
    void handleMidi (const juce::MidiMessage&, int samplePosition);
    void render (juce::AudioBuffer<float>&, int start, int end);

    Engine808 engine;
    Sequencer sequencer;
    double rate = 44100.0;

    mutable juce::SpinLock sampleLock;
    std::shared_ptr<Sample808> sharedSample, audioSample;
    std::vector<std::shared_ptr<Sample808>> loaded;    // para no borrar memoria desde el audio
    juce::AudioFormatManager formats;

    // La ventana edita "shared"; el audio trabaja con su propia copia
    mutable juce::SpinLock lock;
    Pattern shared = Pattern::demo(), playing = shared;
    std::atomic<int> version { 1 }, keyNote { -1 };
    int audioVersion = 0, soundingKey = -1;
    float humanizeUsed = -1.0f, velocityUsed = -1.0f;

    std::atomic<bool> preview { false };
    std::atomic<double> playPosition { -1.0 }, tempo { 120.0 };
    bool transportRunning = false;
    double blockBeat = 0.0, previewBeat = 0.0, beatsPerSample = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Drill808Processor)
};
