// Headless check of the whole plug-in: state, notes, chords, and interface snapshots.
#include "../Source/PluginEditor.h"
#include <iostream>
using namespace juce;
static int fails = 0;
static void expect (bool ok, const String& n) { std::cout << (ok ? "ok   " : "FAIL ") << n << std::endl; fails += ! ok; }
static float run (MarleyverseProcessor& p, MidiBuffer m, int blocks, AudioBuffer<float>* keep = nullptr)
{
    float peak = 0; AudioBuffer<float> b (2, 512);
    for (int i = 0; i < blocks; ++i) { b.clear(); p.processBlock (b, m); m.clear(); peak = jmax (peak, b.getMagnitude (0, 512)); if (keep) for (int c = 0; c < 2; ++c) keep->copyFrom (c, i * 512, b, c, 0, 512); }
    return peak;
}
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File out = File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "shots"); out.createDirectory();
    MarleyverseProcessor p; p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
    expect (run (p, {}, 4) < 1e-4f, "silent without notes");
    MidiBuffer on; on.addEvent (MidiMessage::noteOn (1, 60, (uint8) 100), 10);
    expect (run (p, on, 40) > 0.02f, "a note makes sound"); expect (p.voicesPlaying == 1, "one voice for one key");
    MidiBuffer off; off.addEvent (MidiMessage::noteOff (1, 60), 0); run (p, off, 500); expect (p.voicesPlaying == 0, "voice ends after release");
    p.state.getParameter ("chord")->setValueNotifyingHost (1); p.state.getParameter ("extm7")->setValueNotifyingHost (1);
    run (p, on, 10); expect (p.voicesPlaying == 4, "major chord with m7 plays four voices, got " + String (p.voicesPlaying.load()));
    p.state.getParameter ("chord")->setValueNotifyingHost (0); run (p, off, 500); expect (p.voicesPlaying == 0, "chord fully releases after switching mode");
    int bad = 0;
    for (int i = 0; i < 32 * dx7::kNumBanks; ++i) { p.loadVoice (i / 32, i % 32); auto want = dx7::unpackVoice (dx7::kBuiltInVoices + i * 128); auto got = p.currentPatch(); for (int k = 0; k < 145; ++k) if (want[(size_t) k] != got[(size_t) k]) { ++bad; break; } }
    expect (bad == 0, "all " + String (32 * dx7::kNumBanks) + " voices load exactly");
    p.loadVoice (0, 25); MemoryBlock st; p.getStateInformation (st); MarleyverseProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
    expect (q.currentName() == p.voiceName (0, 25) && q.currentPatch() == p.currentPatch(), "state restores: " + q.currentName());
    MemoryBlock syx; const uint8 head[] = { 0xF0, 0x43, 0, 9, 0x20, 0 }; syx.append (head, 6); syx.append (dx7::kBuiltInVoices + 4096 * (dx7::kNumBanks - 1), 4096); const uint8 tail[] = { 0, 0xF7 }; syx.append (tail, 2);
    auto f = File::createTempFile (".syx"); f.replaceWithData (syx.getData(), syx.getSize()); expect (p.importSysex (f).wasOk() && p.currentName() == p.voiceName (dx7::kNumBanks - 1, 0), "syx bank import: " + p.currentName());
    f.replaceWithText ("nope"); expect (p.importSysex (f).failed(), "bad file refused"); f.deleteFile();

    p.loadVoice (0, 10); std::unique_ptr<AudioProcessorEditor> base (p.createEditor()); auto* e = dynamic_cast<MarleyverseEditor*> (base.get()); e->setSize (1200, 800);
    MidiBuffer chord; for (int n : { 48, 60, 64, 67, 71 }) chord.addEvent (MidiMessage::noteOn (1, n, (uint8) 100), 0); run (p, chord, 8);
    const char* names[] = { "sounds", "operators", "voice", "play" };
    for (int i = 0; i < 4; ++i)
    {
        e->showPage (i); if (i == 1) e->selectOperator (2); if (i == 3) { p.state.getParameter ("chord")->setValueNotifyingHost (1); }
        MessageManager::getInstance()->runDispatchLoopUntil (120);
        auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f); auto file = out.getChildFile (String (names[i]) + ".png"); file.deleteFile(); FileOutputStream os (file); PNGImageFormat().writeImageToStream (img, os);
    }
    // Z and X: octave of the computer keyboard
    p.state.getParameter ("chord")->setValueNotifyingHost (0); MidiBuffer clear; clear.addEvent (MidiMessage::allNotesOff (1), 0); run (p, clear, 900);
    auto& keys = e->keys(); auto& ks = p.keyboard; auto none = [] (int) { return false; }; auto first = [] (int i) { return i == 0; };
    ks.reset(); keys.playKeys (first); expect (ks.isNoteOn (1, 60), "A plays C3"); run (p, {}, 4); expect (p.voicesPlaying == 1, "typed note sounds");
    expect (e->keyPressed (KeyPress ('x')) && p.keyOctave == 1, "X goes up"); keys.playKeys (first); expect (ks.isNoteOn (1, 60) && ! ks.isNoteOn (1, 72), "held note keeps its pitch");
    keys.playKeys (none); expect (! ks.isNoteOn (1, 60), "held note ends after the octave change");
    keys.playKeys (first); expect (ks.isNoteOn (1, 72), "A plays C4 after X"); keys.playKeys (none);
    e->keyPressed (KeyPress ('z')); e->keyPressed (KeyPress ('z')); keys.playKeys (first); expect (ks.isNoteOn (1, 48) && p.keyOctave == -1, "Z goes down to C2"); keys.playKeys (none);
    expect (! e->keyPressed (KeyPress ('z', ModifierKeys::commandModifier, 0)) && p.keyOctave == -1, "Cmd+Z is left for the host");
    for (int i = 0; i < 9; ++i) e->keyPressed (KeyPress ('x')); expect (p.keyOctave == 3 && keys.getRangeEnd() <= 127, "stops at +3");
    MemoryBlock os; p.getStateInformation (os); MarleyverseProcessor r; r.setStateInformation (os.getData(), (int) os.getSize()); expect (r.keyOctave == 3, "octave is saved");
    { auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f); auto file = out.getChildFile ("octave.png"); file.deleteFile(); FileOutputStream s (file); PNGImageFormat().writeImageToStream (img, s); }
    // Chord pads from MIDI
    {
        auto on = [&] (int n) { return MidiMessage::noteOn (1, n, (uint8) 100); }; auto off = [] (int n) { return MidiMessage::noteOff (1, n); }; auto cc = [] (int c, int v) { return MidiMessage::controllerEvent (1, c, v); };
        auto send = [&] (std::initializer_list<MidiMessage> list, int blocks = 2) { MidiBuffer b; int t = 0; for (auto& m : list) b.addEvent (m, t++); run (p, b, blocks); p.applyPads(); };
        auto val = [&] (const char* id) { return roundToInt (p.state.getRawParameterValue (id)->load()); };
        for (auto* id : { "chord", "ext6", "extm7", "extM7", "ext9" }) p.state.getParameter (id)->setValueNotifyingHost (0);
        ks.reset(); send ({ MidiMessage::allNotesOff (1) }, 900);
        e->setMidiMode (true); e->learnPad (1); send ({ on (36) }); expect (p.padMapping (1) == 36 && p.learningPad == -1 && p.voicesPlaying == 0 && val ("chord") == 0, "Min learns note C1 without playing it"); send ({ off (36) });
        e->learnPad (5); send ({ cc (20, 127), cc (20, 0) }); expect (p.padMapping (5) == 128 + 20 && val ("extm7") == 0, "m7 learns CC 20");
        { auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f); auto file = out.getChildFile ("midi.png"); file.deleteFile(); FileOutputStream s (file); PNGImageFormat().writeImageToStream (img, s); }
        e->setMidiMode (false);
        send ({ on (36), on (60) }); expect (p.voicesPlaying == 3 && val ("chord") == 1 && val ("chordtype") == 1, "pad and key in the same block play a minor chord");
        expect (! ks.isNoteOn (1, 36), "pad note stays off the keyboard"); send ({ off (36), off (60) }, 900);
        send ({ cc (20, 127), cc (20, 0), on (60) }); expect (p.voicesPlaying == 4 && val ("extm7") == 1, "m7 pad adds a voice"); send ({ off (60) }, 900);
        send ({ on (36), off (36), cc (20, 127), cc (20, 0), on (60) }); expect (p.voicesPlaying == 1 && val ("chord") == 0 && val ("extm7") == 0, "second press turns both off"); send ({ off (60) }, 900);
        p.padHold = true; send ({ on (36), on (60) }); expect (p.voicesPlaying == 3 && val ("chord") == 1, "hold: chord while pressed"); send ({ off (36) }); expect (val ("chord") == 0, "hold: ends on release"); send ({ off (60) }, 900);
        MemoryBlock ms; p.getStateInformation (ms); MarleyverseProcessor r2; r2.setStateInformation (ms.getData(), (int) ms.getSize()); expect (r2.padMapping (1) == 36 && r2.padMapping (5) == 148 && r2.padMapping (0) == -1 && r2.padHold, "mapping is saved");
        e->setMidiMode (true); e->learnPad (0); send ({ on (36), off (36) }); expect (p.padMapping (0) == 36 && p.padMapping (1) == -1, "a key belongs to one pad"); e->learnPad (0); e->learnPad (0); expect (p.padMapping (0) == -1, "clicking twice clears"); e->setMidiMode (false);
        send ({ on (36) }); expect (p.voicesPlaying == 1, "a cleared key plays again"); send ({ off (36) }, 900); expect (p.voicesPlaying == 0, "no stuck notes");
    }
    // One chord per controller pad
    {
        auto on = [&] (int n) { return MidiMessage::noteOn (1, n, (uint8) 100); }; auto off = [] (int n) { return MidiMessage::noteOff (1, n); };
        auto send = [&] (std::initializer_list<MidiMessage> list, int blocks = 2) { MidiBuffer b; int t = 0; for (auto& m : list) b.addEvent (m, t++); run (p, b, blocks); p.applyPads(); };
        p.padHold = true; ks.reset(); for (int i = 0; i < 8; ++i) p.setPadMapping (i, -1);
        p.state.getParameter ("chord")->setValueNotifyingHost (0); send ({ MidiMessage::allNotesOff (1) }, 900);
        e->showPage (4); e->programSlot (0);
        send ({ on (60), on (64), on (67) }); send ({ off (60), off (64), off (67) }); expect (p.slotNotes (0) == std::vector<int> { 60, 64, 67 } && p.learningPad == 8, "slot records the chord played");
        send ({ on (36), off (36) }, 900); expect (p.padMapping (8) == 36 && p.voicesPlaying == 0, "then takes the pad, silently");
        send ({ on (36) }); expect (p.voicesPlaying == 3, "the pad plays the whole chord"); send ({ off (36) }, 900); expect (p.voicesPlaying == 0, "and lets go");
        p.state.getParameter ("chord")->setValueNotifyingHost (1); p.state.getParameter ("chordtype")->setValueNotifyingHost (p.state.getParameter ("chordtype")->convertTo0to1 (1)); p.state.getParameter ("extm7")->setValueNotifyingHost (1); run (p, {}, 2);
        e->programSlot (1); send ({ on (57) }); send ({ off (57) }); send ({ on (37), off (37) }, 900); expect (p.slotNotes (1) == std::vector<int> { 57, 60, 64, 67 } && p.padMapping (9) == 37, "one key in chord mode records Am7");
        send ({ on (37) }); expect (p.voicesPlaying == 4, "chord slot is not expanded again"); send ({ off (37) }, 900);
        p.state.getParameter ("chord")->setValueNotifyingHost (0); run (p, {}, 2);
        p.padHold = false; // controller pads send notes of about 30 ms
        send ({ on (36), off (36) }, 40); expect (p.voicesPlaying == 3, "a short tap leaves the chord ringing");
        send ({ on (37), off (37) }, 900); expect (p.voicesPlaying == 4, "another pad replaces it");
        send ({ on (37), off (37) }, 900); expect (p.voicesPlaying == 0, "the same pad stops it");
        send ({ on (36), off (36) }, 3); p.padHold = true; send ({}, 900); expect (p.voicesPlaying == 0, "turning HOLD on lets a ringing chord go");
        { e->showPage (4); MessageManager::getInstance()->runDispatchLoopUntil (3200); auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f); auto file = out.getChildFile ("pads.png"); file.deleteFile(); FileOutputStream s (file); PNGImageFormat().writeImageToStream (img, s); }
        MemoryBlock ms; p.getStateInformation (ms); MarleyverseProcessor r3; r3.setStateInformation (ms.getData(), (int) ms.getSize()); expect (r3.slotNotes (0) == p.slotNotes (0) && r3.slotNotes (1) == p.slotNotes (1) && r3.padMapping (9) == 37 && r3.slotNotes (2).empty(), "slots are saved");
        e->programSlot (2); send ({ on (62) }); e->programSlot (2); send ({ off (62) }); e->programSlot (2); send ({ on (65) }); send ({ off (65) }); expect (p.slotNotes (2) == std::vector<int> { 65 }, "a cancelled recording is forgotten"); e->clearSlot (2);
        send ({ on (36) }); e->clearSlot (0); send ({}, 900); expect (p.voicesPlaying == 0 && p.slotNotes (0).empty(), "clearing a sounding slot leaves no stuck note"); send ({ off (36) }, 900);
        e->clearSlot (1); expect (p.padMapping (9) == -1, "clear frees the pad");
    }
    base.reset(); std::cout << (fails ? "FAILED" : "ALL PASSED") << std::endl; return fails;
}
