// Tromboza - physical-model trombone engine. Pure C++17, no dependencies.
//
//   breath --> [ lip: mass-spring valve ] --p+--> [ bore: delay line, length = slide ] --> bell --> out
//                      ^                                                                    |
//                      +---------------- p- <--- reflection (low-pass, loss) <--------------+
//
// Nothing here is a sample or an oscillator: the pitch appears when the lips lock onto a
// resonance (partial) of the bore, which is why slides, cracks and dynamics behave like brass.
#pragma once
#include "Params.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tromboza
{
constexpr double kPi = 3.14159265358979323846;
inline double dbToGain (double d) { return std::pow (10.0, d / 20.0); }
inline double clampd (double v, double a, double b) { return v < a ? a : (v > b ? b : v); }

#include "TuningTable.inc"

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    static double w0 (double f, double fs) { return 2 * kPi * std::min (f, fs * 0.45) / fs; }
    void peak (double f, double q, double db, double fs)
    {
        const double w = w0 (f, fs), A = std::pow (10.0, db / 40), al = std::sin (w) / (2 * q), c = std::cos (w);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowpass (double f, double q, double fs)
    {
        const double w = w0 (f, fs), al = std::sin (w) / (2 * q), c = std::cos (w);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double f, double q, double fs)
    {
        const double w = w0 (f, fs), al = std::sin (w) / (2 * q), c = std::cos (w);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void shelf (double f, double db, bool high, double fs)
    {
        const double w = w0 (f, fs), A = std::pow (10.0, db / 40), s = high ? -1 : 1, c = std::cos (w);
        const double t = 2 * std::sqrt (A) * std::sin (w) / 2 * std::sqrt (2.0);
        set (A * ((A + 1) - s * (A - 1) * c + t), s * 2 * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - t),
             (A + 1) + s * (A - 1) * c + t, s * -2 * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - t);
    }
};

struct Noise
{
    uint32_t s = 0x1234567u;
    double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) (int32_t) s / 2147483648.0; }
};

struct DelayLine
{
    std::vector<double> d; int mask = 0, w = 0;
    void resize (int minLen) { int n = 16; while (n < minLen + 8) n <<= 1; d.assign ((size_t) n, 0.0); mask = n - 1; w = 0; }
    void clear() { std::fill (d.begin(), d.end(), 0.0); }
    void push (double x) { d[(size_t) w] = x; w = (w + 1) & mask; }
    double tap (int n) const { return d[(size_t) ((w - n) & mask)]; }   // n = 1 is the newest sample
    double read (double len) const                                     // cubic Hermite, len >= 2
    {
        const int i = (int) len; const double f = len - i;
        const double a = tap (i - 1), b = tap (i), c = tap (i + 1), e = tap (i + 2);
        const double c1 = 0.5 * (c - a), c2 = a - 2.5 * b + 2 * c - 0.5 * e, c3 = 0.5 * (e - a) + 1.5 * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
};

// Stereo room: early reflections + 8-line feedback delay network with per-material damping.
class Room
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : line) l.resize ((int) (fs * 0.2));
        early.resize ((int) (fs * 0.15));
        reset();
    }
    void reset() { for (auto& l : line) l.clear(); early.clear(); lp.fill (0.0); }
    void set (int material, double size)
    {
        static constexpr double t60[] = { 0.35, 1.1, 1.8, 3.4 }, damp[] = { 3200, 4800, 7500, 6000 };
        const double sc = 0.35 + 1.25 * size, rt = t60[material] * (0.45 + 1.1 * size);
        coef = std::exp (-2 * kPi * damp[material] / fs);
        for (size_t i = 0; i < 8; ++i)
        {
            static constexpr double ms[] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
            len[i] = (int) (ms[i] * sc * fs * 0.001);
            fb[i] = std::pow (10.0, -3.0 * len[i] / (fs * rt));
            static constexpr double em[] = { 5.1, 7.9, 11.3, 17.9, 23.1, 31.7, 41.9, 55.3 };
            elen[i] = std::max (1, (int) (em[i] * sc * fs * 0.001));
        }
    }
    void process (double in, double& l, double& r)
    {
        early.push (in);
        double el = 0, er = 0;
        for (size_t i = 0; i < 8; ++i) ((i & 1) ? er : el) += early.tap (elen[i]) * (0.7 - 0.065 * (double) i);
        std::array<double, 8> v {};
        double sum = 0;
        for (size_t i = 0; i < 8; ++i)
        {
            lp[i] = line[i].tap (std::max (1, len[i])) * (1 - coef) + lp[i] * coef;
            v[i] = lp[i] * fb[i];
            sum += v[i];
        }
        sum *= 0.25;                                   // Householder feedback matrix
        for (size_t i = 0; i < 8; ++i) line[i].push (v[i] - sum + in * 0.35 + 1e-20);
        l = 0.55 * el + 0.6 * (v[0] - v[2] + v[4] - v[6]);
        r = 0.55 * er + 0.6 * (v[1] - v[3] + v[5] - v[7]);
    }
private:
    double fs = 44100, coef = 0;
    std::array<DelayLine, 8> line; DelayLine early;
    std::array<double, 8> lp {}, fb {}; std::array<int, 8> len {}, elen {};
};

struct InstrumentSpec
{
    double fundamental;  // MIDI pitch of partial 1, slide closed
    double maxSlide;     // semitones reachable, trigger valves included
    double reflectHz;    // bell reflection cutoff
    double formantHz, formantDb, topHz;
    double gainDb;
    int low, high;       // playable MIDI range
};

inline constexpr InstrumentSpec specs[5] =
{
    { 39, 6.5,  3300, 760, 4.0, 11000, 0, 45, 84 },  // Alto, Eb
    { 34, 6.5,  2700, 560, 4.5, 9500,  0, 28, 79 },  // Tenor, Bb
    { 34, 11.5, 2450, 510, 4.5, 8800,  0, 24, 77 },  // Tenor-bass, Bb/F
    { 34, 12.5, 2150, 420, 5.0, 7800,  0, 22, 74 },  // Bass, Bb/F/Gb
    { 29, 12.5, 1750, 330, 5.0, 6500,  0, 17, 67 },  // Contrabass, F
};

struct Calibration;

class Engine
{
    friend struct Calibration;
public:
    Engine() { for (int i = 0; i < numParams; ++i) p[(size_t) i] = paramInfo[i].def; prepare (44100); }

    // ---- what a UI may read from another thread ----
    std::atomic<float> uiSlide { 0 }, uiLevel { 0 }, uiCents { 0 }, uiPressure { 0 };
    std::atomic<int> uiPartial { 0 }, uiNote { -1 };

    void setParam (int i, float v) { p[(size_t) i] = v; }
    float getParam (int i) const { return p[(size_t) i]; }

    void prepare (double sampleRate, bool withRoom = true)
    {
        hostFs = sampleRate;
        os = sampleRate < 60000 ? 2 : 1;
        fs = sampleRate * os;
        bore.resize ((int) (fs / 10.0));
        steep.resize ((int) (fs * 0.009));
        room.prepare (withRoom ? hostFs : 100.0);
        // half-band FIR for the 2x decimator
        double sum = 0;
        for (int i = 0; i < kTaps; ++i)
        {
            const double t = i - (kTaps - 1) / 2.0, x = kPi * t * 0.46;
            const double win = 0.42 - 0.5 * std::cos (2 * kPi * (i + 0.5) / kTaps) + 0.08 * std::cos (4 * kPi * (i + 0.5) / kTaps);
            fir[(size_t) i] = (std::abs (t) < 1e-9 ? 1.0 : std::sin (x) / x) * win;
            sum += fir[(size_t) i];
        }
        for (auto& c : fir) c /= sum;
        reset();
    }

    void reset()
    {
        bore.clear(); steep.clear(); room.reset(); hist.fill (0.0);
        for (auto* b : { &formant, &top, &muteA, &muteB, &muteC, &lowShelf, &highShelf, &outHp }) b->reset();
        softLp = bellLp = lipX = lipV = reflLp = hpX = hpY = breathEnv = 0; pressure = 0; noiseLp = 0; trim = 0; dynSm = 0;
        held.clear(); held.reserve (128); sustained.clear(); sustained.reserve (128); sustain = false; note = -1; gate = false;
        bend = 0; slidePos = slideFrom = slideTo = 0; slideT = 1; partial = 2; partialNote = partNoteOf (2);
        ctl = 0; xfade = 1; lenCur = lenOld = 200; lenStep = lipW = 0; seen = false; idle = true; ccSeen = false;
        roomKey = -1; firPos = 0; level = 0; growlPh = flutPh = vibPh = 0; vibRamp = 0; kick = settle = settleTo = 0; drift = drift2 = 0;
        noise.s = seatSeed;
        uiNote = -1;
    }

    // ---- MIDI-level control ----
    void breathControllerUsed() { ccSeen = true; }

    void noteOn (int n, float vel)
    {
        if (vel <= 0) { noteOff (n); return; }
        const bool legato = gate && ! held.empty();
        erase (sustained, n); erase (held, n);
        held.push_back (n);
        startNote (n, vel, legato);
    }
    void noteOff (int n)
    {
        erase (held, n);
        if (sustain) { if (n == note) { sustained.push_back (n); } return; }
        if (n != note) return;
        if (! held.empty()) startNote (held.back(), velocity, true);
        else gate = false;
    }
    void setSustain (bool on)
    {
        if (sustain && ! on)
        {
            sustain = false; sustained.clear();
            if (std::find (held.begin(), held.end(), note) == held.end())
            { if (! held.empty()) startNote (held.back(), velocity, true); else gate = false; }
        }
        sustain = on;
    }
    void pitchBend (float v) { bend = v; }     // -1..1
    void allNotesOff() { held.clear(); sustained.clear(); sustain = false; gate = false; }

    // ---- audio ----
    void process (float* L, float* R, int num)
    {
        updateFilters();
        const double mix = p[pRoomMix] * 0.01, gain = dbToGain (p[pGain]) * 0.9;
        for (int i = 0; i < num; ++i)
        {
            const double mono = nextSample();
            double rl, rr; room.process (mono, rl, rr);
            const double dry = mono * (1 - 0.45 * mix);
            L[i] = (float) limit ((dry + rl * mix) * gain);
            R[i] = (float) limit ((dry + rr * mix) * gain);
        }
        publish();
    }
    // The horn alone: no room, no output gain. The rig adds those after its effects.
    void processDry (float* out, int num)
    {
        if (idle && ! gate && level < 1e-7) { std::fill (out, out + num, 0.0f); publish(); return; }
        updateFilters();
        for (int i = 0; i < num; ++i) out[i] = (float) nextSample();
        publish();
    }
    // One of several players: its own random stream and a small fixed or moving pitch offset.
    void setSeat (uint32_t seed) { seatSeed = seed; noise.s = seed; }
    void setOffset (double semitones) { offset = semitones; }
    bool isSilent() const { return idle && ! gate; }

    const InstrumentSpec& spec() const { return specs[(size_t) clampd (p[pInstrument] + 0.5, 0, 4)]; }
    double currentTargetHz() const { return targetHz; }
    double dynamics() const { return dynSm; }              // 0..1, smoothed breath
    double pitchBendNow() const { return bend; }
    int currentNote() const { return note; }
    // MIDI note -> pitch in the chosen temperament
    double tempered (int n) const
    {
        static constexpr double t[4][12] = {
            { 0,0,0,0,0,0,0,0,0,0,0,0 },
            { 0, 11.7, 3.9, 15.6, -13.7, -2.0, -9.8, 2.0, 13.7, -15.6, 17.6, -11.7 },
            { 0, 13.7, 3.9, -5.9, 7.8, -2.0, 11.7, 2.0, 15.6, 5.9, -3.9, 9.8 },
            { 0, -24.0, -6.8, 10.3, -13.7, 3.4, -20.5, -3.4, -27.4, -10.3, 6.8, -17.1 } };
        const int root = (int) (p[pTemperRoot] + 0.5f), pc = ((n - root) % 12 + 12) % 12;
        return n + t[(size_t) (p[pTemperament] + 0.5f)][(size_t) pc] * 0.01;
    }
    bool bypassTable = false;          // used only by the calibration tool

private:
    double nextSample()
    {
        double mono = 0;
        if (! idle || gate)
        {
            idle = false;
            for (int k = 0; k < os; ++k) { hist[(size_t) firPos] = tick(); firPos = (firPos + 1) % kTaps; }
            if (os == 2) { for (int k = 0, j = firPos; k < kTaps; ++k) { mono += hist[(size_t) j] * fir[(size_t) k]; if (++j == kTaps) j = 0; } }
            else mono = hist[(size_t) ((firPos + kTaps - 1) % kTaps)];
        }
        mono = tone (mono);
        level += (std::abs (mono) - level) * (std::abs (mono) > level ? 0.01 : 0.0003);
        if (! gate && breathEnv < 1e-4 && level < 1e-5 && ! idle) { idle = true; bore.clear(); lipX = lipV = 0; hist.fill (0.0); }
        return mono;
    }
    void publish()
    {
        uiSlide = (float) (slidePos + bendNow); uiLevel = (float) level; uiPressure = (float) pressure;
        uiPartial = partial; uiNote = gate ? note : -1; uiCents = (float) lastErr;
    }

    static constexpr int kTaps = 47, kCtl = 16;
    double partNoteOf (int n) const { return spec().fundamental + 12.0 * std::log2 ((double) n); }
    static void erase (std::vector<int>& v, int n) { v.erase (std::remove (v.begin(), v.end(), n), v.end()); }
    // High partials sit so close together that lips skip between them. The line is shortened
    // to hold at most 3 periods of the note: same pitch, a secure lock.
    static int folded (int n) { while (n > 3) n = (n + 1) / 2; return n; }
    static double limit (double x) { const double a = std::abs (x); if (a < 0.8) return x; const double o = 0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2); return x < 0 ? -o : o; }

    // Pick partial + slide position the way a player would.
    void choosePosition (double m, bool legato, int& bestN, double& bestPos) const
    {
        const auto& s = spec();
        const int policy = p[pMode] > 0.5f ? 1 : (int) (p[pSlidePolicy] + 0.5f);
        double best = 1e9; bestN = 1; bestPos = 0;
        for (int n = 1; n <= 24; ++n)
        {
            const double pos = partNoteOf (n) - m;
            double cost;
            if (pos < -0.15) cost = 1000 - 10 * pos;
            else if (pos > s.maxSlide) cost = 500 + 10 * pos;
            else
            {
                const double move = std::abs (pos - slideTo);
                cost = policy == 1 || note < 0 ? pos : 0.35 * pos + move;
                if (pos > 6.5) cost += 1.5;                               // needs the trigger
                if (n == 1) cost += 9;                                    // pedal notes only when needed
                if (n == 7 || n == 11 || n == 13 || n == 14) cost += 2.5;
                if (policy == 2 && legato && n == partial) cost -= 100;   // keep the lip, move the slide
            }
            if (cost < best) { best = cost; bestN = n; bestPos = pos; }
        }
    }

    void startNote (int n, float vel, bool legato)
    {
        const double m = clampd (tempered (n + (int) std::lround (p[pTranspose])), 12, 96);
        int np; double pos;
        choosePosition (m, legato, np, pos);
        const bool sameTone = np == partial;
        const double dist = std::abs (pos - slidePos);
        const bool jump = ! legato || p[pMode] > 0.5f;

        // the old bore length fades out while the new one takes over
        if (! sameTone || jump) { lenOld = lenCur; xfade = 0; xfadeStep = 1.0 / (fs * (legato ? 0.020 : 0.004)); }
        partial = np; partialNote = partNoteOf (np);
        slideFrom = jump ? pos : slidePos; slideTo = pos; slideT = 0;
        if (jump) slidePos = pos;
        const double ms = p[pSlideTime] * (0.45 + 0.55 * std::min (1.0, dist / 6)) * (1.5 - 0.9 * vel);
        slideInc = jump ? 1.0 : 1000.0 / (std::max (8.0, ms) * fs);
        dip = legato && (dist > 0.2 || ! sameTone) && ! (p[pSlidePolicy] > 1.5f && sameTone) ? p[pLegatoTongue] * 0.01 : 0;
        dipT = 0; dipInc = std::max (std::min (slideInc, 1.0 / (0.04 * fs)), 1.0 / (0.35 * fs));
        note = n; velocity = vel; gate = true;
        forceControl = true;
        sinceOn = 0;
        if (! legato) { trim = 0; vibRamp = 0; if (breathEnv < 0.05) seen = false; noteScoop = noise.next(); }
        kick = legato ? 0.6 : 0.4 + 0.6 * p[pAttack] * 0.01;
        const double deep = clampd ((57 - m) / 18, 0, 1);      // low notes need more time to let go of the old one
        settleTo = legato ? 0.5 + 0.35 * deep : 0.25;
        settleDip = legato ? 0.3 + 0.4 * deep : 1.0;            // slurs stay connected, tongued notes speak separately
        kickPh = legato && lipW > 0 ? std::atan2 (lipV / lipW, xMean - lipX) : 0;   // join the buzz already in progress
    }

    double phaseOfLoop (double w) const       // phase of the reflection low-pass + DC blocker
    {
        const double lpPh = -std::atan2 (reflA * std::sin (w), 1 - reflA * std::cos (w));
        const double nPh = std::atan2 (std::sin (w), 1 - std::cos (w));
        const double dPh = std::atan2 (hpR * std::sin (w), 1 - hpR * std::cos (w));
        return lpPh + nPh - dPh;
    }

    static double tableOffset (int n, double x, double pr)
    {
        const double fx = clampd (std::log2 (x / kTabX0) * kTabPerOct, 0, kTabX - 1.001), fy = clampd (std::log2 (pr / kTabP0), 0, kTabP - 1.001);
        const int i = (int) fx, j = (int) fy; const double u = fx - i, v = fy - j;
        const auto& t = kTab[n - 1];
        return (t[i][j] * (1 - u) + t[i + 1][j] * u) * (1 - v) + (t[i][j + 1] * (1 - u) + t[i + 1][j + 1] * u) * v;
    }

    // Slow things: slide, vibrato, bore length, lip tuning. Runs every kCtl samples.
    void control()
    {
        const double dt = kCtl / fs;
        const auto& s = spec();

        if (slideT < 1)
        {
            const double prev = slidePos;
            slideT = std::min (1.0, slideT + slideInc * kCtl);
            const double t = slideT, e = t * t * t * (10 - 15 * t + 6 * t * t);     // minimum-jerk arm movement
            slidePos = slideFrom + (slideTo - slideFrom) * e;
            slideVel = std::abs (slidePos - prev) / dt;
        }
        else slideVel = 0;

        const double hum = p[pHumanize] * 0.01;
        drift  += (noise.next() * 14 - drift)  * dt * 6;
        drift2 += (noise.next() * 14 - drift2) * dt * 4;
        vibRamp = std::min (1.0, vibRamp + dt * 5);
        vibPh += p[pVibRate] * (1 + 0.6 * hum * drift) * dt; vibPh -= std::floor (vibPh);
        const double vibSin = std::sin (2 * kPi * vibPh), vd = p[pVibDepth] * 0.01 * vibRamp;
        const double vibSemi = vibSin * vd * (p[pVibType] > 0.5f ? 0.55 : 0.32);
        vibAmp = p[pVibType] > 0.5f ? 0 : 0.16 * vd * vibSin;

        bendNow = -bend * p[pBendRange];
        const double scoop = -0.22 * hum * noteScoop * std::exp (-sinceOn * 18);
        sinceOn += dt;
        const double semis = partialNote - (slidePos + bendNow) + vibSemi + hum * drift2 * 0.25 + scoop + offset;
        targetHz = clampd (p[pTune] * std::pow (2.0, (semis - 69) / 12), 14, 2200);

        // reflection
        reflHz = s.reflectHz * std::pow (2.0, (p[pBellTone] * 0.01 - 0.5) * 0.9);
        reflA = std::exp (-2 * kPi * reflHz / fs);
        hpR = std::exp (-2 * kPi * 8 / fs);
        loss = 0.985 - 0.09 * p[pBoreLoss] * 0.01;

        dynP = kPmin * std::pow (kPmax / kPmin, dynSm);             // exponential loudness law

        steepK = fs * std::min (0.0035, p[pBrass] * 0.01 * kSteep * std::pow (233.0 / targetHz, 0.8));

        softA = 1 - std::exp (-2 * kPi * std::min (0.4 * fs, (500 + 2.5 * targetHz) * std::pow (2.0, 4.5 * dynSm)) / fs);

        // lips and bore are set flat of the target by the measured amount, plus the tuner's trim
        const int fn = folded (partial);
        const double off = bypassTable ? 0 : tableOffset (fn, targetHz / reflHz, std::max (0.05, dynSm));
        const double play = targetHz * std::pow (2.0, (trim - off) / 1200);
        const double w = 2 * kPi * play / fs;
        const double len = clampd (fn * fs / play + phaseOfLoop (w) / w, 4, (double) bore.d.size() - 8);
        if (forceControl) { lenCur = len; lenStep = 0; }
        else lenStep = (len - lenCur) / kCtl;
        const double tension = 0.84 + 0.045 * p[pLipTension] * 0.01;
        const double lw = 2 * kPi * play * tension / fs;
        lipWT = lw;
        if (lipW <= 0 || ! seen) lipW = lw;
        lipQinv = 1.0 / (9.0 - 6.5 * p[pLipDamping] * 0.01);
        kickInc = 2 * kPi * targetHz / fs;
        forceControl = false;
    }

    double tick()
    {
        if (ctl <= 0 || forceControl) { control(); ctl = kCtl; }
        --ctl;

        // --- breath ---
        const bool fromVel = p[pDynSource] > 1.5f || (p[pDynSource] < 0.5f && ! ccSeen);
        const double ex = fromVel ? (0.12 + 0.88 * velocity) * (0.35 + p[pExpression] * 0.01) : p[pExpression] * 0.01;
        const double exprT = clampd (ex, 0, 1);
        const double atk = fs * (0.022 - 0.018 * p[pAttack] * 0.01), rel = fs * p[pRelease] * 0.001 * 0.35;
        breathEnv += ((gate ? 1.0 : 0.0) - breathEnv) / (gate ? atk : rel);
        dynSm += (exprT - dynSm) / (fs * 0.012);
        double pm = dynP * breathEnv * (1 + vibAmp);
        pm *= clampd (dynSm * 25, 0, 1);
        if (dip > 0 && dipT < 1) { dipT += dipInc; pm *= 1 - 0.8 * dip * std::sin (kPi * std::min (1.0, dipT)); }
        if (p[pFlutter] > 0)
        {
            flutPh += (24 + 3 * drift) / fs; flutPh -= std::floor (flutPh);
            const double tri = flutPh < 0.6 ? flutPh / 0.6 : (1 - flutPh) / 0.4;
            pm *= 1 - 0.85 * p[pFlutter] * 0.01 * (1 - tri);
        }
        if (p[pGrowl] > 0)
        {
            growlPh += targetHz * 0.3363 * (1 + 0.1 * drift) / fs; growlPh -= std::floor (growlPh);
            pm *= 1 + 0.75 * p[pGrowl] * 0.01 * std::sin (2 * kPi * growlPh);
        }
        const double wn = noise.next();
        noiseLp += (wn - noiseLp) * 0.25;
        pm *= 1 + 0.10 * p[pHumanize] * 0.01 * drift;
        pressure = pm;

        // --- wave coming back from the bell ---
        lenCur += lenStep;
        double y = bore.read (lenCur);
        if (xfade < 1) { xfade = std::min (1.0, xfade + xfadeStep); y = y * xfade + bore.read (lenOld) * (1 - xfade); }
        reflLp = (1 - reflA) * y + reflA * reflLp;
        hpY = reflLp - hpX + hpR * hpY; hpX = reflLp;
        // While a new note settles the lips lose the old one: its wave is damped, the tone dips for a moment.
        settleTo *= kickDecay();
        settle += (settleTo - settle) / (0.003 * fs);
        const double pin = loss * hpY * (1 - 0.8 * settle);

        // --- lips: Bernoulli flow through a moving slit, solved without a one-sample delay ---
        const double A = std::max (0.0, lipX), h = pm - 2 * pin;
        const double q = 0.5 * (std::sqrt (A * A + 4 * std::abs (h)) - A);
        const double U = A * (h > 0 ? q : -q);
        const double flow = U * (1 + p[pBreath] * 0.0015 * noiseLp);
        const double pp = pin + flow;
        const double dp = pm - pin - pp;

        lipW += (lipWT - lipW) * (1.0 / (0.006 * fs));
        double force = dp;
        if (kick > 1e-4)                         // the "tongue": lips are already buzzing the note
        {
            kickPh += kickInc; force += kick * pm * 1.3 * std::sin (kickPh);
            kick *= kickDecay();
        }
        const double x0 = 0.05 + 0.06 * pm;
        lipV += lipW * (-lipQinv * (1 + 8 * settle) * lipV + lipW * (x0 - lipX + 1.0 * force));
        const double prevX = lipX;
        lipX += lipV;
        if (lipX < -0.02) { lipX = -0.02; if (lipV < 0) lipV = 0; }     // lips collide
        if (lipX > 4) { lipX = 4; lipV = 0; }

        bore.push (pp + 1e-20);
        track (prevX);

        // --- bell: what is not reflected is radiated; loud waves steepen on the way out ---
        const double sn = p[pSlideNoise] * 0.01 * std::min (1.0, slideVel / 40) * 0.012 * noiseLp;
        steep.push (pp);
        const double sw = steep.read (clampd (0.0032 * fs - steepK * pp, 2, 0.0065 * fs));
        bellLp = (1 - reflA) * sw + reflA * bellLp;
        const double air = p[pBreath] * 0.01 * 0.03 * wn * std::min (1.0, std::abs (U) * 3 + pm * 0.1) * std::sqrt (std::max (0.0, pm));
        softLp += softA * ((sw - 0.86 * bellLp) * outNorm() - softLp);          // soft playing is dark playing
        return softLp * (1 - settleDip * settle) + air + sn;
    }

    double kickDecay() const { return 1.0 - 1.0 / (fs * 0.035); }
    double outNorm() const { return 3.6; }

    // Measures the lip period and trims the bore the way a player's ear does.
    void track (double prevX)
    {
        xMean += (lipX - xMean) * (0.15 * targetHz / fs);
        ++sinceCross;
        if (prevX < xMean - 1e-9 || lipX < xMean - 1e-9) below = below || lipX < xMean - 0.02 * std::abs (xMean);
        if (below && prevX < xMean && lipX >= xMean)
        {
            below = false;
            const double frac = (lipX - xMean) / std::max (1e-12, lipX - prevX);
            const double period = sinceCross + (prevFrac - frac);
            prevFrac = frac; sinceCross = 0;
            if (seen && breathEnv > 0.3 && gate)
            {
                const double err = 1200 * std::log2 (fs / (std::max (2.0, period) * targetHz));
                if (std::abs (err) < 700)
                {
                    lastErr += (err - lastErr) * 0.2;
                    const double rate = std::min (0.35, 16.0 / targetHz) * p[pTuneAssist] * 0.01;
                    if (kick < 0.08 && slideT >= 1) trim = clampd (trim - rate * clampd (err, -60, 60), -160, 160);
                    if (std::abs (lastErr) > 110 && kick < 0.01 && slideT >= 1 && p[pTuneAssist] > 1) { kick = 0.5; }  // wrong partial: re-buzz
                }
            }
            seen = true;
        }
        if (sinceCross > (int) fs) sinceCross = (int) fs;
    }

    // Body, mute, EQ. Runs at the host rate.
    void updateFilters()
    {
        const auto& s = spec();
        formant.peak (s.formantHz, 0.9, s.formantDb, hostFs);
        top.lowpass (s.topHz * std::pow (2.0, (p[pBellTone] * 0.01 - 0.5)), 0.65, hostFs);
        outHp.highpass (22, 0.7, hostFs);
        const double wah = p[pWah] * 0.01, sc = s.formantHz / 560;
        mute = (int) (p[pMute] + 0.5f);
        switch (mute)
        {
            case 1: muteA.highpass (720 * sc, 0.8, hostFs); muteB.peak (1750 * sc, 1.6, 8, hostFs); muteC.peak (3100 * sc, 2, 5, hostFs); muteGain = 0.75; break;
            case 2: muteA.highpass (260 * sc, 0.6, hostFs); muteB.peak (900 * sc, 1.3, 7, hostFs); muteC.lowpass (1900 * sc, 0.8, hostFs); muteGain = 0.7; break;
            case 3: muteA.highpass (900 * sc, 0.8, hostFs); muteB.peak (700 * sc * std::pow (3.6, wah), 3.5, 17, hostFs); muteC.peak (4300, 1.5, 6, hostFs); muteGain = 0.55 * (0.55 + 0.75 * wah); break;
            case 4: muteA.peak (330 * sc * std::pow (4.0, wah), 2.2, 11 * (1 - 0.6 * wah), hostFs); muteB.lowpass (650 * std::pow (12.0, wah), 0.9, hostFs); muteC.highpass (120, 0.6, hostFs); muteGain = 0.5 + 0.5 * wah; break;
            case 5: muteA.shelf (1100 * sc, -13, true, hostFs); muteB.lowpass (3000 * sc, 0.6, hostFs); muteC.peak (350 * sc, 0.8, 2, hostFs); muteGain = 0.9; break;
            default: muteGain = 1; break;
        }
        lowShelf.shelf (180, p[pLow], false, hostFs);
        highShelf.shelf (3500, p[pHigh], true, hostFs);
        const int key = (int) (p[pRoomType] + 0.5f) * 1000 + (int) (p[pRoomSize] * 5);
        if (key != roomKey) { roomKey = key; room.set ((int) (p[pRoomType] + 0.5f), p[pRoomSize] * 0.01); }
    }
    double tone (double x)
    {
        x = outHp.process (top.process (formant.process (x)));
        if (mute > 0) x = muteC.process (muteB.process (muteA.process (x))) * muteGain;
        return highShelf.process (lowShelf.process (x));
    }

    static constexpr double kPmin = 0.12, kPmax = 1.5;
    static constexpr double kSteep = 0.0028;     // seconds of travel-time change per unit of pressure

    std::array<float, numParams> p {};
    double hostFs = 44100, fs = 88200; int os = 2;
    DelayLine bore, steep; Room room;
    std::array<double, kTaps> fir {}, hist {}; int firPos = 0;
    Biquad formant, top, muteA, muteB, muteC, lowShelf, highShelf, outHp;
    int mute = 0, roomKey = -1; double muteGain = 1;
    Noise noise; uint32_t seatSeed = 0x1234567u; double offset = 0;

    std::vector<int> held, sustained; bool sustain = false, gate = false, ccSeen = false, idle = true;
    int note = -1; float velocity = 0.8f; double bend = 0, bendNow = 0;

    int partial = 2; double partialNote = 46, slidePos = 0, slideFrom = 0, slideTo = 0, slideT = 1, slideInc = 1, slideVel = 0;
    double dip = 0, dipT = 1, dipInc = 0, sinceOn = 0, noteScoop = 0;
    double vibPh = 0, vibRamp = 0, vibAmp = 0, flutPh = 0, growlPh = 0, drift = 0, drift2 = 0;

    int ctl = 0; bool forceControl = false;
    double targetHz = 116, reflHz = 2700, reflA = 0, hpR = 0.999, loss = 0.95;
    double lenCur = 200, lenOld = 200, lenStep = 0, xfade = 1, xfadeStep = 0;
    double lipX = 0, lipV = 0, lipW = 0, lipWT = 0, lipQinv = 0.2;
    double steepK = 0, softLp = 0, softA = 1;
    double settleDip = 1, settle = 0, settleTo = 0;
    double kick = 0, kickPh = 0, kickInc = 0;
    double breathEnv = 0, dynSm = 0, dynP = 0, pressure = 0, noiseLp = 0;
    double reflLp = 0, hpX = 0, hpY = 0, bellLp = 0, level = 0;
    double xMean = 0, prevFrac = 0, trim = 0, lastErr = 0; int sinceCross = 0; bool below = false, seen = false;
};
}
