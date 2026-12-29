#pragma once
#include "DreamScene.h"
#include "PluginProcessor.h"

namespace dream
{
class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Font getLabelFont (juce::Label&) override;
};

// Round translucent button with the caption underneath
class DotButton : public juce::Button
{
public:
    DotButton (const juce::String& text, juce::Colour lit) : juce::Button (text), colour (lit) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    juce::Colour colour;
};

// Concave chord pad
class PadButton : public juce::Button
{
public:
    explicit PadButton (const juce::String& text) : juce::Button (text) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool, bool) override;
    void showSource (const juce::String& text, bool waiting); // MIDI mode; an empty text leaves it
private:
    juce::String source;
    bool learning = false;
};

// Knob or switch bound to one parameter
class Control : public juce::Component
{
public:
    Control (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& caption, juce::Colour);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    juce::String title;
    juce::Slider knob;
    juce::ToggleButton toggle;
    bool isSwitch = false;
    juce::String shown;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleLink;
};

class Keys : public juce::MidiKeyboardComponent
{
public:
    explicit Keys (juce::MidiKeyboardState&);
    void drawWhiteNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour, juce::Colour) override;
    void drawBlackNote (int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour) override;

    // Playing from the computer keyboard: A is C, and Z / X move everything an octave
    void setOctave (int shift);
    static bool isNoteKey (const juce::KeyPress&);
    void playKeys (const std::function<bool (int)>& isDown);
    bool keyStateChanged (bool) override;
    bool keyPressed (const juce::KeyPress&) override { return false; } // the editor handles it
    void focusLost (FocusChangeType) override;
private:
    static constexpr const char* layout = "awsedftgyhujkolp;";
    std::array<int, 17> held; // note each key started, so it ends the same note after an octave change
    int base = 60;
    juce::MidiKeyboardState& notes;
};

void drawAlgorithm (juce::Graphics&, juce::Rectangle<float>, int algorithm, int selectedOp, const std::array<std::atomic<float>, 6>* meters);
juce::uint8 carriers (int algorithm); // bit n = operator n+1
}

class MarleyverseEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit MarleyverseEditor (MarleyverseProcessor&);
    ~MarleyverseEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (dream::deep); }
    void showPage (int);
    void selectOperator (int);
    void setMidiMode (bool);
    void learnPad (int);
    void programSlot (int);
    void clearSlot (int);
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    void focusOfChildComponentChanged (FocusChangeType) override;
    dream::Keys& keys();
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    static constexpr int kWidth = 1200, kHeight = 800;

private:
    struct Stage; struct Screen; struct SoundsPage; struct OperatorsPage; struct VoicePage; struct PlayPage; struct PadsPage;
    void timerCallback() override;
    void openFile();
    void import (const juce::File&);
    void showMessage (const juce::String&, int ticks);
    int messageTicks = 0;
    bool midiMode = false;
    int lastLearning = -1, lastCapturing = -1;

    MarleyverseProcessor& processor;
    dream::Look look;
    std::unique_ptr<Stage> stage;
    std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MarleyverseEditor)
};
