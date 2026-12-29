#include "PluginEditor.h"
#include "Dx7Tables.h"
#include <cmath>

using namespace juce;
using APVTS = AudioProcessorValueTreeState;

namespace dream
{
//==============================================================================
Look::Look()
{
    setColour (Slider::textBoxTextColourId, Colours::white);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Label::textColourId, Colours::white);
    setColour (TextEditor::backgroundColourId, ink);
    setColour (TextEditor::textColourId, Colours::white);
    setColour (Slider::rotarySliderFillColourId, pink);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
}

Font Look::getLabelFont (Label&) { return screen (18); }

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat();
    const float r = jmin (area.getWidth(), area.getHeight()) / 2 - 3;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);

    Path track, value;
    track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
    g.setColour (ink.withAlpha (0.55f)); g.strokePath (track, PathStrokeType (3.4f, PathStrokeType::curved, PathStrokeType::rounded));
    const bool bipolar = s.getMinimum() < 0;
    value.addCentredArc (c.x, c.y, r, r, 0, bipolar ? (a0 + a1) / 2 : a0, angle, true);
    g.setColour (accent); g.strokePath (value, PathStrokeType (3.4f, PathStrokeType::curved, PathStrokeType::rounded));

    const float k = r - 5;
    g.setColour (Colour (0xff412c62)); g.fillEllipse (c.x - k, c.y - k, k * 2, k * 2);
    Path needle; needle.addRoundedRectangle (-1.5f, -k + 2, 3, k * 0.55f, 1.5f);
    g.setColour (Colours::white); g.fillPath (needle, AffineTransform::rotation (angle).translated (c));
}

void Look::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().withSizeKeepingCentre (42, 22);
    const bool on = b.getToggleState();
    g.setColour (on ? orange.withAlpha (0.92f) : ink.withAlpha (0.55f)); g.fillRoundedRectangle (r, 11);
    g.setColour (Colours::white.withAlpha (over ? 0.7f : 0.35f)); g.drawRoundedRectangle (r.reduced (0.6f), 11, 1.2f);
    const float x = on ? r.getRight() - 20 : r.getX() + 2;
    g.setGradientFill (ColourGradient (Colours::white, x, r.getY(), lilac, x, r.getBottom(), false)); g.fillEllipse (x, r.getY() + 2, 18, 18);
}

void DotButton::paintButton (Graphics& g, bool over, bool down)
{
    auto a = getLocalBounds().toFloat();
    const auto text = a.removeFromBottom (18);
    const auto dot = a.withSizeKeepingCentre (28, 28).translated (0, down ? 1.0f : 0);
    const bool on = getToggleState();
    const auto base = on ? colour : Colour (0xff6f5796);
    if (on) { g.setGradientFill (ColourGradient (colour.withAlpha (0.35f), dot.getCentreX(), dot.getCentreY(), colour.withAlpha (0.0f), dot.getCentreX() + 27, dot.getCentreY(), true)); g.fillEllipse (dot.expanded (11)); }
    g.setColour (on ? base : over ? base.brighter (0.25f) : base); g.fillEllipse (dot);
    if (hasKeyboardFocus (false)) { g.setColour (Colours::white); g.drawEllipse (dot.expanded (5), 1.5f); }
    g.setColour (Colours::white); g.setFont (label (12.5f)); g.drawText (getButtonText(), text, Justification::centred);
}

void PadButton::paintButton (Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (2);
    const bool on = getToggleState();
    const auto dish = r.reduced (3);
    g.setColour (on ? orange : Colour (0xff412c62).brighter (over ? 0.25f : 0.0f)); g.fillEllipse (dish);
    g.setColour (on ? ink : Colours::white); g.setFont (label (14));
    if (source.isEmpty()) { g.drawText (getButtonText(), r, Justification::centred); return; }
    g.drawText (getButtonText(), r.withTrimmedBottom (16), Justification::centred);
    g.setFont (screen (17)); g.setColour (on ? ink : mint); g.drawText (source, r.withTrimmedTop (22), Justification::centred);
    g.setColour (learning ? red : mint.withAlpha (0.45f)); g.drawEllipse (dish.reduced (0.8f), learning ? 2.6f : 1.2f);
}
void PadButton::showSource (const String& text, bool waiting)
{
    if (text == source && waiting == learning) return;
    source = text; learning = waiting; repaint();
}

//==============================================================================
Control::Control (APVTS& s, const String& id, const String& caption, Colour accent) : title (caption)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    const auto range = p->getNormalisableRange();
    isSwitch = range.end - range.start == 1.0f;
    if (isSwitch)
    {
        addAndMakeVisible (toggle); toggle.setTitle (p->getName (64));
        toggleLink = std::make_unique<APVTS::ButtonAttachment> (s, id, toggle);
    }
    else
    {
        addAndMakeVisible (knob);
        knob.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        knob.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        knob.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        knob.setColour (Slider::rotarySliderFillColourId, accent);
        knob.setTitle (p->getName (64));
        knobLink = std::make_unique<APVTS::SliderAttachment> (s, id, knob);
        knob.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
}
void Control::resized()
{
    auto r = getLocalBounds(); r.removeFromTop (16);
    toggle.setBounds (r.withTrimmedBottom (18)); knob.setBounds (r);
}
void Control::paint (Graphics& g)
{
    g.setColour (Colours::white.withAlpha (0.92f)); g.setFont (label (12)); g.drawText (title, 0, 0, getWidth(), 16, Justification::centred);
}

//==============================================================================
Keys::Keys (MidiKeyboardState& s) : MidiKeyboardComponent (s, horizontalKeyboard), notes (s)
{
    setColour (shadowColourId, Colours::transparentBlack);
    setColour (keySeparatorLineColourId, Colours::transparentBlack);
    setColour (whiteNoteColourId, ink);
    setAvailableRange (36, 96); setScrollButtonsVisible (false); setOctaveForMiddleC (3);
    setBlackNoteLengthProportion (0.6f); setVelocity (0.85f, true);
    clearKeyMappings(); held.fill (-1);
}
void Keys::setOctave (int shift)
{
    base = 60 + 12 * shift;
    const int low = jlimit (0, 60, base - 24);
    setAvailableRange (low, low + 60);
}
bool Keys::isNoteKey (const KeyPress& k)
{
    for (auto* c = layout; *c != 0; ++c) if (k == KeyPress (*c)) return true;
    return false;
}
void Keys::playKeys (const std::function<bool (int)>& isDown)
{
    for (int i = 0; i < (int) held.size(); ++i)
    {
        auto& note = held[(size_t) i];
        const bool down = isDown (i);
        if (down && note < 0) { note = base + i; notes.noteOn (getMidiChannel(), note, 0.85f); }
        else if (! down && note >= 0) { notes.noteOff (getMidiChannel(), note, 0.0f); note = -1; }
    }
}
bool Keys::keyStateChanged (bool)
{
    const auto before = held;
    playKeys ([] (int i) { return KeyPress (layout[i]).isCurrentlyDown(); });
    return held != before;
}
void Keys::focusLost (FocusChangeType t)
{
    playKeys ([] (int) { return false; });
    MidiKeyboardComponent::focusLost (t);
}
void Keys::drawWhiteNote (int n, Graphics& g, Rectangle<float> a, bool down, bool over, Colour, Colour)
{
    const auto r = a.reduced (1.2f, 0).withTrimmedBottom (down ? 0.0f : 3.0f);
    const auto top = down ? pink : Colour (0xff8d78ad), bottom = down ? orange : Colour (0xff3c2560);
    g.setGradientFill (ColourGradient (top.withAlpha (0.85f), 0, r.getY(), bottom.withAlpha (0.92f), 0, r.getBottom(), false));
    Path p; p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5, 5, false, false, true, true); g.fillPath (p);
    g.setColour (Colours::white.withAlpha (over ? 0.8f : 0.38f)); g.strokePath (p, PathStrokeType (1));
    if (n % 12 == 0) { g.setColour (Colours::white); g.setFont (screen (15)); g.drawText ("C" + String (n / 12 - 2), r.withTop (r.getBottom() - 20), Justification::centred); }
}
void Keys::drawBlackNote (int, Graphics& g, Rectangle<float> r, bool down, bool over, Colour)
{
    g.setGradientFill (ColourGradient (down ? pink : Colour (0xff25143c), 0, r.getY(), down ? red : Colour (0xff07030e), 0, r.getBottom(), false));
    Path p; p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 4, 4, false, false, true, true); g.fillPath (p);
    g.setColour (Colours::white.withAlpha (over ? 0.6f : 0.25f)); g.strokePath (p, PathStrokeType (1));
}

//==============================================================================
// Reads the routing of an algorithm out of the operator chip's own table
struct Routing { uint8_t mods[6] {}, feedback[6] {}, carriers = 0; };
static Routing routing (int algorithm)
{
    Routing r;
    uint8_t mem = 0, mod = 0, fb = 0, fbIn = 0;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < 6; ++i)
        {
            const int op = 5 - i;
            r.mods[op] = mod; r.feedback[op] = fbIn;
            const uint16_t a = dx7::kAlgorithm[algorithm][i];
            const auto self = (uint8_t) (1 << op);
            const auto sum = (uint8_t) ((a & 16 ? mem : 0) | (a & 32 ? self : 0));
            mod = fbIn = 0;
            switch (a & 7) { case 0: break; case 1: mod = self; break; case 2: mod = sum; break; case 3: mod = mem; break; case 4: mod = fb; break; default: fbIn = fb; break; }
            mem = sum;
            if (a & 8) fb = self;
            if (i == 5) r.carriers = mem;
        }
    return r;
}
uint8 carriers (int algorithm) { return routing (algorithm).carriers; }

void drawAlgorithm (Graphics& g, Rectangle<float> area, int algorithm, int selected, const std::array<std::atomic<float>, 6>* meters)
{
    const auto r = routing (algorithm);
    float x[6]; int depth[6] {}; bool placed[6] {}; int nextX = 0, maxDepth = 0;
    std::function<void (int, int)> deepen = [&] (int op, int d) { depth[op] = jmax (depth[op], d); maxDepth = jmax (maxDepth, d); for (int m = 0; m < 6; ++m) if (r.mods[op] & (1 << m)) deepen (m, d + 1); };
    std::function<void (int)> place = [&] (int op)
    {
        placed[op] = true; float sum = 0; int n = 0;
        for (int m = 0; m < 6; ++m) if ((r.mods[op] & (1 << m)) && ! placed[m]) { place (m); sum += x[m]; ++n; }
        x[op] = n ? sum / (float) n : (float) nextX++;
    };
    for (int op = 0; op < 6; ++op) if (r.carriers & (1 << op)) deepen (op, 0);
    for (int op = 0; op < 6; ++op) if (r.carriers & (1 << op)) place (op);

    const float cols = (float) jmax (1, nextX), rows = (float) maxDepth + 1;
    const float cw = jmin (area.getWidth() / cols, 54.0f), ch = jmin ((area.getHeight() - 10) / rows, 54.0f), size = jmin (cw, ch) * 0.62f;
    const float ox = area.getCentreX() - cw * cols / 2, oy = area.getBottom() - 8;
    auto pos = [&] (int op) { return Point<float> (ox + cw * (x[op] + 0.5f), oy - ch * ((float) depth[op] + 0.5f)); };

    g.setColour (Colours::white.withAlpha (0.8f));
    for (int op = 0; op < 6; ++op)
    {
        for (int m = 0; m < 6; ++m) if (r.mods[op] & (1 << m)) g.drawLine ({ pos (m), pos (op) }, 1.8f);
        if (r.carriers & (1 << op)) g.drawLine (pos (op).x, pos (op).y, pos (op).x, oy, 1.8f);
        for (int m = 0; m < 6; ++m)
            if (r.feedback[op] & (1 << m))
            {
                const auto a = pos (m), b = pos (op); const float side = jmin (a.x, b.x) == a.x ? size * 0.5f + 7 : size * 0.5f + 7;
                Path loop; loop.startNewSubPath (a.x, a.y + size / 2 + 3); loop.lineTo (a.x + side, a.y + size / 2 + 3); loop.lineTo (a.x + side, b.y - size / 2 - 4); loop.lineTo (b.x, b.y - size / 2 - 4); loop.lineTo (b.x, b.y);
                g.strokePath (loop, PathStrokeType (1.4f));
            }
    }
    float left = 1e9f, right = -1e9f; for (int op = 0; op < 6; ++op) if (r.carriers & (1 << op)) { left = jmin (left, pos (op).x); right = jmax (right, pos (op).x); }
    g.drawLine (left, oy, right, oy, 1.8f);
    for (int op = 0; op < 6; ++op)
    {
        const auto box = Rectangle<float> (size, size).withCentre (pos (op));
        const bool carrier = r.carriers & (1 << op);
        const auto c = carrier ? orange : lilac;
        const float m = meters ? (*meters)[(size_t) op].load() : 0.4f;
        g.setColour (ink); g.fillRoundedRectangle (box, 5);
        g.setColour (c.withAlpha (0.25f + 0.75f * jlimit (0.0f, 1.0f, m))); g.fillRoundedRectangle (box, 5);
        g.setColour (selected == op + 1 ? Colours::white : c); g.drawRoundedRectangle (box, 5, selected == op + 1 ? 2.6f : 1.3f);
        g.setColour (m > 0.55f ? ink : Colours::white); g.setFont (label (size * 0.55f)); g.drawText (String (op + 1), box, Justification::centred);
    }
}
} // namespace dream

using namespace dream;

//==============================================================================
struct MarleyverseEditor::Screen : public Component
{
    explicit Screen (MarleyverseProcessor& p) : proc (p)
    {
        for (auto* b : { &prev, &next }) { addAndMakeVisible (b); b->setColour (TextButton::buttonColourId, Colours::transparentBlack); b->setColour (ComboBox::outlineColourId, Colours::transparentBlack); b->setColour (TextButton::textColourOffId, mint); b->setMouseCursor (MouseCursor::PointingHandCursor); }
        prev.setTitle ("Previous sound"); next.setTitle ("Next sound");
        prev.onClick = [this] { proc.stepVoice (-1); }; next.onClick = [this] { proc.stepVoice (1); };
    }
    void resized() override { prev.setBounds (6, 24, 34, 40); next.setBounds (getWidth() - 40, 24, 34, 40); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (ink); g.fillRoundedRectangle (r, 9);
        g.setGradientFill (ColourGradient (Colour (0xff160a26), 0, 0, Colour (0xff050208), 0, r.getBottom(), false)); g.fillRoundedRectangle (r.reduced (3), 7);
        const int bank = proc.currentBank();
        g.setColour (mint); g.setFont (screen (40));
        g.drawText (message.isNotEmpty() ? message : proc.currentName(), 44, 22, getWidth() - 88, 40, Justification::centred);
        g.setFont (screen (18)); g.setColour (mint.withAlpha (0.8f));
        const String where = (bank == MarleyverseProcessor::kUserBank ? String ("YOURS") : MarleyverseProcessor::bankName (bank).removeCharacters (" ")) + " / " + String (proc.currentVoice() + 1).paddedLeft ('0', 2);
        g.drawText (where, 14, 5, 160, 18, Justification::centredLeft);
        g.drawText (String (proc.voicesPlaying.load()) + "/16 VOICES", getWidth() - 174, 5, 160, 18, Justification::centredRight);
        // output meter
        const float m = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (proc.outputMeter.load(), -60.0f) + 60) / 60);
        for (int i = 0; i < 40; ++i) { g.setColour ((i > 36 ? red : i > 30 ? orange : pink).withAlpha ((float) i / 40 < m ? 1.0f : 0.16f)); g.fillRect (46.0f + (float) i * ((r.getWidth() - 92) / 40), r.getBottom() - 16, 4.0f, 6.0f); }
        g.setColour (Colours::black.withAlpha (0.16f)); for (int y = 4; y < getHeight() - 4; y += 3) g.fillRect (4, y, getWidth() - 8, 1);
        g.setColour (Colours::white.withAlpha (0.07f)); Path glare; glare.addQuadrilateral (r.getWidth() * 0.62f, 3, r.getWidth() * 0.8f, 3, r.getWidth() * 0.66f, r.getBottom() - 3, r.getWidth() * 0.48f, r.getBottom() - 3); g.fillPath (glare);
    }
    MarleyverseProcessor& proc; TextButton prev { "<" }, next { ">" }; String message;
};

//==============================================================================
// A short name for the chord, or nothing if it is not a common one
static String chordName (const std::vector<int>& notes)
{
    static const struct { int mask; const char* suffix; } shapes[] = {
        { 0x091, "" }, { 0x089, "m" }, { 0x049, "dim" }, { 0x111, "aug" }, { 0x0A1, "sus4" }, { 0x085, "sus2" },
        { 0x491, "7" }, { 0x891, "maj7" }, { 0x489, "m7" }, { 0x449, "m7b5" }, { 0x249, "dim7" }, { 0x291, "6" }, { 0x289, "m6" },
        { 0x095, "add9" }, { 0x495, "9" }, { 0x895, "maj9" }, { 0x48D, "m9" } };
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (int low : notes) // the lowest note is tried as the root first
    {
        const int root = low % 12;
        int mask = 0; for (int n : notes) mask |= 1 << ((n - root + 120) % 12);
        for (auto& s : shapes) if (s.mask == mask) return String (names[root]) + s.suffix;
    }
    return {};
}

struct MarleyverseEditor::PadsPage : public Component
{
    explicit PadsPage (MarleyverseProcessor& p) : proc (p) { setMouseCursor (MouseCursor::PointingHandCursor); }
    Rectangle<int> box (int i) const { return { 14 + (i % 4) * 262, 4 + (i / 4) * 66, 254, 60 }; }
    void paint (Graphics& g) override
    {
        for (int i = 0; i < MarleyverseProcessor::kNumSlots; ++i)
        {
            const auto r = box (i).toFloat();
            const auto notes = proc.slotNotes (i);
            const int trigger = proc.padMapping (MarleyverseProcessor::kNumPads + i);
            const bool playing = proc.capturingSlot == i, waiting = proc.learningPad == MarleyverseProcessor::kNumPads + i;
            g.setColour (ink.withAlpha (0.38f)); g.fillRoundedRectangle (r, 10);
            if (playing || waiting) { g.setColour (red); g.drawRoundedRectangle (r.reduced (1.2f), 10, 2.4f); }
            auto in = r.reduced (12, 5);
            g.setColour (pink.withAlpha (0.8f)); g.setFont (screen (18)); g.drawText (String (i + 1).paddedLeft ('0', 2), in.removeFromLeft (28), Justification::topLeft);
            if (playing || waiting) { g.setColour (cream); g.setFont (pixel (9)); g.drawText (playing ? "PLAY CHORD" : "PRESS PAD", r, Justification::centred); continue; }
            if (notes.empty()) { g.setColour (Colours::white.withAlpha (0.35f)); g.setFont (label (20)); g.drawText ("+", r, Justification::centred); continue; }
            StringArray spelled; for (int n : notes) spelled.add (MidiMessage::getMidiNoteName (n, true, true, 3));
            const auto name = chordName (notes);
            auto top = in.removeFromTop (27);
            g.setColour (trigger < 0 ? orange : mint); g.setFont (screen (18)); g.drawText (trigger < 0 ? String ("no pad") : MarleyverseProcessor::sourceName (trigger), top.withTrimmedRight (18), Justification::centredRight);
            g.setColour (cream); g.setFont (screen (28)); g.drawText (name.isEmpty() ? String (notes.size()) + " notes" : name, top.withTrimmedRight (80), Justification::centredLeft);
            g.setColour (Colours::white.withAlpha (0.7f)); g.setFont (screen (16)); g.drawText (spelled.joinIntoString (" "), in, Justification::centredLeft);
            g.setColour (Colours::white.withAlpha (0.55f)); g.setFont (label (12)); g.drawText ("x", r.withTrimmedLeft (r.getWidth() - 24).withHeight (22), Justification::centred);
        }
    }
    void mouseDown (const MouseEvent& e) override
    {
        for (int i = 0; i < MarleyverseProcessor::kNumSlots; ++i)
            if (const auto r = box (i); r.contains (e.getPosition()))
            {
                const bool onClear = e.x > r.getRight() - 24 && e.y < r.getY() + 22 && ! proc.slotNotes (i).empty();
                if (onClear) { if (clear) clear (i); } else if (program) program (i);
                return;
            }
    }
    MarleyverseProcessor& proc; std::function<void (int)> program, clear;
};

//==============================================================================
struct MarleyverseEditor::SoundsPage : public Component
{
    explicit SoundsPage (MarleyverseProcessor& p) : proc (p), bank (p.currentBank()) { setMouseCursor (MouseCursor::PointingHandCursor); }
    static constexpr int kUser = MarleyverseProcessor::kUserBank;
    Rectangle<int> bankBox (int i) const { return { 14, 12 + i * 28, 104, 25 }; }
    Rectangle<int> voiceBox (int i) const { return { 136 + (i / 8) * 229, 12 + (i % 8) * 31, 223, 28 }; }
    void paint (Graphics& g) override
    {
        for (int i = 0; i <= kUser; ++i)
        {
            const bool on = i == bank, usable = i < kUser || proc.hasUserBank();
            const auto r = bankBox (i).toFloat();
            g.setColour (on ? orange : ink.withAlpha (0.35f)); g.fillRoundedRectangle (r, 8);
            g.setColour (on ? ink : Colours::white.withAlpha (usable ? 0.95f : 0.45f)); g.setFont (label (13));
            g.drawText (MarleyverseProcessor::bankName (i), r, Justification::centred);
        }
        for (int i = 0; i < 32; ++i)
        {
            const auto r = voiceBox (i).toFloat();
            const bool on = proc.currentBank() == bank && proc.currentVoice() == i;
            g.setColour (on ? cream : i == hover ? violet.brighter (0.35f).withAlpha (0.8f) : ink.withAlpha (0.35f)); g.fillRoundedRectangle (r, 8);
            g.setColour (on ? red : pink.withAlpha (0.75f)); g.fillEllipse (r.getX() + 9, r.getCentreY() - 3.5f, 7, 7);
            g.setColour (on ? ink : Colours::white); g.setFont (screen (21));
            g.drawText (String (i + 1).paddedLeft ('0', 2) + "  " + proc.voiceName (bank, i), r.withTrimmedLeft (26), Justification::centredLeft);
        }
    }
    void mouseMove (const MouseEvent& e) override { int h = -1; for (int i = 0; i < 32; ++i) if (voiceBox (i).contains (e.getPosition())) h = i; if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        for (int i = 0; i <= kUser; ++i) if (bankBox (i).contains (e.getPosition())) { if (i < kUser || proc.hasUserBank()) bank = i; else if (openFile) openFile(); repaint(); return; }
        for (int i = 0; i < 32; ++i) if (voiceBox (i).contains (e.getPosition())) { proc.loadVoice (bank, i); repaint(); return; }
    }
    MarleyverseProcessor& proc; int bank, hover = -1; std::function<void()> openFile;
};

//==============================================================================
struct MarleyverseEditor::OperatorsPage : public Component
{
    explicit OperatorsPage (MarleyverseProcessor& p) : proc (p) { select (1); }
    static constexpr int order[21] = { 16, 18, 19, 20, 17, 15, 14,   0, 1, 2, 3, 13, 9, 10,   4, 5, 6, 7, 8, 11, 12 };
    void select (int newOp)
    {
        static const char* const names[21] = { "Rate 1","Rate 2","Rate 3","Rate 4","Level 1","Level 2","Level 3","Level 4","Breakpoint","Left depth","Right depth","Left curve","Right curve","Rate scale","Amp mod","Velocity","Output","Fixed Hz","Coarse","Fine","Detune" };
        op = newOp; controls.clear();
        for (int k : order)
            addAndMakeVisible (*controls.emplace_back (std::make_unique<Control> (proc.state, ids::patch ((6 - op) * 21 + k), names[k], k == 16 ? orange : k < 4 ? pink : k < 8 ? mint : k < 14 && k != 13 ? sky : lilac)));
        resized(); repaint();
    }
    Rectangle<int> opBox (int i) const { return { 14 + (i % 2) * 58, 12 + (i / 2) * 84, 52, 76 }; }
    void resized() override { for (int i = 0; i < (int) controls.size(); ++i) controls[(size_t) i]->setBounds (404 + (i % 7) * 93, 8 + (i / 7) * 88, 90, 86); }
    void mouseDown (const MouseEvent& e) override { for (int i = 0; i < 6; ++i) if (opBox (i).contains (e.getPosition())) select (i + 1); }
    void paint (Graphics& g) override
    {
        const auto p = proc.currentPatch();
        const auto carrier = carriers (p[134]);
        for (int i = 0; i < 6; ++i)
        {
            const auto r = opBox (i).toFloat(); const bool on = op == i + 1; const auto c = carrier & (1 << i) ? orange : lilac; const float m = proc.opMeter[(size_t) i];
            g.setColour (on ? Colours::white.withAlpha (0.24f) : ink.withAlpha (0.35f)); g.fillRoundedRectangle (r, 12);
            if (on) { g.setColour (Colours::white); g.drawRoundedRectangle (r.reduced (1), 12, 1.8f); }
            const auto dot = Rectangle<float> (30, 30).withCentre ({ r.getCentreX(), r.getY() + 27 });
            g.setColour (c.withAlpha (0.35f * m)); g.fillEllipse (dot.expanded (7)); g.setColour (c.interpolatedWith (deep, 0.7f * (1 - m))); g.fillEllipse (dot);
            g.setColour (m > 0.5f ? ink : Colours::white); g.setFont (label (16)); g.drawText (String (i + 1), dot, Justification::centred);
            g.setColour (Colours::white); g.setFont (label (11)); g.drawText (carrier & (1 << i) ? "carrier" : "mod", r.withTop (r.getBottom() - 24), Justification::centred);
        }
        // Envelope, in the chip's own time and level units
        const auto box = Rectangle<float> (140, 12, 250, 244); g.setColour (ink.withAlpha (0.6f)); g.fillRoundedRectangle (box, 12);
        const auto area = box.reduced (14, 30).withTrimmedBottom (-10); const uint8_t* q = p.data() + (6 - op) * 21;
        auto y = [&] (int level) { return area.getBottom() - area.getHeight() * (float) level / 99; };
        float t[5] {}, total = 0; int prev = q[7];
        for (int i = 0; i < 4; ++i) { const float speed = std::exp2 (q[i] * 41.0f / 64 / 4); float w = 0.08f + std::log1p (std::abs ((float) q[4 + i] - (float) prev) * (i == 0 ? 0.25f : 1.0f) * 220 / speed) * 0.35f; prev = q[4 + i]; if (i == 3) total += 0.6f; t[i] = w; total += w; }
        Path line; float x = area.getX(); const float sx = area.getWidth() / total; line.startNewSubPath (x, y (q[7]));
        float sustain[2] {};
        for (int i = 0; i < 4; ++i) { if (i == 3) { sustain[0] = x; x += 0.6f * sx; line.lineTo (x, y (q[6])); sustain[1] = x; } x += t[i] * sx; line.lineTo (x, y (q[4 + i])); }
        Path fill (line); fill.lineTo (area.getRight(), area.getBottom()); fill.lineTo (area.getX(), area.getBottom()); fill.closeSubPath();
        g.setGradientFill (ColourGradient (pink.withAlpha (0.65f), 0, area.getY(), sky.withAlpha (0.10f), 0, area.getBottom(), false)); g.fillPath (fill);
        g.setColour (cream); g.strokePath (line, PathStrokeType (2.2f, PathStrokeType::curved));
        g.setColour (orange); float dash[] = { 4, 4 }; g.drawDashedLine ({ sustain[1], area.getY(), sustain[1], area.getBottom() }, dash, 2, 1.3f);
        g.setFont (label (12)); g.setColour (Colours::white); g.drawText ("Operator " + String (op) + " envelope", box.reduced (14, 8), Justification::topLeft);
        g.setFont (label (10.5f)); g.setColour (orange); g.drawText ("key up", Rectangle<float> (sustain[1] - 50, area.getY() - 14, 100, 14), Justification::centred);
    }
    MarleyverseProcessor& proc; int op = 1; std::vector<std::unique_ptr<Control>> controls;
};

//==============================================================================
struct MarleyverseEditor::VoicePage : public Component
{
    explicit VoicePage (MarleyverseProcessor& p) : proc (p)
    {
        const std::pair<int, const char*> items[] = { {134,"Algorithm"},{135,"Feedback"},{136,"Osc sync"},{144,"Transpose"},
            {137,"Speed"},{138,"Delay"},{139,"Pitch depth"},{140,"Amp depth"},{142,"Wave"},{143,"Pitch sens"},{141,"Key sync"},
            {126,"Rate 1"},{127,"Rate 2"},{128,"Rate 3"},{129,"Rate 4"},{130,"Level 1"},{131,"Level 2"},{132,"Level 3"},{133,"Level 4"} };
        for (auto& [i, n] : items) addAndMakeVisible (*controls.emplace_back (std::make_unique<Control> (proc.state, ids::patch (i), n, i < 130 ? pink : i < 134 ? mint : i < 137 ? orange : sky)));
    }
    void resized() override
    {
        for (int i = 0; i < 19; ++i) { const int row = i < 4 ? 0 : i < 11 ? 1 : 2, col = i < 4 ? i : i < 11 ? i - 4 : i - 11; controls[(size_t) i]->setBounds (374 + col * 85, 8 + row * 88, 82, 86); }
    }
    void paint (Graphics& g) override
    {
        const auto box = Rectangle<float> (14, 12, 270, 244); g.setColour (ink.withAlpha (0.6f)); g.fillRoundedRectangle (box, 12);
        const int a = proc.currentPatch()[134];
        g.setColour (Colours::white); g.setFont (label (12)); g.drawText ("Algorithm " + String (a + 1), box.reduced (14, 8), Justification::topLeft);
        drawAlgorithm (g, box.reduced (12).withTrimmedTop (22), a, 0, &proc.opMeter);
        g.setFont (pixel (10)); g.setColour (cream);
        const char* n[] = { "VOICE", "LFO", "PITCH EG" }; for (int i = 0; i < 3; ++i) g.drawText (n[i], 288, 36 + i * 88, 84, 26, Justification::centredRight);
    }
    MarleyverseProcessor& proc; std::vector<std::unique_ptr<Control>> controls;
};

//==============================================================================
struct MarleyverseEditor::PlayPage : public Component
{
    explicit PlayPage (MarleyverseProcessor& p)
    {
        const std::pair<const char*, const char*> top[] = { {"bendrange","Bend range"},{"bendstep","Bend step"},{"portatime","Glide time"},{"portamode","Glide mode"},{"gliss","Glissando"},{"tune","Fine tune"} };
        for (auto& [id, n] : top) addAndMakeVisible (*controls.emplace_back (std::make_unique<Control> (p.state, id, n, orange)));
        for (int s = 0; s < 4; ++s)
        {
            const String id = ids::sources[s];
            addAndMakeVisible (*controls.emplace_back (std::make_unique<Control> (p.state, id, "Range", pink)));
            for (auto [suffix, n] : { std::pair { "P", "Pitch" }, std::pair { "A", "Amp" }, std::pair { "E", "EG bias" } })
                addAndMakeVisible (*controls.emplace_back (std::make_unique<Control> (p.state, id + suffix, n, pink)));
        }
    }
    void resized() override
    {
        for (int i = 0; i < 6; ++i) controls[(size_t) i]->setBounds (150 + i * 138, 14, 96, 90);
        for (int s = 0; s < 4; ++s)
        {
            const int x = 14 + s * 262; auto at = [&] (int k) { return controls[(size_t) (6 + s * 4 + k)].get(); };
            at (0)->setBounds (x + 6, 156, 84, 92); for (int k = 1; k < 4; ++k) at (k)->setBounds (x + 34 + k * 55, 164, 54, 70);
        }
    }
    void paint (Graphics& g) override
    {
        g.setColour (cream); g.setFont (pixel (10)); g.drawText ("BEND+GLIDE", 14, 42, 130, 30, Justification::centredLeft);
        const char* n[] = { "Mod wheel", "Foot (CC4)", "Breath (CC2)", "Aftertouch" };
        for (int s = 0; s < 4; ++s) { const Rectangle<float> r (14.0f + (float) s * 262, 122, 254, 134); g.setColour (ink.withAlpha (0.38f)); g.fillRoundedRectangle (r, 12); g.setColour (cream); g.setFont (pixel (10)); g.drawText (String (n[s]).toUpperCase(), r.reduced (14, 12), Justification::topLeft); }
    }
    std::vector<std::unique_ptr<Control>> controls;
};

//==============================================================================
struct TagButton : public Button
{
    explicit TagButton (const String& text) : Button (text) { setMouseCursor (MouseCursor::PointingHandCursor); }
    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); const bool on = getToggleState();
        g.setColour (on ? red : Colour (0xff412c62).brighter (over ? 0.25f : 0.0f)); g.fillRoundedRectangle (r, 5);
        g.setColour (Colours::white); g.setFont (pixel (9)); g.drawText (getButtonText(), r.translated (0.5f, 0.5f), Justification::centred);
    }
};

struct MarleyverseEditor::Stage : public Component
{
    Stage (MarleyverseEditor& ed, MarleyverseProcessor& p)
        : proc (p), eye ([&p] { return p.outputMeter.load(); }), screen (p), sounds (p), operators (p), voice (p), play (p), pads (p), keys (p.keyboard),
          volume (p.state, "volume", "Volume", orange), voicing (p.state, "voicing", "Voicing", pink)
    {
        addAndMakeVisible (scene); addAndMakeVisible (eye); addAndMakeVisible (screen); addAndMakeVisible (keys); addAndMakeVisible (volume); addAndMakeVisible (voicing);
        Component* pages[] = { &sounds, &operators, &voice, &play, &pads }; for (auto* c : pages) addChildComponent (c);
        pads.program = [&ed] (int i) { ed.programSlot (i); }; pads.clear = [&ed] (int i) { ed.clearSlot (i); };
        for (int i = 0; i < 5; ++i) { addAndMakeVisible (tabs[i]); tabs[i].onClick = [&ed, i] { ed.showPage (i); }; }
        for (auto* b : { &mono, &chord, &vintage, &init, &file }) addAndMakeVisible (b);
        for (auto* b : { &mono, &chord, &vintage }) b->setClickingTogglesState (true);
        links.push_back (std::make_unique<APVTS::ButtonAttachment> (p.state, "mono", mono));
        links.push_back (std::make_unique<APVTS::ButtonAttachment> (p.state, "chord", chord));
        links.push_back (std::make_unique<APVTS::ButtonAttachment> (p.state, "vintage", vintage));
        vintage.setTooltip ("12-bit DAC and analogue filter of the 1983 hardware");
        init.onClick = [&p] { p.loadPatch (dx7::initVoice()); }; file.onClick = [&ed] { ed.openFile(); }; sounds.openFile = file.onClick;
        const char* extIds[] = { "ext6", "extm7", "extM7", "ext9" };
        for (int i = 0; i < 4; ++i)
        {
            addAndMakeVisible (types[i]); addAndMakeVisible (exts[i]); exts[i].setClickingTogglesState (true);
            links.push_back (std::make_unique<APVTS::ButtonAttachment> (p.state, extIds[i], exts[i]));
            exts[i].onClick = [&ed, i] { ed.learnPad (4 + i); };
            types[i].onClick = [this, &ed, i] // press a lit pad again to leave chord mode
            {
                if (midi.getToggleState()) { ed.learnPad (i); return; }
                auto* on = proc.state.getParameter ("chord"); auto* type = proc.state.getParameter ("chordtype");
                const bool same = on->getValue() > 0.5f && roundToInt (type->convertFrom0to1 (type->getValue())) == i;
                type->setValueNotifyingHost (type->convertTo0to1 ((float) i)); on->setValueNotifyingHost (same ? 0.0f : 1.0f);
            };
        }
        for (auto* b : { &midi, &hold }) { addAndMakeVisible (b); b->setClickingTogglesState (true); }
        midi.setTooltip ("Give each chord pad a key or button of your MIDI controller");
        hold.setTooltip ("From MIDI, pads act only while you hold them");
        midi.onClick = [this, &ed] { ed.setMidiMode (midi.getToggleState()); };
        hold.onClick = [this] { proc.padHold = hold.getToggleState(); };
        hold.setVisible (false);
        setSize (kWidth, kHeight);
    }
    void paintOverChildren (Graphics& g) override
    {
        g.setColour (cream); g.setFont (pixel (10)); g.drawText ("CHORDS", 74, 584, 80, 22, Justification::centredLeft);
    }
    void resized() override
    {
        scene.setBounds (getLocalBounds()); eye.setBounds (490, 14, 220, 116);
        for (int i = 0; i < 5; ++i) tabs[i].setBounds (70 + i * 62, 182, 62, 66);
        screen.setBounds (392, 176, 416, 88);
        DotButton* right[] = { &mono, &chord, &vintage, &init, &file }; for (int i = 0; i < 5; ++i) right[i]->setBounds (822 + i * 62, 182, 62, 66);
        for (Component* c : { (Component*) &sounds, (Component*) &operators, (Component*) &voice, (Component*) &play, (Component*) &pads }) c->setBounds (70, 288, 1060, 270);
        for (int i = 0; i < 4; ++i) { types[i].setBounds (70 + i * 62, 610, 60, 66); exts[i].setBounds (70 + i * 62, 680, 60, 66); }
        midi.setBounds (198, 584, 56, 22); hold.setBounds (258, 584, 56, 22);
        voicing.setBounds (328, 588, 92, 84); volume.setBounds (328, 674, 92, 84);
        keys.setBounds (440, 590, 690, 158); keys.setKeyWidth (690.0f / 36);
    }
    void paint (Graphics&) override {}
    MarleyverseProcessor& proc;
    Scene scene; Eye eye; Screen screen; SoundsPage sounds; OperatorsPage operators; VoicePage voice; PlayPage play; PadsPage pads; Keys keys; Control volume, voicing;
    DotButton tabs[5] { { "Sounds", orange }, { "Operators", orange }, { "Voice", orange }, { "Play", orange }, { "Pads", orange } };
    DotButton mono { "Mono", red }, chord { "Chord", red }, vintage { "Vintage", red }, init { "Init", pink }, file { "Load", pink };
    PadButton types[4] { PadButton ("Dim"), PadButton ("Min"), PadButton ("Maj"), PadButton ("Sus") }, exts[4] { PadButton ("6"), PadButton ("m7"), PadButton ("M7"), PadButton ("9") };
    TagButton midi { "MIDI" }, hold { "HOLD" };
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> links;
};

//==============================================================================
MarleyverseEditor::MarleyverseEditor (MarleyverseProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&look);
    stage = std::make_unique<Stage> (*this, p);
    addAndMakeVisible (*stage);
    showPage (0);
    setWantsKeyboardFocus (true);
    stage->keys.setOctave (p.keyOctave);
    setResizable (true, true);
    setResizeLimits (780, 520, 2400, 1600);
    getConstrainer()->setFixedAspectRatio ((double) kWidth / kHeight);
    setSize (1080, 720);
    startTimerHz (24);
}
MarleyverseEditor::~MarleyverseEditor() { processor.learningPad = -1; processor.capturingSlot = -1; stage = nullptr; setLookAndFeel (nullptr); }

void MarleyverseEditor::resized()
{
    if (stage != nullptr) stage->setTransform (AffineTransform::scale ((float) getWidth() / kWidth, (float) getHeight() / kHeight));
}
void MarleyverseEditor::showPage (int page)
{
    Component* pages[] = { &stage->sounds, &stage->operators, &stage->voice, &stage->play, &stage->pads };
    for (int i = 0; i < 5; ++i) { pages[i]->setVisible (i == page); stage->tabs[i].setToggleState (i == page, dontSendNotification); }
    stage->hold.setVisible (midiMode || page == 4); stage->hold.setToggleState (processor.padHold, dontSendNotification);
}
void MarleyverseEditor::selectOperator (int op) { stage->operators.select (op); }
Keys& MarleyverseEditor::keys() { return stage->keys; }

void MarleyverseEditor::setMidiMode (bool on)
{
    midiMode = on; processor.learningPad = -1; lastLearning = -1;
    stage->midi.setToggleState (on, dontSendNotification);
    stage->hold.setVisible (on || stage->pads.isVisible()); stage->hold.setToggleState (processor.padHold, dontSendNotification);
    for (auto& b : stage->exts) b.setClickingTogglesState (! on);
    showMessage (on ? "CLICK A PAD" : "", on ? 72 : 1);
    timerCallback();
}
// Click a slot, play the chord, then press the pad that shall play it. Click again to stop.
void MarleyverseEditor::programSlot (int slot)
{
    setMidiMode (false);
    const bool busy = processor.capturingSlot == slot || processor.learningPad == MarleyverseProcessor::kNumPads + slot;
    processor.capturingSlot = -1; processor.learningPad = -1; lastLearning = -1;
    if (! busy) processor.startCapture (slot);
    showMessage (busy ? "" : "PLAY A CHORD", busy ? 1 : 24 * 60);
    timerCallback();
}
void MarleyverseEditor::clearSlot (int slot)
{
    processor.clearSlot (slot); lastLearning = -1; lastCapturing = -1;
    showMessage ("CLEARED", 36);
    stage->pads.repaint();
}
// In MIDI mode: the first click waits for a key or button, a second click clears the pad
void MarleyverseEditor::learnPad (int pad)
{
    if (! midiMode) return;
    if (processor.learningPad == pad) { processor.learningPad = -1; processor.setPadMapping (pad, -1); lastLearning = -1; showMessage ("CLEARED", 36); }
    else { processor.learningPad = pad; lastLearning = pad; showMessage ("PRESS MIDI KEY", 24 * 60); }
    timerCallback();
}

bool MarleyverseEditor::keyPressed (const KeyPress& k)
{
    const int step = k == KeyPress ('x') ? 1 : k == KeyPress ('z') ? -1 : 0;
    if (step == 0) return Keys::isNoteKey (k);
    processor.keyOctave = jlimit (-3, 3, processor.keyOctave + step);
    stage->keys.setOctave (processor.keyOctave);
    showMessage ("OCTAVE " + String (processor.keyOctave > 0 ? "+" : "") + String (processor.keyOctave), 24);
    return true;
}
bool MarleyverseEditor::keyStateChanged (bool down) { return stage->keys.keyStateChanged (down); }
void MarleyverseEditor::focusOfChildComponentChanged (FocusChangeType)
{
    if (! hasKeyboardFocus (true)) stage->keys.playKeys ([] (int) { return false; });
}
void MarleyverseEditor::showMessage (const String& text, int ticks)
{
    stage->screen.message = text; messageTicks = ticks; stage->screen.repaint();
}

void MarleyverseEditor::timerCallback()
{
    auto& s = *stage;
    if (messageTicks > 0 && --messageTicks == 0) s.screen.message.clear();
    s.screen.repaint();
    if (s.operators.isVisible()) s.operators.repaint();
    if (s.voice.isVisible()) s.voice.repaint (14, 12, 270, 244);
    if (s.sounds.isVisible()) { static thread_local int tick = 0; if (++tick % 6 == 0) s.sounds.repaint(); }
    const bool on = processor.state.getRawParameterValue ("chord")->load() > 0.5f; const int type = roundToInt (processor.state.getRawParameterValue ("chordtype")->load());
    for (int i = 0; i < 4; ++i) { s.types[i].setToggleState (on && type == i, dontSendNotification); s.exts[i].setAlpha (on || midiMode ? 1.0f : 0.55f); }
    const int learning = processor.learningPad, capturing = processor.capturingSlot;
    if (lastCapturing >= 0 && capturing < 0 && learning >= MarleyverseProcessor::kNumPads) // chord recorded
    {
        lastLearning = learning; showMessage ("PRESS A PAD", 24 * 60);
    }
    lastCapturing = capturing;
    if (s.pads.isVisible()) s.pads.repaint();
    if (lastLearning >= MarleyverseProcessor::kNumPads && learning < 0)
    {
        showMessage ("SLOT " + String (lastLearning - MarleyverseProcessor::kNumPads + 1) + " = " + MarleyverseProcessor::sourceName (processor.padMapping (lastLearning)), 48);
        lastLearning = -1;
    }
    if (lastLearning >= 0 && learning < 0)
    {
        auto& done = lastLearning < 4 ? s.types[lastLearning] : s.exts[lastLearning - 4];
        showMessage (done.getButtonText().toUpperCase() + " = " + MarleyverseProcessor::sourceName (processor.padMapping (lastLearning)), 48);
        lastLearning = -1;
    }
    for (int i = 0; i < MarleyverseProcessor::kNumPads; ++i)
        (i < 4 ? s.types[i] : s.exts[i - 4]).showSource (midiMode ? (learning == i ? String ("...") : MarleyverseProcessor::sourceName (processor.padMapping (i))) : String(), learning == i);
}

void MarleyverseEditor::openFile()
{
    chooser = std::make_unique<FileChooser> ("Load DX7 sounds", File(), "*.syx;*.SYX");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult() != File()) import (c.getResult()); });
}
void MarleyverseEditor::import (const File& f)
{
    const auto result = processor.importSysex (f);
    if (result.wasOk()) { stage->sounds.bank = processor.currentBank(); stage->sounds.repaint(); return; }
    showMessage ("NOT A DX7 FILE", 60);
}
bool MarleyverseEditor::isInterestedInFileDrag (const StringArray& f) { return f.size() == 1 && f[0].endsWithIgnoreCase (".syx"); }
void MarleyverseEditor::filesDropped (const StringArray& f, int, int) { import (File (f[0])); }
