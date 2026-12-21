// Trombone + supersaw together: levels, mutes, shared pitch, stuck notes, speed.
#include "../Source/Rig.h"
#include <chrono>
#include <cstdio>
#include <string>
using namespace tromboza;
struct St { std::vector<float> l, r; };
static St render (Rig& e, double fs, double sec)
{
    St s; s.l.resize ((size_t) (fs * sec)); s.r.resize (s.l.size());
    for (size_t i = 0; i < s.l.size(); i += 100) e.process (&s.l[i], &s.r[i], (int) std::min<size_t> (100, s.l.size() - i));
    return s;
}
static double rms (const std::vector<float>& b, size_t a, size_t z) { double s = 0; for (size_t i = a; i < z; ++i) s += b[i] * b[i]; return std::sqrt (s / (double) (z - a)); }
static double cents (const std::vector<float>& b, size_t at, double fs, double hz)
{
    const double T = fs / hz; const int lo = (int) (T * .89), hi = (int) (T * 1.12) + 1, N = (int) (0.15 * fs); std::vector<double> c;
    for (int k = lo - 1; k <= hi + 1; ++k) { double s = 0, a = 1e-12, d = 1e-12; for (int i = 0; i < N; ++i) { const double x = b[at + (size_t) i], y = b[at + (size_t) (i + k)]; s += x * y; a += x * x; d += y * y; } c.push_back (s / std::sqrt (a * d)); }
    size_t m = 1; for (size_t i = 1; i + 1 < c.size(); ++i) if (c[i] > c[m]) m = i;
    return 1200 * std::log2 (T / (lo - 1 + (double) m + 0.5 * (c[m - 1] - c[m + 1]) / (c[m - 1] - 2 * c[m] + c[m + 1])));
}
static double hz (double n) { return 440 * std::pow (2.0, (n - 69) / 12); }
int main()
{
    int fails = 0; char m[200];
    auto check = [&] (bool ok, const char* w) { printf ("%s  %s\n", ok ? "PASS" : "FAIL", w); fails += ! ok; };
    auto make = [] (Rig& e, bool t, bool s, double fs = 48000) { e.setParam (pTromboneOn, t); e.setParam (pSawOn, s); e.setParam (pRoomMix, 0); e.setParam (pHumanize, 0); e.prepare (fs); };
    {
        double v[4]; int i = 0;
        for (int k : { 0, 1, 2, 3 }) { Rig e; make (e, k & 1, k & 2); e.noteOn (58, .8f); const auto b = render (e, 48000, 1); v[i++] = rms (b.l, 24000, 44000); }
        snprintf (m, sizeof m, "levels: both muted %.5f, trombone %.3f, saw %.3f, both %.3f", v[0], v[1], v[2], v[3]);
        check (v[0] == 0 && v[1] > .02 && v[2] > .05 && v[3] > v[1] && v[3] > v[2], m);
        Rig e; make (e, true, false); Engine o; o.setParam (pRoomMix, 0); o.setParam (pHumanize, 0); o.prepare (48000); e.noteOn (58, .8f); o.noteOn (58, .8f);
        const auto b = render (e, 48000, .5); std::vector<float> l (24000), r (24000); for (size_t q = 0; q < 24000; q += 32) o.process (&l[q], &r[q], (int) std::min<size_t> (32, 24000 - q));
        double d = 0; for (size_t q = 0; q < 24000; ++q) d = std::max (d, (double) std::abs (l[q] - b.l[q])); snprintf (m, sizeof m, "with the saw muted the trombone is unchanged (largest difference %.2g)", d); check (d < 2e-3, m);
    }
    {
        Rig e; make (e, true, true); e.noteOn (58, .8f); render (e, 48000, .5); double worst = 0; float last = 0;
        auto steps = [&] (const St& s) { double w = 0; for (float x : s.l) { w = std::max (w, (double) std::abs (x - last)); last = x; } return w; };
        const double normal = steps (render (e, 48000, .3)); for (int i = 0; i < 6; ++i) { e.setParam (pSawOn, (float) (i & 1)); worst = std::max (worst, steps (render (e, 48000, .1))); e.setParam (pTromboneOn, (float) ((i >> 1) & 1)); worst = std::max (worst, steps (render (e, 48000, .1))); }
        snprintf (m, sizeof m, "muting while playing does not click (largest step %.3f, normal %.3f)", worst, normal); check (worst < normal * 1.25, m);
    }
    {
        double w = 0;
        for (int mode : { 0, 1, 2, 3 }) for (float tr : { 0.f, -5.f }) for (float tm : { 0.f, 1.f }) for (float tn : { 440.f, 443.f })
        {
            Rig e; make (e, false, true); e.setParam (pSawVoices, (float) mode); e.setParam (pSawDensity, 1); e.setParam (pTranspose, tr); e.setParam (pTemperament, tm); e.setParam (pTune, tn); e.setParam (pBreath, 0); e.prepare (48000);
            e.noteOn (64, .8f); const auto b = render (e, 48000, .8); const double want = hz (e.trombone.tempered (64 + (int) tr)) * tn / 440; w = std::max (w, std::abs (cents (b.l, 20000, 48000, want)));
            e.pitchBend (-1); const auto c = render (e, 48000, .8); w = std::max (w, std::abs (cents (c.l, 20000, 48000, want * std::pow (2.0, -2 / 12.0))));
        }
        for (int mode : { 0, 2, 3 })       // slurred notes keep the temperament of the new note
        {
            Rig e; make (e, false, true); e.setParam (pSawVoices, (float) mode); e.setParam (pSawDensity, 1); e.setParam (pTemperament, 1); e.prepare (48000);
            e.noteOn (60, .8f); render (e, 48000, .3); e.noteOn (64, .8f); const auto b = render (e, 48000, .9); w = std::max (w, std::abs (cents (b.l, 25000, 48000, hz (e.trombone.tempered (64)))));
        }
        snprintf (m, sizeof m, "saw plays the trombone's pitch: transpose, temperament, tuning, bend (worst %.1f cents)", w); check (w < 8, m);
        Rig e; make (e, false, true); e.setParam (pSawDensity, 1); e.setParam (pSlidePolicy, 2); e.setParam (pSlideTime, 600); e.prepare (48000); e.noteOn (53, .8f); render (e, 48000, .4); e.noteOn (47, .3f); w = 0;
        for (int i = 0; i < 8; ++i) { const auto b = render (e, 48000, .4); if (i > 2) w = std::max (w, std::abs (cents (b.l, 2000, 48000, hz (47)))); } snprintf (m, sizeof m, "saw arrives with the slide (%.1f cents)", w); check (w < 8, m);
    }
    {
        Rig e; make (e, true, true); e.setParam (pSawVoices, 1); e.setParam (pSawAttack, 2); e.prepare (48000); for (int n : { 48, 55, 64, 71 }) e.noteOn (n, .8f); render (e, 48000, .3); const int v = e.sawVoices();
        e.setSustain (true); for (int n : { 48, 55, 64, 71 }) e.noteOff (n); render (e, 48000, .5); const int h = e.sawVoices(); e.setSustain (false); const auto b = render (e, 48000, 3);
        snprintf (m, sizeof m, "poly chord: %d voices, %d held by the pedal, %d after release", v, h, e.sawVoices()); check (v == 4 && h == 4 && e.sawVoices() == 0 && rms (b.l, 130000, 140000) < 1e-5, m);
    }
    {
        Noise q; bool finite = true; double peak = 0; int stuck = 0; auto u = [&] { return (float) (q.next() * .5 + .5); };
        for (double fs : { 44100., 48000., 96000., 192000. }) for (int run = 0; run < 12; ++run)
        {
            Rig e; e.prepare (fs);
            for (int i = 0; i < 60; ++i)
            {
                for (int k = 0; k < 8; ++k) { const int j = (int) (u() * (numParams - 1) + .5f); const auto& pi = paramInfo[j]; float v = pi.min + u() * (pi.max - pi.min); if (pi.choices || j == pSawOctave) v = std::round (v); if (j != pGain) e.setParam (j, v); }
                const int n = 20 + (int) (u() * 80); if (u() > .4) e.noteOn (n, u()); else e.noteOff (n); if (u() > .9) e.setSustain (u() > .5); e.pitchBend ((float) q.next());
                const auto b = render (e, fs, .02); for (float x : b.l) { finite = finite && std::isfinite (x); peak = std::max (peak, (double) std::abs (x)); }
            }
            e.setSustain (false); for (int n = 0; n < 128; ++n) e.noteOff (n); e.setParam (pSawRelease, 20); render (e, fs, 1); stuck += e.sawVoices();
        }
        snprintf (m, sizeof m, "random notes, modes and settings: finite, peak %.2f, stuck voices %d", peak, stuck); check (finite && peak <= 1 && stuck == 0, m);
    }
    {
        // every effect must be audible, keep a sane level, stay free of DC, and end in silence
        struct Fx { const char* name; std::vector<std::pair<int, float>> set; };
        const Fx list[] = { { "fuzz", { { pHornFuzz, 80 }, { pHornDirt, 1 } } }, { "fold", { { pHornFold, 80 }, { pHornDirt, 1 } } }, { "crush", { { pHornCrush, 70 }, { pHornDirt, 1 } } }, { "ring", { { pHornRing, 100 }, { pRingHz, 90 }, { pHornDirt, 1 } } },
            { "grains", { { pGrainMix, 100 } } }, { "tape reverse", { { pTapeMix, 100 } } }, { "tape half speed", { { pTapeMix, 100 }, { pTapeMode, 1 } } }, { "wow", { { pTapeWow, 100 } } }, { "stutter", { { pStutter, 1 } } },
            { "delay", { { pDelayMix, 60 } } }, { "space", { { pSpaceMix, 60 }, { pSpaceDecay, 2 } } }, { "8 players", { { pPlayers, 8 }, { pScatter, 5 } } } };
        Rig ref; make (ref, true, false); ref.noteOn (53, .8f); render (ref, 48000, 1); const auto r0 = render (ref, 48000, 1); const double base = rms (r0.l, 0, 48000); bool ok = true; std::string text;
        for (const auto& fx : list)
        {
            Rig e; make (e, true, false); e.noteOn (53, .8f); render (e, 48000, .9); for (auto& [q, v] : fx.set) e.setParam (q, v); if (fx.set[0].first == pPlayers) { e.noteOff (53); e.noteOn (53, .8f); } render (e, 48000, .1);
            const auto b = render (e, 48000, 1); double diff = 0, dc = 0; for (size_t i = 0; i < 48000; ++i) { diff += std::pow (b.l[i] - r0.l[i], 2); dc += b.l[i]; }
            const double db = 20 * std::log10 (rms (b.l, 0, 48000) / base); e.noteOff (53); if (fx.set[0].first == pStutter) e.setParam (pStutter, 0); const auto t = render (e, 48000, 14); const double end = rms (t.l, 13 * 48000, 14 * 48000);
            const bool good = std::sqrt (diff / 48000) > base * .1 && std::abs (db) < 7 && std::abs (dc / 48000) < .01 && end < 1e-4; ok = ok && good; char q[90]; snprintf (q, sizeof q, " %s %+.0f dB%s,", fx.name, db, good ? "" : " (!)"); text += q;
        }
        check (ok, ("effects:" + text).c_str());
    }
    {
        // knobs may be anywhere: with the switch off the sound is exactly the clean one, and switching does not click
        Rig a, b; for (Rig* e : { &a, &b }) make (*e, true, true); for (int q : { pHornFuzz, pHornFold, pHornCrush, pHornRing, pHornClean, pSawFuzz, pSawCrush }) b.setParam (q, 80);
        a.noteOn (53, .8f); b.noteOn (53, .8f); const auto x = render (a, 48000, 1), y = render (b, 48000, 1); double d = 0; for (size_t i = 0; i < x.l.size(); ++i) d = std::max (d, (double) std::abs (x.l[i] - y.l[i]));
        for (int q : { pHornCrush, pSawCrush, pHornRing }) b.setParam (q, 0);
        float last = y.l.back(); auto step = [&] (const St& s) { double w = 0; for (float v : s.l) { w = std::max (w, (double) std::abs (v - last)); last = v; } return w; };
        b.setParam (pHornDirt, 1); b.setParam (pSawDirt, 1); const double on1 = step (render (b, 48000, .1)), normal = step (render (b, 48000, .5)); b.setParam (pHornDirt, 0); b.setParam (pSawDirt, 0); const double off1 = step (render (b, 48000, .1)); render (b, 48000, 1);
        snprintf (m, sizeof m, "dirt switch: off is clean (difference %.1g), switching steps %.2f / %.2f, normal %.2f", d, on1, off1, normal); check (d == 0 && on1 < normal * 1.3 && off1 < normal * 1.3, m);
    }
    {
        bool ok = true; std::string text;
        for (int i = 0; i < numPresets; ++i)
        {
            Rig e; for (int q = 0; q < numParams; ++q) e.setParam (q, paramInfo[q].def); for (int q = 0; q < presets[i].n; ++q) { const auto& v = presets[i].v[q]; ok = ok && v.v >= paramInfo[v.p].min && v.v <= paramInfo[v.p].max; e.setParam (v.p, v.v); }
            const auto& sp = specs[(int) e.getParam (pInstrument)]; e.prepare (48000); e.noteOn ((sp.low + sp.high) / 2, .85f); const auto b = render (e, 48000, 2.5); const double db = 20 * std::log10 (rms (b.l, 48000, 120000)); if (db < -27 || db > -7) { ok = false; char q[80]; snprintf (q, sizeof q, " %s %.0f dB", presets[i].name, db); text += q; }
        }
        check (ok, ("presets are in range and comparably loud" + text).c_str());
    }
    for (int k : { 3, 4 })
    {
        Rig e; make (e, true, true); for (int q : { pHornFuzz, pHornFold, pSawFuzz, pGrainMix, pTapeMix, pTapeWow, pDelayMix, pSpaceMix }) e.setParam (q, 50); e.setParam (pHornDirt, 1); e.setParam (pSawDirt, 1); e.setParam (pPlayers, k == 4 ? 8.f : 1.f); e.prepare (48000); e.noteOn (53, .8f);
        const auto t = std::chrono::steady_clock::now(); render (e, 48000, 5); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * 20;
        snprintf (m, sizeof m, "one core load, every effect on, %d player(s): %.1f %%", k == 4 ? 8 : 1, s); check (s < 45, m);
    }
    for (int k : { 0, 1, 2 })
    {
        Rig e; make (e, true, k > 0); e.setParam (pSawVoices, k == 2 ? 1.f : 0.f); if (k == 2) e.setParam (pSawDensity, 16); e.prepare (48000); for (int n : { 48, 52, 55, 59, 62, 65, 69, 72 }) if (k == 2 || n == 48) e.noteOn (n, .8f);
        const auto t = std::chrono::steady_clock::now(); render (e, 48000, 5); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * 20;
        snprintf (m, sizeof m, "one core load, %s: %.1f %%", k == 0 ? "saw muted" : k == 1 ? "both layers" : "8 notes of 16 saws", s); check (s < 25, m);
    }
    printf (fails ? "%d FAILED\n" : "ALL PASSED\n", fails); return fails;
}
