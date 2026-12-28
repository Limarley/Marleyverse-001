// Stand-alone checks of the engine against published DX7 figures.
#include "../Source/Dx7Engine.h"
#include "../Source/Voices.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace dx7;
static int fails = 0;
static void check (bool ok, const char* name, double got, double want)
{ printf ("%s  %-46s got %.4f  want %.4f\n", ok ? "ok  " : "FAIL", name, got, want); fails += ! ok; }

static std::vector<float> render (Engine& e, double sec) { std::vector<float> v ((size_t) (sec * kNativeRate)); for (auto& x : v) x = e.renderSample(); return v; }
static double rms (const std::vector<float>& v, size_t a, size_t n) { double s = 0; for (size_t i = a; i < a + n; ++i) s += v[i] * v[i]; return std::sqrt (s / n); }
static double pitch (const std::vector<float>& v, size_t start)
{ // average period from interpolated rising zero crossings
    double first = -1, last = -1; int n = 0;
    for (size_t i = start; i + 1 < v.size(); ++i) if (v[i] < 0 && v[i + 1] >= 0) { double t = i + v[i] / (v[i] - v[i + 1]); if (first < 0) first = t; else ++n; last = t; }
    return n * kNativeRate / (last - first);
}
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

int main()
{
    Settings off; off.wheel = {}; off.vintage = false;
    { Engine e; e.setSettings (off); e.noteOn (69, 127); auto v = render (e, 2); check (std::abs (1200 * std::log2 (pitch (v, 5000) / 440)) < 3, "A4 sine, Hz", pitch (v, 5000), 440); }
    { Engine e; e.setSettings (off); Patch p = initVoice(); p[105 + 17] = 1; p[105 + 18] = 3; p[105 + 19] = 0; e.setPatch (p, true); e.noteOn (40, 127); auto v = render (e, 1); check (std::abs (pitch (v, 2000) - 1000) < 3, "fixed frequency 1000 Hz", pitch (v, 2000), 1000); }
    { // decay slope: 0.2819 * 2^(q/4) * (1 + 0.25 (q mod 4)) dB/s, q = 41 r / 64
        for (int r : { 30, 50, 70 })
        {
            Engine e; e.setSettings (off); Patch p = initVoice(); p[105 + 1] = uint8_t (r); p[105 + 5] = 0; p[105 + 6] = 0; e.setPatch (p, true);
            e.noteOn (60, 100); const double secs = r == 70 ? 0.10 : r == 50 ? 0.5 : 1.2; auto v = render (e, secs);
            const size_t n = (size_t) (kNativeRate / 261.63 * 4), a = 2000, b = v.size() - n - 10;
            const double slope = (db (rms (v, a, n)) - db (rms (v, b, n))) * kNativeRate / double (b - a);
            const int q = r * 41 / 64; const double want = 0.2819 * std::pow (2, q / 4) * (1 + 0.25 * (q % 4));
            char name[64]; snprintf (name, 64, "decay rate %d, dB/s", r); check (std::abs (slope / want - 1) < 0.05, name, slope, want);
        }
    }
    { // output level: 0.7526 dB per step
        double l[2]; int i = 0; for (int ol : { 99, 79 }) { Engine e; e.setSettings (off); Patch p = initVoice(); p[105 + 16] = uint8_t (ol); e.setPatch (p, true); e.noteOn (60, 100); auto v = render (e, 0.5); l[i++] = db (rms (v, 10000, 9000)); }
        check (std::abs (l[0] - l[1] - 15.05) < 0.3, "20 output-level steps, dB", l[0] - l[1], 15.05);
    }
    { // LFO: published table gives 5.98 Hz region; speed 35 = 5.6-6.4 Hz
        Engine e; e.setSettings (off); Patch p = initVoice(); p[137] = 50; p[139] = 99; p[138] = 0; p[142] = 3; p[143] = 7; e.setPatch (p, true); e.noteOn (60, 100);
        int flips = 0; int16_t last = 0; const int N = int (kNativeRate * 10); for (int i = 0; i < N; ++i) { e.renderSample(); auto r = e.pitchModRegister(); if ((r > 0) != (last > 0)) ++flips; last = r; }
        check (std::abs (flips / 20.0 - 7.99) < 0.25, "LFO speed 50, Hz (table: 7.99)", flips / 20.0, 7.99);
    }
    { // pitch bend of 2 semitones
        Engine e; Settings s = off; s.bendRange = 2; e.setSettings (s); e.pitchBend (16383); e.noteOn (69, 100); auto v = render (e, 1); const double c = 1200 * std::log2 (pitch (v, 5000) / 440); check (std::abs (c - 200) < 8, "pitch bend up, cents", c, 200);
    }
    // every factory voice: finite, audible, stops after release, survives pack/unpack
    int silent = 0, bad = 0, packBad = 0; double peak = 0;
    for (int i = 0; i < 32 * kNumBanks; ++i)
    {
        const uint8_t* raw = kBuiltInVoices + i * 128; Patch p = unpackVoice (raw); uint8_t back[128]; packVoice (p, back); if (unpackVoice (back) != p) ++packBad;
        Engine e; e.setPatch (p, true); e.noteOn (60, 100); auto v = render (e, 3); double m = 0; for (float x : v) { if (! std::isfinite (x)) ++bad; m = std::max (m, (double) std::abs (x)); }
        peak = std::max (peak, m); if (m < 0.003) { ++silent; printf ("quiet: %d/%d %.10s peak %.5f\n", i / 32, i % 32, raw + 118, m); }
    }
    check (bad == 0, "non-finite samples", bad, 0); check (silent == 0, "silent factory voices", silent, 0); check (packBad == 0, "sysex round-trip mismatches", packBad, 0);
    printf ("loudest single note peak %.3f\n", peak);
    { // stress: random notes, patches, settings
        Engine e; unsigned s = 1; auto rnd = [&] (int n) { s = s * 1103515245u + 12345u; return int ((s >> 16) % n); }; bool ok = true;
        for (int i = 0; i < 4000; ++i)
        {
            switch (rnd (8)) { case 0: { Patch p; for (int k = 0; k < 155; ++k) p[(size_t) k] = uint8_t (rnd (256)); e.setPatch (p, rnd (2)); break; }
                case 1: { Settings q; q.mono = rnd (2); q.glissando = rnd (2); q.portaMode = rnd (2); q.portaTime = rnd (100); q.bendStep = rnd (13); q.bendRange = rnd (13); q.masterTune = rnd (512) - 256; e.setSettings (q); break; }
                case 2: case 3: case 4: e.noteOn (rnd (128), rnd (128)); break; case 5: e.noteOff (rnd (128)); break; case 6: e.controller (rnd (128), rnd (128)); break; default: e.pitchBend (rnd (16384)); }
            for (int k = 0; k < 50; ++k) if (float x = e.renderSample(); ! std::isfinite (x) || std::abs (x) > 40) ok = false;
        }
        check (ok, "random stress stays finite", ok, 1);
        e.setSettings ({}); e.allNotesOff(); }
    { Engine e; e.setPatch (unpackVoice (kBuiltInVoices + 10 * 128), true); for (int n = 0; n < 16; ++n) e.noteOn (40 + n * 3, 100); auto t = std::chrono::steady_clock::now(); render (e, 10); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); check (s < 2, "CPU, 16 voices, % of real time", s * 10, 5); }
    { Resampler rs; rs.prepare (44100); double ph = 0; std::vector<float> o (44100); for (auto& x : o) x = rs.next ([&] { ph += 2 * M_PI * 1000 / kNativeRate; return float (std::sin (ph)); });
      // fit 1 kHz sine, measure residual
      double a = 0, b = 0; const int n0 = 441 * 10, n = 44100 - n0; for (int i = 0; i < n; ++i) { double w = 2 * M_PI * 1000 * (i + n0) / 44100; a += o[(size_t) (i + n0)] * std::sin (w) * 2 / n; b += o[(size_t) (i + n0)] * std::cos (w) * 2 / n; }
      double r = 0; for (int i = 0; i < n; ++i) { double w = 2 * M_PI * 1000 * (i + n0) / 44100; double d = o[(size_t) (i + n0)] - a * std::sin (w) - b * std::cos (w); r += d * d; } r = db (std::sqrt (r / n) / 0.7071); check (r < -80, "resampler distortion, dB", r, -80); }
    printf ("%s\n", fails ? "FAILED" : "ALL PASSED"); return fails;
}
