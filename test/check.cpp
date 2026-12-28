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
    base.reset(); std::cout << (fails ? "FAILED" : "ALL PASSED") << std::endl; return fails;
}
