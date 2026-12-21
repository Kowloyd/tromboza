// Distortion per layer, and the shared effects behind both layers. Pure C++, nothing allocates while playing.
#pragma once
#include "Engine.h"
#include "monolith/core/Oversampling.h"

namespace tromboza
{
struct Smooth                                    // one-pole parameter smoother
{
    double v = 0, k = 1;
    void prepare (double fs, double ms) { k = 1 - std::exp (-1000 / (ms * fs)); }
    double to (double target) { v += (target - v) * k; if (std::abs (target - v) < 1e-7) v = target; return v; }
};

struct OnePole { double z = 0; double low (double x, double k) { z += (x - z) * k; return z; } };
inline double poleK (double hz, double fs) { return 1 - std::exp (-2 * kPi * std::min (hz, 0.45 * fs) / fs); }

// fuzz -> wavefolder (both 4x oversampled) -> bit crusher -> ring modulator -> tone, plus clean low end
class Distortion
{
public:
    struct Settings { bool on = true; double fuzz = 0, fold = 0, crush = 0, ring = 0, ringHz = 60, toneHz = 20000, cleanLow = 0; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto* s : { &fuzz, &fold, &crush, &ring, &clean, &wet }) s->prepare (fs, 12);
        reset();
    }
    void reset() { for (auto& c : ch) c = {}; phase = hold = 0; for (auto* s : { &fuzz, &fold, &crush, &ring, &clean, &wet }) s->v = 0; }

    void process (float* l, float* r, int n, const Settings& s)
    {
        const bool used = s.on && (s.fuzz > 0 || s.fold > 0 || s.crush > 0 || s.ring > 0);
        if (! used && wet.v < 1e-4) { if (wet.v > 0) reset(); return; }
        const double lowK = poleK (150, fs), toneK = poleK (s.toneHz, fs), dcK = poleK (18, fs);
        const double ringInc = s.ringHz / fs;
        for (int i = 0; i < n; ++i)
        {
            const double fz = fuzz.to (s.fuzz), fd = fold.to (s.fold), cr = crush.to (s.crush), rg = ring.to (s.ring), cl = clean.to (s.cleanLow), w = wet.to (used ? 1 : 0);
            if ((i & 7) == 0)                       // the curves change slowly: refresh their constants every 8 samples
            {
                gz = std::pow (60.0, fz); sz = std::pow (gz, -0.4); mz = std::min (1.0, fz * 20);
                gd = std::pow (30.0, fd); sd = std::pow (gd, -0.42); md = std::min (1.0, fd * 20);
                step = 1 + cr * cr * 40 * fs / 48000; q = std::pow (2.0, 12 - 8.5 * cr); mc = std::min (1.0, cr * 20);
            }
            phase += ringInc; phase -= std::floor (phase);
            const double carrier = std::sin (2 * kPi * phase);
            hold += 1; const bool sample = hold >= step; if (sample) hold -= step;
            for (int c = 0; c < 2; ++c)
            {
                auto& k = ch[(size_t) c]; float& io = c ? r[i] : l[i];
                const double dry = io;
                double y = k.os.process ((float) dry, [this] (float xf) noexcept
                {
                    double x = xf;
                    if (mz > 0) { const double a = gz * x; x += mz * ((std::tanh (a + 0.15 * std::min (1.0, std::abs (a) * 8)) * sz) - x); }
                    if (md > 0) x += md * (std::sin (gd * x) * sd - x);
                    return (float) x;
                });
                y -= k.dc.low (y, dcK);
                if (sample) k.held = std::round (y * q) / q;
                y += mc * (k.held - y);
                y += rg * (1.25 * y * carrier - y);
                y = k.tone2.low (k.tone1.low (y, toneK), toneK);
                y += cl * 1.3 * k.low2.low (k.low1.low (dry, lowK), lowK);
                io = (float) (dry + w * (y - dry));
            }
        }
    }
private:
    struct Channel { monolith::Oversampler4x os; OnePole dc, tone1, tone2, low1, low2; double held = 0; };
    std::array<Channel, 2> ch; Smooth fuzz, fold, crush, ring, clean, wet;
    double fs = 48000, phase = 0, hold = 0, gz = 1, sz = 1, mz = 0, gd = 1, sd = 1, md = 0, step = 1, q = 4096, mc = 0;
};

// Grains, tape, stutter, delay, space - in that order.
class SharedEffects
{
public:
    struct Settings
    {
        double grainMix = 0, grainMs = 90, grainSpray = 1.5;
        bool reverse = true; double tapeMix = 0, tapeSec = 0.9, wow = 0;
        bool stutter = false; double stutterMs = 200, rush = 0;
        double delayMix = 0, delayMs = 300, feedback = 0.5;
        double spaceMix = 0, spaceSec = 4;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            tape[c].resize ((int) (fs * 5.2)); wowLine[c].resize ((int) (fs * 0.05)); echo[c].resize ((int) (fs * 2.1));
            loop[c].assign ((size_t) (fs * 0.62), 0.0);
            for (size_t i = 0; i < 4; ++i) diffuser[c][i].resize ((int) (fs * 0.03));
        }
        for (auto& l : line) l.resize ((int) (fs * 0.2));
        for (auto* s : { &grainMix, &tapeMix, &wow, &stutterMix, &delayMix, &spaceMix, &fbk }) s->prepare (fs, 12);
        delayLen.prepare (fs, 180);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            tape[c].clear(); wowLine[c].clear(); echo[c].clear(); for (auto& d : diffuser[c]) d.clear();
            echoLp[c] = echoHp[c] = {}; inHp[c] = inLp[c] = {};
        }
        for (auto& l : line) l.clear();
        damp.fill (0.0); for (auto& g : grains) g.on = false;
        for (auto* s : { &grainMix, &tapeMix, &wow, &stutterMix, &delayMix, &spaceMix, &fbk }) s->v = 0;
        delayLen.v = 0.3 * fs; looping = false; loopLen = 1; loopPos = 0; tapeAge = 0; spawn = 0; wowPh = flutterPh = 0; rnd.s = 0x2468aceu; spaceTail = echoTail = 0;
    }

    void process (float* l, float* r, int n, const Settings& s)
    {
        if (s.stutter && ! looping) startLoop (s);
        looping = s.stutter;

        const double window = std::max (0.08, s.tapeSec) * fs, speed = s.reverse ? -1.0 : 0.5;
        const double grainLen = s.grainMs * 0.001 * fs, spawnInc = 4.0 / grainLen;
        const double hpK = poleK (120, fs), lpK = poleK (2800, fs), sHp = poleK (200, fs), sLp = poleK (5500, fs), dampK = poleK (4200, fs);
        static constexpr double ms[8] = { 61.3, 71.9, 83.1, 89.7, 101.9, 113.3, 127.1, 139.7 };
        static constexpr double dms[4] = { 5.3, 8.9, 14.9, 21.1 };
        std::array<int, 8> len {}; std::array<double, 8> fb {}; double meanFb = 0;
        for (size_t i = 0; i < 8; ++i) { len[i] = (int) (ms[i] * 0.001 * fs); fb[i] = std::pow (10.0, -3.0 * len[i] / (fs * std::max (0.2, s.spaceSec))); meanFb += fb[i] / 8; }
        const double feed = std::sqrt (1 - meanFb * meanFb) * 0.8;

        for (int i = 0; i < n; ++i)
        {
            double x[2] = { l[i], r[i] };
            tape[0].push (x[0]); tape[1].push (x[1]);

            // --- grains: short pieces of the last seconds, some backwards, some an octave up ---
            const double gm = grainMix.to (s.grainMix);
            if (gm > 0)
            {
                spawn += spawnInc;
                if (spawn >= 1) { spawn -= 1; startGrain (grainLen, s.grainSpray * fs); }
                double g[2] = { 0, 0 };
                for (auto& a : grains)
                {
                    if (! a.on) continue;
                    const double w = std::sin (kPi * a.age / a.len), d = a.start + a.age * (1 - a.speed) ;
                    const double win = w * w;
                    g[0] += tape[0].read (d) * win * a.left; g[1] += tape[1].read (d) * win * a.right;
                    if (++a.age >= a.len) a.on = false;
                }
                for (int c = 0; c < 2; ++c) x[c] = x[c] * (1 - 0.8 * gm) + g[c] * gm * 1.1;
            }
            // --- tape: two overlapping heads that run backwards or at half speed ---
            const double tm = tapeMix.to (s.tapeMix);
            tapeAge += 1; if (tapeAge >= window) tapeAge -= window;
            if (tm > 0)
                for (int c = 0; c < 2; ++c)
                {
                    double y = 0;
                    for (int h = 0; h < 2; ++h)
                    {
                        double a = tapeAge + h * window * 0.5; if (a >= window) a -= window;
                        const double w = std::sin (kPi * a / window);
                        y += tape[c].read (2 + a * (1 - speed)) * w * w;
                    }
                    x[c] += tm * (1.15 * y - x[c]);
                }
            // --- wow and flutter ---
            const double wa = wow.to (s.wow);
            wowPh += 0.7 / fs; wowPh -= std::floor (wowPh); flutterPh += 5.3 / fs; flutterPh -= std::floor (flutterPh);
            wowLine[0].push (x[0]); wowLine[1].push (x[1]);
            if (wa > 0)
            {
                const double d = 2 + wa * fs * (0.0075 * (1 + std::sin (2 * kPi * wowPh)) + 0.0006 * (1 + std::sin (2 * kPi * flutterPh)));
                const double in = std::min (1.0, wa * 50);
                for (int c = 0; c < 2; ++c) x[c] += in * (wowLine[c].read (d) - x[c]);
            }
            // --- stutter: a caught piece repeats, faster and faster with RUSH ---
            const double sm = stutterMix.to (s.stutter ? 1 : 0);
            if (sm > 0)
            {
                const double edge = std::min (1.0, std::min (loopPos, loopLen - 1 - loopPos) / (0.002 * fs));
                for (int c = 0; c < 2; ++c) x[c] = x[c] * (1 - 0.85 * sm) + loop[c][(size_t) loopPos] * std::max (0.0, edge) * sm * 1.1;
                if (++loopPos >= loopLen) { loopPos = 0; loopLen = std::max ((int) (0.012 * fs), (int) (loopLen * (1 - 0.3 * s.rush))); }
            }
            // --- echo: ping-pong, darker and dirtier with every repeat ---
            const double dm = delayMix.to (s.delayMix), fk = fbk.to (s.feedback), dl = delayLen.to (clampd (s.delayMs * 0.001, 0.005, 2.0) * fs);
            if (dm > 0) echoTail = (int) (12 * fs);
            if (echoTail > 0)
            {
                --echoTail;
                const double a = echo[0].read (dl), b = echo[1].read (dl), e[2] = { a, b };
                for (int c = 0; c < 2; ++c)
                {
                    double y = echoLp[c].low (x[c] * (dm > 0 ? 1 : 0) + fk * e[1 - c], lpK);
                    y -= echoHp[c].low (y, hpK);
                    echo[c].push (std::tanh (1.4 * y) / 1.4);
                }
                x[0] += a * dm; x[1] += b * dm;
            }
            // --- space: diffusers into an 8-line network ---
            const double pm = spaceMix.to (s.spaceMix);
            if (pm > 0) spaceTail = (int) ((s.spaceSec + 0.5) * fs);
            if (spaceTail > 0)
            {
                --spaceTail;
                double in[2];
                for (int c = 0; c < 2; ++c)
                {
                    double y = pm > 0 ? x[c] : 0; y -= inHp[c].low (y, sHp); y = inLp[c].low (y, sLp);
                    for (size_t d = 0; d < 4; ++d)
                    {
                        const double z = diffuser[c][d].tap ((int) (dms[d] * (c ? 1.07 : 1.0) * 0.001 * fs)), v = y - 0.62 * z;
                        diffuser[c][d].push (v); y = z + 0.62 * v;
                    }
                    in[c] = y * feed;
                }
                std::array<double, 8> v {}; double sum = 0;
                for (size_t k = 0; k < 8; ++k) { damp[k] += (line[k].tap (len[k]) - damp[k]) * dampK; v[k] = damp[k] * fb[k]; sum += v[k]; }
                sum *= 0.25;
                for (size_t k = 0; k < 8; ++k) line[k].push (v[k] - sum + in[k & 1] + 1e-20);
                const double wl = v[0] - v[2] + v[4] - v[6], wr = v[1] - v[3] + v[5] - v[7];
                x[0] = x[0] * (1 - 0.5 * pm) + wl * pm; x[1] = x[1] * (1 - 0.5 * pm) + wr * pm;
            }
            l[i] = (float) x[0]; r[i] = (float) x[1];
        }
    }

private:
    struct Grain { bool on = false; double start = 0, age = 0, len = 1, speed = 1, left = 1, right = 1; };

    double unit() { return rnd.next() * 0.5 + 0.5; }
    void startGrain (double len, double spray)
    {
        for (auto& g : grains)
        {
            if (g.on) continue;
            g.len = std::max (0.005 * fs, len * (0.3 + 1.4 * unit())); g.age = 0; g.on = true;
            g.speed = (unit() < 0.35 ? 2.0 : 1.0) * (unit() < 0.4 ? -1.0 : 1.0);
            const double travel = g.len * std::abs (1 - g.speed), room = 5.0 * fs - travel - 8;
            g.start = 4 + (g.speed > 1 ? travel : 0) + unit() * clampd (spray, 0, room);
            const double pan = (unit() * 0.96 + 0.02) * kPi / 2;
            g.left = std::cos (pan); g.right = std::sin (pan);
            return;
        }
    }
    void startLoop (const Settings& s)
    {
        loopLen = std::min ((int) loop[0].size() - 1, std::max ((int) (0.012 * fs), (int) (s.stutterMs * 0.001 * fs)));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < loopLen; ++i) loop[c][(size_t) i] = tape[c].tap (loopLen - i);
        loopPos = 0;
    }

    double fs = 48000;
    DelayLine tape[2], wowLine[2], echo[2]; std::vector<double> loop[2];
    std::array<DelayLine, 4> diffuser[2]; std::array<DelayLine, 8> line; std::array<double, 8> damp {};
    OnePole echoLp[2], echoHp[2], inHp[2], inLp[2];
    std::array<Grain, 24> grains; Noise rnd;
    Smooth grainMix, tapeMix, wow, stutterMix, delayMix, spaceMix, fbk, delayLen;
    bool looping = false; int loopLen = 1, loopPos = 0, spaceTail = 0, echoTail = 0; double tapeAge = 0, spawn = 0, wowPh = 0, flutterPh = 0;
};
}
