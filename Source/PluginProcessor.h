#pragma once
#include "Dx7Engine.h"
#include "Voices.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace ids
{
    juce::String patch (int index); // parameter ID of a patch byte (0..144)
    inline constexpr const char* sources[4] = { "wheel", "foot", "breath", "touch" };
}

class MarleyverseProcessor : public juce::AudioProcessor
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

    // Meters read by the interface
    std::array<std::atomic<float>, 6> opMeter {};
    std::atomic<float> outputMeter { 0 };
    std::atomic<int> voicesPlaying { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void handleMidi (const juce::MidiMessage&);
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

    juce::String patchName;
    int bankIndex = 0, voiceIndex = 10;
    juce::MemoryBlock userBank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MarleyverseProcessor)
};
