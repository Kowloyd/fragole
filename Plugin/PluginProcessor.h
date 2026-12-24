#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Core/State.h"
#include "../Core/Designer.h"
#include <optional>

// Thin adapter between a plug-in host and fx::Instrument. No DSP lives here.
class FragmentsProcessor final : public juce::AudioProcessor, private juce::Timer, private juce::MidiKeyboardState::Listener
{
public:
    FragmentsProcessor();
    ~FragmentsProcessor() override { stopTimer(); keyboard.removeListener (this); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { core.reset(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "FRAGMENTS X"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return (int) fx::factoryPresets().size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? fx::factoryPresets()[(size_t) i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message-thread helpers for the editor.
    juce::RangedAudioParameter& parameter (int i) { return *params[(size_t) i]; }
    float value (int i) const { return raw[(size_t) i]->load(); }
    using Contents = fx::State::Contents;
    juce::String stateText (Contents = fx::State::All, int channel = -1);
    bool loadStateText (const juce::String&, int wantedChannel = -1);   // the text itself says what it holds
    void loadSound (int); void loadRhythm (int); void loadChannel (int channel, int factoryIndex);
    int rhythmIndex() const { return rhythm; }
    static juce::File userFolder (Contents, int channel = -1);
    juce::String presetName { "Init" }, rhythmName { "Init" }, channelName[6];
    void storeScene (int scene);                       // the current sound and rhythm settings
    void storeSceneFrom (int scene, int factoryIndex);
    void recallScene (int scene);
    int connect (int source, int destination, float amount); // first free slot, or the existing one; -1 when full
    juce::String sceneName[4];
    // Sound design. Every action can be undone; settings live here so they survive closing the window.
    fx::DesignSettings design; fx::ParamLocks locks;
    enum class Random { Design, Vary, Rhythm, Everything };
    void randomise (Random);
    void undoSound(); void redoSound(); bool canUndo() const { return ! undoStack.empty(); } bool canRedo() const { return ! redoStack.empty(); }
    void compareAB(); void copyToOther(); bool showingB() const { return onB; }
    void toggleLock (int param) { locks[(size_t) param] ^= 1; } bool isLocked (int param) const { return locks[(size_t) param] != 0; }
    bool isFavourite (const juce::String& name) const { return favourites.contains (name); } void toggleFavourite (const juce::String& name);
    void beginMidiLearn (int param) { learn = param; }
    int learningParam() const { return learn; }
    int ccFor (int param) const { for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c] == param) return c; return -1; }
    void clearCc (int param) { for (auto& c : ccMap) if (c == param) c = -1; }

    fx::Instrument core;
    juce::MidiKeyboardState keyboard;
    juce::AudioProcessorValueTreeState apvts;
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static BusesProperties buses();
    void timerCallback() override;
    // On-screen keyboard: MidiKeyboardState takes a lock, so only the message thread touches it.
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float vel) override { pushKey (note, vel); }
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override { pushKey (note, 0); }
    void pushKey (int note, float vel);
    juce::AbstractFifo keyFifo { 256 }; std::array<std::pair<int, float>, 256> keyData {}; std::array<std::atomic<bool>, 128> hostHeld {}; std::array<bool, 128> shownHeld {}; bool mirroring = false;
    struct Snapshot { fx::State state; juce::String preset, rhythm, channel[6]; }; std::vector<Snapshot> undoStack, redoStack; std::optional<Snapshot> other; bool onB = false; juce::StringArray favourites;
    Snapshot snapshot(); void restore (const Snapshot&, bool withPatterns); void remember(); static juce::File favouritesFile();
    fx::State current(); void apply (const fx::State&, bool patterns, bool sound = true); void nameChannels();
    std::vector<juce::RangedAudioParameter*> params; std::vector<std::atomic<float>*> raw;
    std::vector<fx::MidiEvent> events; juce::AudioBuffer<float> scratch; int program = 0, rhythm = 0;
    std::atomic<int> learn { -1 }; std::array<std::atomic<int>, 128> ccMap; std::array<std::atomic<float>, 128> ccValue; // -1 = nothing pending
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FragmentsProcessor)
};
