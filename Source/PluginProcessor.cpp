#include "PluginProcessor.h"
#include "Voices.h"
#include "PluginEditor.h"

namespace
{
const char* const opIds[21] = { "r1","r2","r3","r4","l1","l2","l3","l4","bp","ld","rd","lc","rc","rs","ams","vel","level","mode","coarse","fine","detune" };
const char* const opNames[21] = { "Rate 1","Rate 2","Rate 3","Rate 4","EG Level 1","EG Level 2","EG Level 3","EG Level 4","Breakpoint","Left Depth","Right Depth",
                                  "Left Curve","Right Curve","Rate Scaling","Amp Mod Sens","Velocity Sens","Output Level","Fixed Freq","Coarse","Fine","Detune" };
const char* const globalIds[19] = { "pr1","pr2","pr3","pr4","pl1","pl2","pl3","pl4","algorithm","feedback","oscsync","lfospeed","lfodelay","lfopmd","lfoamd","lfosync","lfowave","lfopms","transpose" };
const char* const globalNames[19] = { "Pitch Rate 1","Pitch Rate 2","Pitch Rate 3","Pitch Rate 4","Pitch Level 1","Pitch Level 2","Pitch Level 3","Pitch Level 4",
                                      "Algorithm","Feedback","Osc Key Sync","LFO Speed","LFO Delay","LFO Pitch Depth","LFO Amp Depth","LFO Key Sync","LFO Wave","Pitch Mod Sens","Transpose" };

// Settings that are not part of a DX7 voice, in the order readSettings() uses
const char* const settingIds[] = { "volume","vintage","mono","bendrange","bendstep","portatime","portamode","gliss","tune",
                                   "wheel","wheelP","wheelA","wheelE", "foot","footP","footA","footE",
                                   "breath","breathP","breathA","breathE", "touch","touchP","touchA","touchE",
                                   "chord","chordtype","ext6","extm7","extM7","ext9","voicing" };

juce::String curveText (int v) { static const char* n[4] = { "-LIN", "-EXP", "+EXP", "+LIN" }; return n[juce::jlimit (0, 3, v)]; }
juce::String waveText (int v)  { static const char* n[6] = { "TRI", "SAW DN", "SAW UP", "SQUARE", "SINE", "S&H" }; return n[juce::jlimit (0, 5, v)]; }

juce::String displayText (int index, int v)
{
    if (index < 126)
        switch (index % 21)
        {
            case 8:  return juce::MidiMessage::getMidiNoteName (v + 21, true, true, 3);
            case 11: case 12: return curveText (v);
            case 17: return v ? "FIXED" : "RATIO";
            case 20: return (v > 7 ? "+" : "") + juce::String (v - 7);
            default: return juce::String (v);
        }
    switch (index)
    {
        case 134: return juce::String (v + 1);
        case 142: return waveText (v);
        case 144: return (v > 24 ? "+" : "") + juce::String (v - 24);
        default:  return juce::String (v);
    }
}
} // namespace

juce::String ids::patch (int i)
{
    if (i < 126) return "op" + juce::String (6 - i / 21) + "_" + opIds[i % 21];
    return globalIds[i - 126];
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout MarleyverseProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout out;
    const auto init = dx7::unpackVoice (dx7::kBuiltInVoices + 10 * 128);

    auto addInt = [&out] (const String& id, const String& name, int lo, int hi, int def, std::function<String (int, int)> text = {})
    {
        auto attr = AudioParameterIntAttributes();
        if (text) attr = attr.withStringFromValueFunction (std::move (text));
        out.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def, attr));
    };
    auto addBool = [&out] (const String& id, const String& name, bool def)
    { out.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    // The performance controls come first so that hosts list them first
    out.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (-48.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    addBool ("vintage", "Vintage DAC", true);
    addBool ("mono", "Mono", false);
    addInt ("bendrange", "Bend Range", 0, 12, 2);
    addInt ("bendstep", "Bend Step", 0, 12, 0);
    addInt ("portatime", "Portamento Time", 0, 99, 0);
    addBool ("portamode", "Portamento Mode", false);
    addBool ("gliss", "Glissando", false);
    addInt ("tune", "Master Tune", -256, 255, 0);
    const char* const names[4] = { "Mod Wheel", "Foot", "Breath", "Aftertouch" };
    for (int i = 0; i < 4; ++i)
    {
        const String id = ids::sources[i];
        addInt (id, String (names[i]) + " Range", 0, 99, i == 0 ? 50 : 0);
        addBool (id + "P", String (names[i]) + " > Pitch", i == 0);
        addBool (id + "A", String (names[i]) + " > Amp", false);
        addBool (id + "E", String (names[i]) + " > EG Bias", false);
    }
    addBool ("chord", "Chord", false);
    addInt ("chordtype", "Chord Type", 0, 3, 2, [] (int v, int) { static const char* n[4] = { "Dim", "Min", "Maj", "Sus" }; return String (n[jlimit (0, 3, v)]); });
    addBool ("ext6", "Chord 6", false);
    addBool ("extm7", "Chord m7", false);
    addBool ("extM7", "Chord M7", false);
    addBool ("ext9", "Chord 9", false);
    addInt ("voicing", "Chord Voicing", -8, 8, 0);

    for (int i = 126; i < 145; ++i)
        addInt (ids::patch (i), globalNames[i - 126], 0, dx7::paramMax (i), init[(size_t) i], [i] (int v, int) { return displayText (i, v); });
    for (int op = 1; op <= 6; ++op)
        for (int k = 0; k < 21; ++k)
        {
            const int i = (6 - op) * 21 + k;
            addInt (ids::patch (i), "OP" + String (op) + " " + opNames[k], 0, dx7::paramMax (i), init[(size_t) i], [i] (int v, int) { return displayText (i, v); });
        }
    return out;
}

MarleyverseProcessor::MarleyverseProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "MARLEYVERSE", layout())
{
    for (int i = 0; i < 145; ++i) patchValues[(size_t) i] = state.getRawParameterValue (ids::patch (i));
    int n = 0;
    for (auto* id : settingIds) globalValues[(size_t) n++] = state.getRawParameterValue (id);
    lastGlobals.fill (-9999.0f);
    patchName = voiceName (0, 10);
}

//==============================================================================
void MarleyverseProcessor::prepareToPlay (double sampleRate, int)
{
    engine.reset();
    resampler.prepare (sampleRate);
    setLatencySamples (resampler.latencySamples (sampleRate));
    gain.reset (sampleRate, 0.02);
    lastGlobals.fill (-9999.0f);
    livePatch.fill (255);
    chords.fill ({});
}

bool MarleyverseProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

dx7::Settings MarleyverseProcessor::readSettings() const
{
    dx7::Settings s;
    s.vintage = value ("vintage"); s.mono = value ("mono");
    s.bendRange = value ("bendrange"); s.bendStep = value ("bendstep");
    s.portaTime = value ("portatime"); s.portaMode = value ("portamode"); s.glissando = value ("gliss");
    s.masterTune = value ("tune");
    dx7::ModSource* m[4] = { &s.wheel, &s.foot, &s.breath, &s.aftertouch };
    for (int i = 0; i < 4; ++i)
    {
        const size_t k = 9 + (size_t) i * 4;
        *m[i] = { juce::roundToInt (globalValues[k]->load()), globalValues[k + 1]->load() > 0.5f, globalValues[k + 2]->load() > 0.5f, globalValues[k + 3]->load() > 0.5f };
    }
    return s;
}

void MarleyverseProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboard.processNextMidiBuffer (midi, 0, n, true);

    // Follow parameter changes
    constexpr size_t numSettings = std::size (settingIds);
    bool changed = false;
    for (size_t i = 0; i < numSettings; ++i)
        if (const float v = globalValues[i]->load(); v != lastGlobals[i]) { changed = changed || i > 0; lastGlobals[i] = v; }
    if (changed) engine.setSettings (readSettings());

    dx7::Patch p = livePatch;
    for (size_t i = 0; i < 145; ++i) p[i] = (uint8_t) juce::roundToInt (patchValues[i]->load());
    const bool cut = cutVoices.exchange (false);
    if (cut || p != livePatch) { engine.setPatch (p, cut); livePatch = p; }

    gain.setTargetValue (juce::Decibels::decibelsToGain (globalValues[0]->load(), -48.0f) * 0.6f);

    auto* left = buffer.getWritePointer (0);
    auto it = midi.cbegin();
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        for (; it != midi.cend() && (*it).samplePosition <= i; ++it) handleMidi ((*it).getMessage());
        left[i] = resampler.next ([this] { return engine.renderSample(); }) * gain.getNextValue();
        peak = juce::jmax (peak, std::abs (left[i]));
    }
    for (; it != midi.cend(); ++it) handleMidi ((*it).getMessage());
    for (int c = 1; c < buffer.getNumChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);
    midi.clear();

    outputMeter = juce::jmax (peak, outputMeter.load() * 0.9f);
    voicesPlaying = engine.activeVoices();
    for (int op = 0; op < 6; ++op)
        opMeter[(size_t) op] = 1.0f - juce::jlimit (0.0f, 1.0f, (float) engine.envelopeLevel (engine.lastVoice(), 5 - op) / 3000.0f);
}

void MarleyverseProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                 chordOn (m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff())           chordOff (m.getNoteNumber());
    else if (m.isPitchWheel())        engine.pitchBend (m.getPitchWheelValue());
    else if (m.isChannelPressure())   engine.aftertouch (m.getChannelPressureValue());
    else if (m.isController())
    {
        engine.controller (m.getControllerNumber(), m.getControllerValue());
        if (m.isAllNotesOff() || m.isAllSoundOff()) chords.fill ({});
    }
}

// One key plays a chord: type (Dim, Min, Maj, Sus), added notes, then inversions
void MarleyverseProcessor::chordOn (int root, int velocity)
{
    auto& c = chords[(size_t) root];
    if (c.count > 0) chordOff (root);
    c.count = 0;
    c.notes[(size_t) c.count++] = root;
    if (globalValues[25]->load() > 0.5f)
    {
        static constexpr int triads[4][2] = { { 3, 6 }, { 3, 7 }, { 4, 7 }, { 5, 7 } };
        const auto& t = triads[juce::jlimit (0, 3, juce::roundToInt (globalValues[26]->load()))];
        c.notes[(size_t) c.count++] = root + t[0];
        c.notes[(size_t) c.count++] = root + t[1];
        static constexpr int added[4] = { 9, 10, 11, 14 };
        for (size_t i = 0; i < 4; ++i)
            if (globalValues[27 + i]->load() > 0.5f) c.notes[(size_t) c.count++] = root + added[i];

        const int voicing = juce::roundToInt (globalValues[31]->load());
        for (int i = 0; i < std::abs (voicing); ++i)
        {
            std::sort (c.notes.begin(), c.notes.begin() + c.count);
            if (voicing > 0) c.notes[0] += 12; else c.notes[(size_t) c.count - 1] -= 12;
        }
    }
    for (int i = 0; i < c.count; ++i)
    {
        auto& note = c.notes[(size_t) i];
        while (note > 127) note -= 12;
        while (note < 0) note += 12;
        engine.noteOn (note, velocity);
    }
}

void MarleyverseProcessor::chordOff (int root)
{
    auto& c = chords[(size_t) root];
    for (int i = 0; i < c.count; ++i) engine.noteOff (c.notes[(size_t) i]);
    c.count = 0;
}

//==============================================================================
juce::String MarleyverseProcessor::voiceName (int bank, int voice) const
{
    const uint8_t* data = bank == kUserBank ? (hasUserBank() ? static_cast<const uint8_t*> (userBank.getData()) : nullptr)
                                            : dx7::kBuiltInVoices + bank * 4096;
    if (data == nullptr) return {};
    juce::String s;
    for (int i = 0; i < 10; ++i)
    {
        const auto c = (juce::juce_wchar) (data[voice * 128 + 118 + i] & 127);
        s << juce::String::charToString (c >= 32 && c < 127 ? c : ' ');
    }
    return s.trimEnd();
}

void MarleyverseProcessor::loadPatch (const dx7::Patch& p)
{
    for (int i = 0; i < 145; ++i)
        if (auto* param = state.getParameter (ids::patch (i)))
        {
            const float v = param->convertTo0to1 ((float) p[(size_t) i]);
            if (! juce::approximatelyEqual (v, param->getValue())) param->setValueNotifyingHost (v);
        }
    cutVoices = true;
}

void MarleyverseProcessor::loadVoice (int bank, int voice)
{
    if (bank == kUserBank && ! hasUserBank()) return;
    bankIndex = juce::jlimit (0, kUserBank, bank);
    voiceIndex = juce::jlimit (0, 31, voice);
    const uint8_t* data = bankIndex == kUserBank ? static_cast<const uint8_t*> (userBank.getData()) : dx7::kBuiltInVoices + bankIndex * 4096;
    patchName = voiceName (bankIndex, voiceIndex);
    loadPatch (dx7::unpackVoice (data + voiceIndex * 128));
}

void MarleyverseProcessor::stepVoice (int delta)
{
    const int total = (kUserBank + (hasUserBank() ? 1 : 0)) * 32;
    const int i = (bankIndex * 32 + voiceIndex + delta + total) % total;
    loadVoice (i / 32, i % 32);
}

dx7::Patch MarleyverseProcessor::currentPatch() const
{
    dx7::Patch p {};
    for (size_t i = 0; i < 145; ++i) p[i] = (uint8_t) juce::roundToInt (patchValues[i]->load());
    return p;
}

// Accepts a 32-voice bank (4104 bytes, or 4096 without header) or one voice (163 bytes)
juce::Result MarleyverseProcessor::importSysex (const juce::File& file)
{
    if (file.getSize() > 1 << 20) return juce::Result::fail ("File is too large");
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data)) return juce::Result::fail ("Could not read the file");
    const auto* d = static_cast<const uint8_t*> (data.getData());
    const size_t size = data.getSize();

    for (size_t i = 0; i + 4102 <= size; ++i)
        if (d[i] == 0xF0 && d[i + 1] == 0x43 && d[i + 3] == 0x09 && d[i + 4] == 0x20 && d[i + 5] == 0x00)
        {
            userBank = juce::MemoryBlock (d + i + 6, 4096);
            loadVoice (kUserBank, 0);
            return juce::Result::ok();
        }
    for (size_t i = 0; i + 161 <= size; ++i)
        if (d[i] == 0xF0 && d[i + 1] == 0x43 && d[i + 3] == 0x00 && d[i + 4] == 0x01 && d[i + 5] == 0x1B)
        {
            dx7::Patch p;
            std::copy (d + i + 6, d + i + 6 + 155, p.begin());
            dx7::sanitise (p);
            patchName = juce::String (reinterpret_cast<const char*> (p.data()) + 145, 10).trimEnd();
            loadPatch (p);
            return juce::Result::ok();
        }
    if (size == 4096)
    {
        userBank = data;
        loadVoice (kUserBank, 0);
        return juce::Result::ok();
    }
    return juce::Result::fail ("Not a DX7 .syx file");
}

//==============================================================================
void MarleyverseProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("patchName", patchName, nullptr);
    tree.setProperty ("bank", bankIndex, nullptr);
    tree.setProperty ("voice", voiceIndex, nullptr);
    tree.setProperty ("octave", keyOctave, nullptr);
    if (hasUserBank()) tree.setProperty ("userBank", userBank.toBase64Encoding(), nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary (*xml, dest);
}

void MarleyverseProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (state.state.getType())) return;
    juce::MemoryBlock bank;
    if (bank.fromBase64Encoding (tree.getProperty ("userBank").toString()) && bank.getSize() == 4096) userBank = bank;
    patchName = tree.getProperty ("patchName", patchName).toString().substring (0, 10);
    bankIndex = juce::jlimit (0, hasUserBank() ? kUserBank : kUserBank - 1, (int) tree.getProperty ("bank", 0));
    voiceIndex = juce::jlimit (0, 31, (int) tree.getProperty ("voice", 10));
    keyOctave = juce::jlimit (-3, 3, (int) tree.getProperty ("octave", 0));
    state.replaceState (tree);
    cutVoices = true;
}

juce::AudioProcessorEditor* MarleyverseProcessor::createEditor() { return new MarleyverseEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MarleyverseProcessor(); }
