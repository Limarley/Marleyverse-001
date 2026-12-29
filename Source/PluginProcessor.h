#pragma once
#include "Dx7Engine.h"
#include "Voices.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace ids
{
    juce::String patch (int index); // parameter ID of a patch byte (0..144)
    inline constexpr const char* sources[4] = { "wheel", "foot", "breath", "touch" };
}

class MarleyverseProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MarleyverseProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Marleyverse-001"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Patch library (message thread)
    static constexpr int kUserBank = dx7::kNumBanks; // comes after the built-in banks
    static juce::String bankName (int bank)
    {
        if (bank == kUserBank) return "Your .syx";
        return kUserBank == 1 ? juce::String ("DREAM") : "ROM " + juce::String (bank / 2 + 1) + (bank % 2 ? "B" : "A");
    }
    void loadVoice (int bank, int voice);
    void loadPatch (const dx7::Patch&);
    void stepVoice (int delta);
    juce::String voiceName (int bank, int voice) const;
    juce::String currentName() const { return patchName; }
    int currentBank() const { return bankIndex; }
    int currentVoice() const { return voiceIndex; }
    bool hasUserBank() const { return userBank.getSize() == 4096; }
    juce::Result importSysex (const juce::File&);
    dx7::Patch currentPatch() const;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboard;
    int keyOctave = 0; // octave shift of the on-screen and computer keyboard, -3 to 3

    // Chord pads played from MIDI. Pads: Dim, Min, Maj, Sus, 6, m7, M7, 9.
    // A pad is mapped to -1 (nothing), 0-127 (a note) or 128-255 (a controller).
    static constexpr int kNumPads = 8;
    int padMapping (int pad) const { return padMap[(size_t) pad]; }
    void setPadMapping (int pad, int source); // a source plays one pad only
    std::atomic<int> learningPad { -1 };      // the next note or controller is given to this pad
    // Chord slots: one controller pad each, playing a whole chord. They use triggers kNumPads and up.
    static constexpr int kNumSlots = 16, kNumTriggers = kNumPads + kNumSlots, kSlotNotes = 8;
    std::atomic<int> capturingSlot { -1 };    // records what is played into this slot
    void startCapture (int slot);
    std::vector<int> slotNotes (int slot) const;
    void clearSlot (int slot);
    std::atomic<bool> padHold { false };      // pads act only while pressed, instead of switching
    static juce::String sourceName (int source);
    void applyPads();                         // hands the pads' state to the host's parameters (message thread)

    // Meters read by the interface
    std::array<std::atomic<float>, 6> opMeter {};
    std::atomic<float> outputMeter { 0 };
    std::atomic<int> voicesPlaying { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void handleMidi (const juce::MidiMessage&);
    void timerCallback() override { applyPads(); }
    void readPads (const juce::MidiBuffer&);
    void pressPad (int pad, bool down, int velocity);
    void releaseSlot (int slot);
    void noteCaptured (int key, const int* notes, int count);
    void keyReleased (int key);
    void chordOn (int root, int velocity);
    void chordOff (int root);
    dx7::Settings readSettings() const;
    int value (const char* id) const { return juce::roundToInt (state.getRawParameterValue (id)->load()); }

    dx7::Engine engine;
    dx7::Resampler resampler;
    std::array<std::atomic<float>*, 145> patchValues {};
    std::array<std::atomic<float>*, 34> globalValues {};
    std::array<float, 34> lastGlobals {};
    dx7::Patch livePatch {};
    std::atomic<bool> cutVoices { false };
    juce::SmoothedValue<float> gain;

    struct Chord { std::array<int, 8> notes {}; int count = 0; };
    std::array<Chord, 128> chords {};

    // The audio thread's own chord settings, so a pad counts for the very next note.
    // Order: chord on, type, 6, m7, M7, 9
    std::array<int, 6> chordNow { 0, 2, 0, 0, 0, 0 };
    std::array<std::atomic<int>, 6> chordOut {};
    std::atomic<bool> chordChanged { false };
    std::array<std::atomic<int>, kNumTriggers> padMap;
    std::array<bool, kNumTriggers> padDown {};
    struct PadEvent { int sample, pad; bool down; int velocity; };
    std::array<std::array<std::atomic<int>, kSlotNotes>, kNumSlots> slots; // -1 = no note
    struct Sounding { std::array<int, kSlotNotes> notes {}; int count = 0, source = -1; };
    std::array<Sounding, kNumSlots> sounding {};
    // capture, on the audio thread
    std::array<bool, 128> captureKeys {};
    std::array<int, kSlotNotes> captured {};
    int numCaptured = 0, captureFor = -1;
    std::array<PadEvent, 256> padEvents;
    int numPadEvents = 0;
    juce::MidiBuffer notPads;

    juce::String patchName;
    int bankIndex = 0, voiceIndex = 10;
    juce::MemoryBlock userBank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MarleyverseProcessor)
};
