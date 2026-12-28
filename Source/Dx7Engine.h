// Marleyverse-001 DX7 engine.
// Reproduces the DX7 Mark I signal path at its native 49,096 Hz rate:
//   control layer  - integer maths of the v1.8 firmware (375 Hz control tick)
//   EGS            - 96 envelopes, 12-bit log attenuation
//   OPS            - 6 log-sine/exp operators per voice, 32 algorithms
//   output         - 12-bit DAC with 3-bit scaler and 5th-order 16 kHz filter
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace dx7 {

constexpr double kNativeRate = 9426500.0 / 2.0 / 96.0;
constexpr int kNumVoices = 16;
constexpr int kVoiceBytes = 155; // unpacked patch, name included

using Patch = std::array<uint8_t, kVoiceBytes>;

Patch unpackVoice (const uint8_t* packed128);
void packVoice (const Patch&, uint8_t* packed128);
Patch initVoice();
uint8_t paramMax (int index); // largest legal value of patch byte `index`
void sanitise (Patch&);

struct ModSource { int range = 0; bool pitch = false, amp = false, eg = false; };

struct Settings
{
    bool mono = false;
    int bendRange = 2, bendStep = 0;
    int portaTime = 0;
    bool portaMode = false;   // poly: false=retain true=follow / mono: false=fingered true=full time
    bool glissando = false;
    int masterTune = 0;       // -256..255, about 0.3 cent per step
    bool vintage = true;      // DAC scaler and analogue filter
    ModSource wheel { 50, true, false, false }, foot, breath, aftertouch;
};

class Engine
{
public:
    Engine();
    void reset();
    void setPatch (const Patch&, bool cutVoices);
    void setSettings (const Settings&);
    const Patch& patch() const { return pt; }

    void noteOn (int note, int velocity);
    void noteOff (int note);
    void allNotesOff();
    void allSoundOff();
    void controller (int cc, int value);
    void aftertouch (int value);
    void pitchBend (int value14);

    float renderSample(); // one sample at kNativeRate

    // Observers used by the interface and the tests
    int activeVoices() const;
    uint16_t envelopeLevel (int voice, int op) const { return env[op][voice].level; }
    int lastVoice() const { return newestVoice; }
    uint8_t opLevelRegister (int op, int voice) const { return opLevel[op][voice]; }
    uint16_t frequencyRegister (int op, int voice) const { return freq[op][voice]; }
    uint8_t ampModRegister() const { return ampModReg; }
    int16_t pitchModRegister() const { return pitchModReg; }
    void syncClocks (uint16_t envClock, double samplesToTick) { envCounter = envClock; tickCountdown = samplesToTick; }
    void syncLfo (uint16_t phase, uint16_t delay, uint8_t fade, bool egToggle) { lfoPhase = phase; lfoDelayAcc = delay; lfoFade = fade; pitchEgToggle = egToggle; }
    uint16_t envelopeClock() const { return envCounter; }
    void syncPitchMod (int16_t r) { pitchModReg = r; for (int v = 0; v < kNumVoices; ++v) writeFrequency (v); }
    void startAtOperator (int i) { firstOp = i; } // key-on part-way through a chip cycle
    void setNextVoice (int v) { nextVoice = v & 15; }

private:
    struct Envelope
    {
        uint8_t rate[4] {}, target40[4] {}; // register values
        uint8_t outLevel = 0xFF, rateScaling = 0;
        int16_t level = 0xFF0, target = 0xFF0;
        uint8_t stage = 3, shiftDown = 11, shiftUp = 0, pattern = 0xAA;
        uint16_t slowMask = 0x7FF;
        bool rising = false, released = true, shortDelay = true;
        void gate (bool on);
        void advance();
        void updateTarget();
        void updateRate();
        uint16_t tick (uint16_t clock);
        bool idle() const { return stage == 3 && level == target && level >= 0xFF0; }
    };

    struct OpsVoice { int32_t fb1 = 0, fb2 = 0, mem = 0, mod = 0; uint8_t com = 0; };

    // control layer
    void controlTick();
    void lfoTick();
    void ampModTick();
    void portamentoTick();
    void pitchEgTick();
    void pitchModTick();
    void updateModSources();
    void updateBend();
    void startLfo();
    void loadVoice (int voice, int keyFreq);
    void writeVoicePitch (int voice, int value);
    void writeFrequency (int voice);
    int keyFrequency (int note) const;
    void gate (int voice, bool on);
    void noteOnMono (int note, int velIndex);
    void noteOffMono (int note);
    void releaseVoice (int voice);
    void activate();

    Patch pt {};
    Settings st;

    // patch-derived registers
    uint8_t scalingCurve[6][43] {};
    uint8_t velOffset[6] {}, velGain[6] {};
    uint16_t opPitch[6] {};
    int8_t opDetune[6] {};
    uint8_t opAms[6] {}, opRateScale[6] {};
    uint8_t pegRate[4] {}, pegLevel[4] {};
    uint16_t lfoInc = 0, lfoDelayInc = 0;
    uint8_t lfoPmd = 0, lfoAmd = 0, lfoPms = 0;

    // voices
    enum : uint8_t { Off = 0, Active = 2, Sustained = 1 };
    struct VoiceState { uint8_t note = 0, status = Off; uint32_t age = 0; };
    VoiceState vs[kNumVoices];
    uint16_t pitchTarget[kNumVoices] {}, pitchPorta[kNumVoices] {}, pitchGliss[kNumVoices] {};
    uint16_t pegCurrent[kNumVoices] {};
    uint8_t pegStep[kNumVoices] {};
    uint16_t voicePitch[kNumVoices] {};
    uint8_t opLevel[6][kNumVoices] {};
    uint16_t freq[6][kNumVoices] {};
    uint32_t phaseInc[6][kNumVoices] {};
    uint32_t phase[6][kNumVoices] {};
    Envelope env[6][kNumVoices];
    OpsVoice ops[kNumVoices];
    int nextVoice = 0, newestVoice = 0;
    uint32_t ageCounter = 0;
    uint16_t lastFreq = 0;
    uint8_t currentVel = 0;

    // mono mode
    std::vector<uint8_t> heldNotes;
    uint8_t monoLastNote = 0;
    bool monoUpwards = false, monoSustained = false;

    // modulation
    int wheelIn = 0, footIn = 0, breathIn = 0, touchIn = 0, bendIn = 128;
    bool sustain = false, portaPedal = true;
    uint8_t modAmp = 0, modPitch = 0, egBias = 0;
    int16_t bendValue = 0, pitchModReg = 0;
    uint8_t ampModReg = 0;
    uint16_t lfoPhase = 0, lfoDelayAcc = 0;
    uint8_t lfoFade = 0, lfoRandom = 0;
    int8_t lfoValue = 0;
    bool lfoResample = false, pitchEgToggle = false, portaHalf = false;
    uint8_t portaRate = 0xFF;

    uint16_t envCounter = 0;
    int firstOp = 0;
    double tickCountdown = 0;

    // output filter
    struct Section { double b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0; };
    double lpX = 0, lpY = 0;
    Section s1, s2;
    double filter (double);
};

// Windowed-sinc converter from the native rate to the host rate.
class Resampler
{
public:
    void prepare (double hostRate);
    void reset();
    template <typename Source> float next (Source&& pull)
    {
        position += step;
        while (position >= 1.0) { push (pull()); position -= 1.0; }
        return interpolate();
    }
    static constexpr int kTaps = 48;
    int latencySamples (double hostRate) const { return (int) (0.5 + kTaps / 2 * hostRate / kNativeRate); }
private:
    static constexpr int kPhases = 512;
    void push (float v) { history[(size_t) write] = history[(size_t) (write + kTaps)] = v; write = (write + 1) % kTaps; }
    float interpolate() const;
    std::vector<float> table;
    std::array<float, kTaps * 2> history {};
    int write = 0;
    double position = 0, step = 1;
};

} // namespace dx7
