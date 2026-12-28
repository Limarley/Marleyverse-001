#include "Dx7Engine.h"
#include "Dx7Tables.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace dx7 {

//==============================================================================
// Patch data
Patch unpackVoice (const uint8_t* s)
{
    Patch d {};
    for (int op = 0; op < 6; ++op)
    {
        const uint8_t* p = s + op * 17;
        uint8_t* q = d.data() + op * 21;
        std::copy (p, p + 11, q);
        q[11] = p[11] & 3;          q[12] = (p[11] >> 2) & 3;
        q[13] = p[12] & 7;          q[20] = (p[12] >> 3) & 15;
        q[14] = p[13] & 3;          q[15] = (p[13] >> 2) & 7;
        q[16] = p[14];
        q[17] = p[15] & 1;          q[18] = (p[15] >> 1) & 31;
        q[19] = p[16];
    }
    std::copy (s + 102, s + 110, d.begin() + 126);
    d[134] = s[110] & 31;
    d[135] = s[111] & 7;            d[136] = (s[111] >> 3) & 1;
    std::copy (s + 112, s + 116, d.begin() + 137);
    d[141] = s[116] & 1;            d[142] = (s[116] >> 1) & 7;
    d[143] = (s[116] >> 4) & 7;
    d[144] = s[117];
    std::copy (s + 118, s + 128, d.begin() + 145);
    sanitise (d);
    return d;
}

void packVoice (const Patch& d, uint8_t* s)
{
    for (int op = 0; op < 6; ++op)
    {
        const uint8_t* q = d.data() + op * 21;
        uint8_t* p = s + op * 17;
        std::copy (q, q + 11, p);
        p[11] = uint8_t (q[11] | q[12] << 2);
        p[12] = uint8_t (q[13] | q[20] << 3);
        p[13] = uint8_t (q[14] | q[15] << 2);
        p[14] = q[16];
        p[15] = uint8_t (q[17] | q[18] << 1);
        p[16] = q[19];
    }
    std::copy (d.begin() + 126, d.begin() + 134, s + 102);
    s[110] = d[134];
    s[111] = uint8_t (d[135] | d[136] << 3);
    std::copy (d.begin() + 137, d.begin() + 141, s + 112);
    s[116] = uint8_t (d[141] | d[142] << 1 | d[143] << 4);
    s[117] = d[144];
    std::copy (d.begin() + 145, d.end(), s + 118);
}

uint8_t paramMax (int i)
{
    static constexpr uint8_t opMax[21] = { 99,99,99,99, 99,99,99,99, 99, 99,99, 3,3, 7, 3, 7, 99, 1, 31, 99, 14 };
    static constexpr uint8_t globalMax[19] = { 99,99,99,99, 99,99,99,99, 31, 7, 1, 99,99,99,99, 1, 5, 7, 48 };
    if (i < 126) return opMax[i % 21];
    if (i < 145) return globalMax[i - 126];
    return 127;
}

void sanitise (Patch& p) { for (int i = 0; i < kVoiceBytes; ++i) p[(size_t) i] = std::min (p[(size_t) i], paramMax (i)); }

Patch initVoice()
{
    Patch p {};
    for (int op = 0; op < 6; ++op)
    {
        uint8_t* q = p.data() + op * 21;
        for (int i = 0; i < 4; ++i) q[i] = 99;
        for (int i = 4; i < 7; ++i) q[i] = 99;
        q[8] = 39; q[18] = 1; q[20] = 7;
        q[16] = op == 5 ? 99 : 0;
    }
    for (int i = 126; i < 130; ++i) p[(size_t) i] = 99;
    for (int i = 130; i < 134; ++i) p[(size_t) i] = 50;
    p[136] = 1; p[137] = 35; p[141] = 1; p[143] = 3; p[144] = 24;
    std::memcpy (p.data() + 145, "INIT VOICE", 10);
    return p;
}

//==============================================================================
// OPS lookup tables
namespace {
struct Rom
{
    uint16_t logSin[1024];
    uint32_t exp22[16384];
    Rom()
    {
        const double pi = std::acos (-1.0);
        for (int i = 0; i < 1024; ++i)
            logSin[i] = uint16_t (0.5002 - 1024.0 * std::log2 (std::sin ((i + 0.5) / 1024.0 * pi / 2.0)));
        for (int i = 0; i < 16384; ++i)
            exp22[i] = (uint32_t (0.5 + 2048.0 * std::exp2 ((i & 1023) / 1024.0)) << (i >> 10)) >> 5;
    }
};
const Rom rom;

// log2 of the carrier count, Q4.10
constexpr uint16_t comTable[6] = { 0, 1024, 1664, 2048, 2432, 2688 };

inline int scale99 (int v) { return (v * 660) >> 8 & 0xFF; } // 0..99 -> 0..255
// The timer is reloaded with 3140 CPU cycles inside its own interrupt, which adds the entry
// latency: 3165 cycles in all, matching LFO speeds measured on hardware (49.26 Hz at speed 99).
constexpr double kTickSamples = 3165.0 * 4.0 / 96.0;
} // namespace

//==============================================================================
// Envelope: 12-bit attenuation, 0 = loudest, 0xFFF = silent
void Engine::Envelope::gate (bool on) { released = ! on; advance(); }

void Engine::Envelope::advance()
{
    if (released)
    {
        if (stage == 3) return;
        if (stage == 0) shortDelay = true;
        stage = 3;
    }
    else
    {
        if (stage == 2) return;
        if (stage == 0) shortDelay = false;
        stage = uint8_t ((stage + 1) & 3);
    }
    updateTarget();
    updateRate();
}

void Engine::Envelope::updateTarget()
{
    target = int16_t (std::min ((target40[stage] << 6) + (outLevel << 4), 0xFF0));
    // Moving between two inaudible levels acts as a delay on the first two stages
    if (stage < 2 && target40[stage] >= 40 && target40[(stage + 3) & 3] >= 40)
    {
        const int delay = (stage == 0 && shortDelay) ? 15 : 479;
        target = int16_t (level + delay);
        if (target > 0xFF0) { level = int16_t (0xFF0 - delay); target = 0xFF0; }
    }
    rising = target < level;
}

void Engine::Envelope::updateRate()
{
    static constexpr uint8_t patterns[4] = { 0xAA, 0xEA, 0xEE, 0xFE };
    const int q = std::min (rate[stage] + rateScaling, 63);
    shiftDown = shiftUp = 0; slowMask = 0;
    if (q < 44) { shiftDown = uint8_t (11 - (q >> 2)); slowMask = uint16_t ((1 << shiftDown) - 1); }
    else        shiftUp = uint8_t ((q >> 2) - 11);
    pattern = patterns[q & 3];
}

inline uint16_t Engine::Envelope::tick (uint16_t clock)
{
    if (stage > 1 && level == target) return uint16_t (level);
    if ((clock & slowMask) == 0 && (pattern >> ((clock >> shiftDown) & 7) & 1))
    {
        if (rising)
        {
            if (level > 0x94C) level = 0x94C; // attacks jump straight to -40 dB
            level = int16_t (level - (((level >> 8) + 2) << shiftUp));
            if (level <= target) { level = target; advance(); }
        }
        else
        {
            level = int16_t (level + (1 << shiftUp));
            if (level >= target) { level = target; advance(); }
        }
    }
    return uint16_t (level);
}

//==============================================================================
Engine::Engine()
{
    heldNotes.reserve (128);
    // 5th-order Sallen-Key response of the output stage at 16 x 49,096 Hz
    s1 = { 1.9999934304817428, 0.9999934305249014, -1.9047157177069487, 0.9129212928486624 };
    s2 = { 2.0, 1.0, -1.9531729648773684, 0.9694025617460298 };
    pt = initVoice();
    activate();
    setSettings ({});
    reset();
}

void Engine::reset()
{
    allSoundOff();
    lfoPhase = 0; lfoDelayAcc = 0; lfoFade = 0; lfoValue = 0;
    wheelIn = footIn = breathIn = touchIn = 0; bendIn = 128;
    sustain = false; portaPedal = true;
    envCounter = 0; tickCountdown = kTickSamples;
    lpX = lpY = 0;
    for (auto* s : { &s1, &s2 }) s->x1 = s->x2 = s->y1 = s->y2 = 0;
    updateModSources(); updateBend();
}

void Engine::setSettings (const Settings& s)
{
    const bool modeChange = s.mono != st.mono;
    st = s;
    if (modeChange) { allNotesOff(); heldNotes.clear(); monoSustained = false; }
    portaRate = kPitchEgRate[99 - std::clamp (st.portaTime, 0, 99)];
    updateModSources();
    updateBend();
}

void Engine::setPatch (const Patch& p, bool cut)
{
    if (cut) allSoundOff();
    pt = p;
    sanitise (pt);
    activate();
}

void Engine::activate()
{
    for (int op = 0; op < 6; ++op)
    {
        const uint8_t* q = pt.data() + op * 21;

        // keyboard level scaling curve, one entry per group of three keys
        const int bp = kKeyToLogF[q[8] + 20] >> 2;
        const int depth[2] = { scale99 (q[9]), scale99 (q[10]) };
        for (int i = 1; i <= 43; ++i)
        {
            const bool right = i > bp;
            const int curve = q[right ? 12 : 11];
            const uint8_t* t = (curve == 0 || curve == 3) ? kCurveLin : kCurveExp;
            const int amount = std::min ((t[std::min (std::abs (i - bp), 35)] * depth[right]) >> 8, 127);
            const int base = kLogLevel[q[16]];
            const int v = (curve & 2) ? std::max (base - amount, 0) : std::min (base + amount, 127);
            scalingCurve[op][i - 1] = uint8_t (v << 1);
        }

        velGain[op] = uint8_t (q[15] * 32);
        velOffset[op] = uint8_t (15 - 2 * q[15]);

        if (q[17] == 0)
            opPitch[op] = uint16_t ((kFreqCoarse[q[18]] + kFreqFine[q[19]] + 0x232C) & 0xFFFE);
        else
        {
            static constexpr uint16_t decade[4] = { 0, 0x3526, 0x6A4C, 0x9F74 };
            opPitch[op] = uint16_t ((q[19] * 136 + 0x16AC + decade[q[18] & 3]) | 1);
        }
        opDetune[op] = int8_t (q[20] - 7);
        opRateScale[op] = q[13];
        opAms[op] = q[14];

        for (int v = 0; v < kNumVoices; ++v)
        {
            auto& e = env[op][v];
            for (int i = 0; i < 4; ++i)
            {
                e.rate[i] = uint8_t ((q[i] * 164) >> 8);
                e.target40[i] = uint8_t (kLogLevel[q[4 + i]] >> 1);
            }
            e.rateScaling = uint8_t (std::clamp ((voicePitch[v] >> 8) - 16, 0, 27) * opRateScale[op] / 7.0 + 0.5);
            e.updateRate();
            if (e.stage == 2 || ! (e.stage == 3 && e.level == e.target && e.level >= 0xFF0)) e.updateTarget();
        }
    }
    for (int v = 0; v < kNumVoices; ++v) writeFrequency (v);

    for (int i = 0; i < 4; ++i)
    {
        pegRate[i] = kPitchEgRate[pt[(size_t) (126 + i)]];
        pegLevel[i] = kPitchEgLevel[pt[(size_t) (130 + i)]];
    }

    // LFO
    const int speed = pt[137] == 0 ? 1 : scale99 (pt[137]);
    lfoInc = uint16_t (speed * (speed < 160 ? 11 : ((speed - 160) >> 2) + 11));
    const int a = 99 - pt[138];
    lfoDelayInc = uint16_t ((((a & 15) | 16) << 9) >> (7 - (a >> 4)));
    lfoPmd = uint8_t (scale99 (pt[139]));
    lfoAmd = uint8_t (scale99 (pt[140]));
    static constexpr uint8_t pms[8] = { 0, 10, 20, 33, 55, 92, 153, 255 };
    lfoPms = pms[pt[143]];
}

//==============================================================================
// Pitch
int Engine::keyFrequency (int note) const
{
    const int n = std::clamp (note + pt[144] - 24, 0, 127);
    const int hi = kKeyToLogF[n];
    return hi << 8 | (hi & 3) * 0x54;
}

void Engine::writeVoicePitch (int v, int value)
{
    const int f = std::max (value + pegCurrent[v] - 0x1BA8, 0) + 0x100 + st.masterTune;
    voicePitch[v] = uint16_t (std::clamp (f, 0, 0xFFFF) >> 2);
    writeFrequency (v);
    const int key = std::clamp ((voicePitch[v] >> 8) - 16, 0, 27);
    for (int op = 0; op < 6; ++op)
        env[op][v].rateScaling = uint8_t (key * opRateScale[op] / 7.0 + 0.5);
}

void Engine::writeFrequency (int v)
{
    for (int op = 0; op < 6; ++op)
    {
        int f = (opPitch[op] >> 2) + opDetune[op];
        if (! (opPitch[op] & 1)) f += voicePitch[v] + pitchModReg;
        freq[op][v] = uint16_t (std::clamp (f, 0, 0x3FFF));
        phaseInc[op][v] = rom.exp22[freq[op][v]];
    }
}

//==============================================================================
// Notes
void Engine::gate (int v, bool on)
{
    for (int op = 0; op < 6; ++op) env[op][v].gate (on);
    if (on && pt[136]) for (int op = 0; op < 6; ++op) phase[op][v] = 0;
}

void Engine::startLfo()
{
    if (pt[138] != 0) { lfoDelayAcc = 0; lfoFade = 0; }
    if (pt[141] != 0) lfoPhase = 0x7FFF;
}

void Engine::loadVoice (int v, int keyFreq)
{
    const int k = std::min ((keyFreq >> 8) >> 2, 42);
    for (int op = 0; op < 6; ++op)
    {
        const int vol = std::min (velOffset[op] + ((velGain[op] * kVelScale[currentVel]) >> 8), 255);
        const int total = std::min (vol + scalingCurve[op][k], 255);
        opLevel[op][v] = env[op][v].outLevel = uint8_t (std::max (total, 4));
    }
}

void Engine::noteOn (int note, int velocity)
{
    if (velocity <= 0) { noteOff (note); return; }
    currentVel = uint8_t (kMidiVel[std::min (velocity, 127) >> 2] >> 2);

    if (st.mono) { noteOnMono (note, currentVel); return; }

    int v = -1;
    for (int i = 0; i < kNumVoices; ++i)
        if (const int c = (nextVoice + i) & 15; ! (vs[c].status & Active)) { v = c; break; }
    if (v < 0) // the hardware would drop the note here; take the oldest voice instead
    {
        v = 0;
        for (int i = 1; i < kNumVoices; ++i) if (vs[i].age < vs[v].age) v = i;
    }
    nextVoice = (v + 1) & 15;
    gate (v, false);

    const auto target = uint16_t (keyFrequency (note));
    const bool porta = portaPedal && portaRate != 0xFF;
    if (porta && st.portaMode)
    {
        for (int i = 0; i < kNumVoices; ++i)
            if (! (vs[i].status & Active)) pitchTarget[i] = target;
        pitchPorta[v] = pitchGliss[v] = lastFreq ? lastFreq : target;
    }
    else
        pitchPorta[v] = pitchGliss[v] = (porta && lastFreq) ? lastFreq : target;
    pitchTarget[v] = lastFreq = target;

    vs[v] = { uint8_t (note), Active, ++ageCounter };
    pegCurrent[v] = uint16_t (pegLevel[3] << 7);
    pegStep[v] = 0;
    startLfo();
    loadVoice (v, target);
    writeVoicePitch (v, pitchPorta[v]);
    gate (v, true);
    newestVoice = v;
}

void Engine::releaseVoice (int v)
{
    vs[v].status = Off;
    pegStep[v] = 4;
    gate (v, false);
}

void Engine::noteOff (int note)
{
    if (st.mono) { noteOffMono (note); return; }
    for (int v = 0; v < kNumVoices; ++v)
        if (vs[v].note == note && (vs[v].status & Active))
        {
            if (sustain) vs[v].status = Sustained;
            else releaseVoice (v);
            return;
        }
}

void Engine::noteOnMono (int note, int)
{
    monoSustained = false;
    if (heldNotes.size() >= 16) return;
    heldNotes.push_back (uint8_t (note));
    const auto target = uint16_t (keyFrequency (note));
    const bool instant = portaRate == 0xFF;

    if (heldNotes.size() == 1)
    {
        startLfo();
        gate (0, false);
        monoLastNote = uint8_t (note);
        pitchTarget[0] = target;
        if (instant || ! st.portaMode || ! portaPedal || pitchPorta[0] == 0) pitchPorta[0] = pitchGliss[0] = target;
        pegCurrent[0] = uint16_t (pegLevel[3] << 7);
        pegStep[0] = 0;
        vs[0] = { uint8_t (note), Active, ++ageCounter };
        loadVoice (0, target);
        writeVoicePitch (0, pitchPorta[0]);
        gate (0, true);
        newestVoice = 0;
        return;
    }
    if (heldNotes.size() == 2) monoUpwards = note >= monoLastNote;
    else if (monoUpwards ? note < monoLastNote : note >= monoLastNote) return;
    monoLastNote = uint8_t (note);
    pitchTarget[0] = target;
    if (instant || (st.portaMode && ! portaPedal)) pitchPorta[0] = pitchGliss[0] = target;
}

void Engine::noteOffMono (int note)
{
    auto it = std::find (heldNotes.begin(), heldNotes.end(), uint8_t (note));
    if (it == heldNotes.end()) return;
    heldNotes.erase (it);
    if (heldNotes.empty())
    {
        if (sustain) { monoSustained = true; vs[0].status = Sustained; }
        else releaseVoice (0);
        return;
    }
    monoLastNote = monoUpwards ? *std::max_element (heldNotes.begin(), heldNotes.end())
                               : *std::min_element (heldNotes.begin(), heldNotes.end());
    pitchTarget[0] = uint16_t (keyFrequency (monoLastNote));
    if (portaRate == 0xFF || (st.portaMode && ! portaPedal)) pitchPorta[0] = pitchGliss[0] = pitchTarget[0];
}

void Engine::allNotesOff()
{
    heldNotes.clear(); monoSustained = false;
    for (int v = 0; v < kNumVoices; ++v) if (vs[v].status != Off) releaseVoice (v);
}

void Engine::allSoundOff()
{
    heldNotes.clear(); monoSustained = false;
    for (int v = 0; v < kNumVoices; ++v)
    {
        vs[v].status = Off; pegStep[v] = 5;
        ops[v] = {};
        for (int op = 0; op < 6; ++op)
        {
            auto& e = env[op][v];
            e.released = true; e.stage = 3; e.level = e.target = 0xFF0; e.shortDelay = true; e.outLevel = 0xFF;
        }
    }
}

int Engine::activeVoices() const
{
    int n = 0;
    for (int v = 0; v < kNumVoices; ++v)
        for (int op = 0; op < 6; ++op)
            if (! env[op][v].idle()) { ++n; break; }
    return n;
}

//==============================================================================
// Controllers
void Engine::controller (int cc, int value)
{
    switch (cc)
    {
        case 1:  wheelIn = value; updateModSources(); break;
        case 2:  breathIn = value; updateModSources(); break;
        case 4:  footIn = value; updateModSources(); break;
        case 64:
            sustain = value >= 64;
            if (! sustain)
            {
                if (monoSustained) { monoSustained = false; releaseVoice (0); }
                else for (int v = 0; v < kNumVoices; ++v) if (vs[v].status == Sustained) releaseVoice (v);
            }
            break;
        case 65: portaPedal = value >= 64; break;
        case 120: allSoundOff(); break;
        case 123: allNotesOff(); break;
        default: break;
    }
}

void Engine::aftertouch (int value) { touchIn = value; updateModSources(); }
void Engine::pitchBend (int value14) { bendIn = std::clamp (value14 >> 6, 0, 255); updateBend(); }

void Engine::updateModSources()
{
    const ModSource* src[4] = { &st.wheel, &st.foot, &st.breath, &st.aftertouch };
    const int input[4] = { wheelIn, footIn, breathIn, touchIn };
    int range = 0, amp = 0, pitch = 0, bias = 0;
    for (int i = 0; i < 4; ++i)
    {
        const int r = scale99 (std::clamp (src[i]->range, 0, 99));
        const int scaled = (r * input[i]) >> 8;
        if (src[i]->eg)    { range = std::min (range + r, 255); bias = std::min (bias + scaled, 255); }
        if (src[i]->amp)   amp = std::min (amp + scaled, 255);
        if (src[i]->pitch) pitch = std::min (pitch + scaled, 255);
    }
    modAmp = uint8_t (amp);
    modPitch = uint8_t (pitch);
    egBias = uint8_t (255 - std::min (bias + (255 - range), 255));
}

void Engine::updateBend()
{
    const int a = int8_t ((kBend[bendIn >> 1] << 1) ^ 0x80); // -128..126
    int out;
    if (st.bendStep > 0)
    {
        // {number of steps over the half range, size of one step}
        static constexpr uint8_t raw[39] = { 0,0,0, 0x19,0x05,0x55, 0x0D,0x0A,0xAA, 0x09,0x10,0x00, 0x07,0x15,0x55, 0x05,0x1A,0xAA,
                                             0x05,0x20,0x00, 0x03,0x25,0x55, 0x03,0x2A,0xAA, 0x03,0x30,0x00, 0x03,0x35,0x55, 0x03,0x3A,0xAA, 0x03,0x3F,0xFF };
        const uint8_t* e = raw + std::min (st.bendStep, 12) * 3;
        const int magnitude = a < 0 ? ~a : a;
        const int n = (magnitude * e[0]) >> 8;
        const int size = (e[1] << 8 | e[2]) * n;
        out = n == 0 ? 0 : (a < 0 ? ~size : size);
    }
    else
    {
        const int range = std::clamp (st.bendRange, 0, 12);
        const int magnitude = a < 0 ? ~a : a;
        int d;
        if (range == 12) d = magnitude == 126 && a > 0 ? 0xFFFE : (magnitude << 9);
        else             d = (magnitude << 1) * kBendCents[range];
        out = a < 0 ? -(d >> 2) : d >> 2;
    }
    bendValue = int16_t (std::clamp (out, -16384, 16383));
}

//==============================================================================
// 375 Hz control tick
void Engine::controlTick()
{
    pitchEgToggle = ! pitchEgToggle;
    lfoTick();
    ampModTick();
    portamentoTick();
    if (pitchEgToggle) pitchEgTick();
    pitchModTick();
}

void Engine::lfoTick()
{
    const int d = lfoDelayAcc + lfoDelayInc;
    if (d > 0xFFFF)
    {
        lfoFade = uint8_t (std::min (lfoFade + std::max (lfoDelayInc >> 8, 1), 255));
        lfoDelayAcc = 0xFFFF;
    }
    else lfoDelayAcc = uint16_t (d);

    const uint16_t before = lfoPhase;
    lfoPhase = uint16_t (lfoPhase + lfoInc);
    lfoResample = ! (before & 0x8000) && (lfoPhase & 0x8000);

    const uint8_t hi = uint8_t (lfoPhase >> 8);
    uint8_t out = uint8_t (lfoValue);
    switch (pt[142])
    {
        case 0: { uint8_t t = uint8_t (lfoPhase >> 7); if (hi & 0x80) t = uint8_t (~t); out = uint8_t (t + 128); break; }
        case 1: out = uint8_t (~hi); break;
        case 2: out = hi; break;
        case 3: out = (hi & 0x80) ? 0x80 : 0x7F; break;
        case 4: { uint8_t t = kLfoSin[(hi & 64) ? (hi & 63) ^ 63 : hi & 63]; out = (hi & 0x80) ? uint8_t (~t) : t; break; }
        default: if (lfoResample) out = lfoRandom = uint8_t (lfoRandom * 179 + 17); break;
    }
    lfoValue = int8_t (out);
}

void Engine::ampModTick()
{
    int a = std::min (((lfoFade * lfoAmd) >> 8) + modAmp, 255);
    a = std::min (a + egBias, 255) - egBias;
    const uint8_t wave = uint8_t (~uint8_t (lfoValue)) ^ 0x80;
    a = std::min (((a * wave) >> 8) + egBias, 255);
    ampModReg = kAmpMod[255 - a];
}

void Engine::portamentoTick()
{
    const int first = portaHalf ? 8 : 0;
    portaHalf = ! portaHalf;
    for (int v = first; v < first + 8; ++v)
    {
        const int goal = pitchTarget[v];
        int cur = pitchPorta[v];
        const int diff = cur - goal;
        const int gain = st.glissando ? 3 : ((std::abs (diff) >> 8) >> 2) + 1;
        const int delta = gain * portaRate;
        cur = diff >= 0 ? std::max (cur - delta, goal) : std::min (cur + delta, goal);
        pitchPorta[v] = uint16_t (cur);

        int out = cur;
        if (st.glissando)
        {
            int g = pitchGliss[v];
            const bool down = g - cur >= 0x154, up = cur - g >= 0x154;
            if (down || up)
            {
                int hi = (down ? g - 0x154 : g + 0x155) >> 8;
                if (((hi + 1) & 3) == 0) ++hi;
                g = hi << 8 | (hi & 3) * 0x54;
                pitchGliss[v] = uint16_t (g);
            }
            out = g;
        }
        writeVoicePitch (v, out);
    }
}

void Engine::pitchEgTick()
{
    for (int v = 0; v < kNumVoices; ++v)
    {
        const int step = pegStep[v];
        if (step == 3 || step == 5) continue;
        const int i = std::min (step, 3);
        const int goal = pegLevel[i] << 7;
        int cur = pegCurrent[v];
        bool done = cur == goal;
        if (! done && cur > goal) { cur -= pegRate[i]; done = cur < 0 || (cur >> 8) <= (goal >> 8); }
        else if (! done)          { cur += pegRate[i]; done = (cur >> 8) >= (goal >> 8); }
        pegCurrent[v] = uint16_t (done ? goal : cur);
        if (done) pegStep[v] = uint8_t (step + 1);
    }
}

void Engine::pitchModTick()
{
    const int factor = std::min (((lfoFade * lfoPmd) >> 8) + modPitch, 255);
    const int wave = lfoValue;
    const int scaled = (std::abs (wave) * lfoPms) >> 8;
    const int d = wave < 0 ? -(scaled * factor) : scaled * factor;
    const auto total = int16_t ((d >> 1) + bendValue);
    const auto reg = int16_t (total / 16);
    if (reg != pitchModReg)
    {
        pitchModReg = reg;
        for (int v = 0; v < kNumVoices; ++v) writeFrequency (v);
    }
}

//==============================================================================
// Audio
inline double Engine::filter (double x)
{
    double y = x + 1.0000065695182569 * lpX + 0.9471494282369527 * lpY;
    lpX = x; lpY = y;
    for (auto* s : { &s1, &s2 })
    {
        const double in = y;
        y = in + s->b1 * s->x1 + s->b2 * s->x2 - s->a1 * s->y1 - s->a2 * s->y2;
        s->x2 = s->x1; s->x1 = in; s->y2 = s->y1; s->y1 = y;
    }
    return y * 2.1994620400553497e-07;
}

float Engine::renderSample()
{
    if ((tickCountdown -= 1.0) <= 0.0) { controlTick(); tickCountdown += kTickSamples; }

    static constexpr int slot[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
    int32_t out[16];
    const uint16_t* algorithm = kAlgorithm[pt[134]];
    const int fbShift = 8 - pt[135];
    const bool vintage = st.vintage;

    for (int v = 0; v < kNumVoices; ++v)
    {
        bool idle = true;
        for (int op = 0; op < 6; ++op) idle = idle && env[op][v].idle();
        if (idle)
        {
            for (int op = 0; op < 6; ++op) phase[op][v] = (phase[op][v] + phaseInc[op][v]) & 0x7FFFFF;
            out[slot[v]] = 0;
            continue;
        }
        auto& o = ops[v];
        for (int op = firstOp; op < 6; ++op)
        {
            int att = env[op][v].tick (envCounter);
            if (opAms[op]) att += ampModReg << opAms[op];
            att = std::min (att, 0xFFF);

            const uint32_t phi = (phase[op][v] >> 11) + uint32_t (o.mod);
            phase[op][v] = (phase[op][v] + phaseInc[op][v]) & 0x7FFFFF;

            const uint32_t quarter = phi & 1024 ? ~phi & 1023 : phi & 1023;
            const int log = std::min (rom.logSin[quarter] + (att << 2) + comTable[o.com], 0x3FFF);
            int32_t s = int32_t (rom.exp22[0x3FFF ^ log] >> 8);
            if (vintage) s &= s >= 4096 ? ~7 : s >= 2048 ? ~3 : s >= 1024 ? ~1 : ~0;
            if (phi & 2048) s = -s;

            const uint16_t a = algorithm[op];
            const int32_t sum = (a & 16 ? o.mem : 0) + (a & 32 ? s : 0);
            switch (a & 7)
            {
                case 0: o.mod = 0; break;
                case 1: o.mod = s; break;
                case 2: o.mod = sum; break;
                case 3: o.mod = o.mem; break;
                case 4: o.mod = o.fb1; break;
                default: o.mod = (o.fb1 + o.fb2) >> fbShift; break;
            }
            o.mem = sum;
            if (a & 8) { o.fb2 = o.fb1; o.fb1 = s; }
            o.com = uint8_t (a >> 6);
        }
        out[slot[v]] = o.mem;
    }
    ++envCounter;
    firstOp = 0;

    double y = 0;
    if (vintage) for (int i = 0; i < 16; ++i) y = filter (out[i] * (16.0 / 32768.0));
    else       { for (int i = 0; i < 16; ++i) y += out[i]; y /= 32768.0; }
    return float (y);
}

//==============================================================================
void Resampler::prepare (double hostRate)
{
    step = kNativeRate / hostRate;
    const double pi = std::acos (-1.0);
    const double cutoff = std::min (1.0, hostRate / kNativeRate) * 0.96;
    const double beta = 8.0;
    auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
    table.assign ((size_t) ((kPhases + 1) * kTaps), 0.0f);
    for (int p = 0; p <= kPhases; ++p)
    {
        double sum = 0, row[kTaps];
        for (int t = 0; t < kTaps; ++t)
        {
            const double x = t - (kTaps / 2 - 1) - double (p) / kPhases;
            const double r = x / (kTaps / 2);
            const double w = std::abs (r) < 1 ? bessel (beta * std::sqrt (1 - r * r)) / bessel (beta) : 0;
            row[t] = (std::abs (x) < 1e-9 ? cutoff : std::sin (pi * cutoff * x) / (pi * x)) * w;
            sum += row[t];
        }
        for (int t = 0; t < kTaps; ++t) table[(size_t) (p * kTaps + t)] = float (row[t] / sum);
    }
    reset();
}

void Resampler::reset() { history.fill (0); write = 0; position = 0; }

float Resampler::interpolate() const
{
    const double f = position * kPhases;
    const int p = int (f);
    const float frac = float (f - p);
    const float* a = &table[(size_t) (p * kTaps)];
    const float* b = a + kTaps;
    const float* h = &history[(size_t) write]; // oldest first
    float s = 0;
    for (int t = 0; t < kTaps; ++t) s += h[t] * (a[t] + frac * (b[t] - a[t]));
    return s;
}

} // namespace dx7
