// Fidelity test: plays factory voices on VDX7 (an open-source emulator that runs the
// DX7 v1.8 firmware) and on the Marleyverse engine, and reports the difference.
// Uses only VDX7's public interface: MIDI in, panel buttons, memory map and audio out.
// Usage: compare <first voice> <last voice>
#include "dx7.h"
#include "../Source/Dx7Engine.h"
#include "../Source/FactoryVoices.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

struct Reference
{
    App_ToSynth ts; App_ToGui tg; ToSynth* pts = &ts; ToGui* ptg = &tg;
    std::unique_ptr<DX7> d;
    long samples = 0;
    Reference() : d (new DX7 (pts, ptg, nullptr)) { d->start(); run (100000); }
    std::vector<float> run (int n)
    {
        std::vector<float> out; float buf[64]; Message m;
        while ((int) out.size() < n)
        {
            while (ptg->pop (m)) {}
            if (! d->haveMsg && pts->pop (m)) { d->msg = m; d->haveMsg = true; }
            d->run();
            int c = 0; d->egs.clock (buf, c, 4 * d->inst->cycles);
            for (int i = 0; i < c; ++i) out.push_back (buf[i]);
            samples += c;
        }
        return out;
    }
    void midi (std::initializer_list<int> b) { for (int x : b) d->midiSerialRx.write ((uint8_t) x); }
    void press (int b) { pts->buttondown (Message::CtrlID (b)); run (5000); pts->buttonup (Message::CtrlID (b)); run (5000); }
};

int main (int argc, char** argv)
{
    if (argc > 1 && argv[1][0] == 't') // measure the control tick of the firmware
    {
        Reference r; long first = 0, last = 0; int n = 0; uint8_t old = r.d->memory[0x232C];
        for (int k = 0; k < 200000; ++k) { r.run (1); const uint8_t now = r.d->memory[0x232C]; if (now != old) { if (! first) first = r.samples; else ++n; last = r.samples; old = now; } }
        printf ("tick period %.3f samples\n", double (last - first) / n); return 0;
    }
    const int first = argc > 1 ? atoi (argv[1]) : 0, last = argc > 2 ? atoi (argv[2]) : 255;
    const int notes[3] = { 36, 60, 84 }, vels[3] = { 100, 60, 127 };
    for (int i = first; i <= last; ++i)
    {
        Reference r;
        r.d->setBank (i / 32, false);
        r.d->memory[0x1000 + (i % 32) * 128 + 111] |= 8; // key sync on, so both sides start from the same phase
        r.press (i % 32);
        const uint8_t* raw = dx7::kFactoryVoices + i * 128;
        auto patch = dx7::unpackVoice (raw); patch[136] = 1;
        const int note = notes[i % 3], vel = vels[i % 3];
        uint8_t* m = r.d->memory;
        r.midi ({ 0x90, note, vel });
        int v = -1;
        for (int g = 0; g < 4000 && v < 0; ++g) { r.run (1); if ((m[0x30F1] & 3) == 1) v = m[0x30F1] >> 2; }
        if (v < 0) { printf ("%3d NOKEY %.10s\n", i, raw + 118); continue; }
        const uint8_t snap[] = { m[0xD7], m[0xD8], m[0xDD], m[0xDE], m[0xDB], m[0x232C], m[9], m[10], m[0x30F2], m[0x30F3] };
        const long clock = r.samples;
        auto start = [&] (dx7::Engine& e, int firstOp)
        {
            dx7::Settings s; s.wheel = {}; e.setSettings (s); e.setPatch (patch, true);
            e.setNextVoice (v); e.noteOn (note, vel);
            e.syncLfo (uint16_t (snap[0] << 8 | snap[1]), uint16_t (snap[2] << 8 | snap[3]), snap[4], (snap[5] & 0x80) != 0);
            e.syncClocks (uint16_t (clock - (firstOp ? 1 : 0)), std::max (1.0, (3140 + 12 - (snap[6] << 8 | snap[7])) * 4 / 96.0));
            e.syncPitchMod (int16_t (int16_t (snap[8] << 8 | snap[9]) / 16));
            e.startAtOperator (firstOp);
        };
        dx7::Engine e; start (e, 0);
        int lb = 0, pb = 0;
        for (int op = 0; op < 6; ++op)
        {
            lb += e.opLevelRegister (op, v) != m[0x3080 + op * 16 + v];
            const int opw = m[0x3020 + 2 * op] << 8 | m[0x3021 + 2 * op], det = m[0x3030 + op];
            int fr = (opw >> 2) + (det & 8 ? -(det & 7) : det);
            if (! (opw & 1)) fr += ((m[0x3000 + 2 * v] << 8 | m[0x3001 + 2 * v]) >> 2) + int16_t (m[0x30F2] << 8 | m[0x30F3]) / 16;
            pb += e.frequencyRegister (op, v) != std::min (std::max (fr, 0), 0x3FFF);
        }
        const int N = 49096, off = 24548;
        auto a = r.run (N); 
        // the key-on lands on one of the six operator slots of a chip cycle: find which
        int slot = 0; double least = 1e9;
        for (int k = 0; k < 6; ++k)
        {
            dx7::Engine t; start (t, k); std::vector<float> c (2000); for (auto& x : c) x = t.renderSample();
            for (int L = -3; L <= 3; ++L) { double q = 0; for (int n = 8; n < 1900; ++n) q += (a[n] - c[n + L]) * (a[n] - c[n + L]); if (q < least) { least = q; slot = k; } }
        }
        dx7::Engine f; start (f, slot);
        std::vector<float> b (a.size()); for (auto& x : b) x = f.renderSample();
        r.midi ({ 0x80, note, 64 }); auto a2 = r.run (off); f.noteOff (note); a.insert (a.end(), a2.begin(), a2.end()); while (b.size() < a.size()) b.push_back (f.renderSample());
        double ref = 1e-9, best = 1e9; const int H = 40000; int lag = 0;
        for (int k = 8; k < H; ++k) ref += a[k] * a[k];
        for (int L = -4; L <= 4; ++L) { double q = 1e-12; for (int k = 8; k < H; ++k) { double d = a[k] - b[k + L]; q += d * d; } if (q < best) { best = q; lag = L; } }
        double env = 0; int w = 0;
        for (int k = 0; k + 2455 < (int) b.size(); k += 2455)
        { double x = 0, y = 0; for (int j = k; j < k + 2455; ++j) { x += a[j] * a[j]; y += b[j] * b[j]; } if (x / 2455 > 1e-6) { env += std::abs (10 * std::log10 (x / (y + 1e-12))); ++w; } }
        const auto p = e.patch();
        printf ("%3d %d %d %.1f %d %.3f %d alg%d fb%d lfo%d/%d/%d ams%d n%d %.10s\n", i, lb, pb, 10 * std::log10 (best / ref), lag, env / std::max (w, 1), p[136], p[134] + 1, p[135], p[139], p[140], p[142], p[14] | p[35] | p[56] | p[77] | p[98] | p[119], note, raw + 118);
        fflush (stdout);
    }
}
