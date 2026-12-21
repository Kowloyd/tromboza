// Automated checks of the sound engine: tuning, onset, dynamics, legato, stability, speed.
#include "../Source/Engine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
using namespace tromboza;
using Buf = std::vector<float>;

static Buf render (Engine& e, double fs, double sec)
{
    Buf l ((size_t) (fs * sec)), r (l.size());
    for (size_t i = 0; i < l.size(); i += 64) e.process (&l[i], &r[i], (int) std::min<size_t> (64, l.size() - i));
    return l;
}
static double rms (const Buf& b, size_t a, size_t z) { double s = 0; for (size_t i = a; i < z; ++i) s += b[i] * b[i]; return std::sqrt (s / (double) (z - a)); }

// Normalised autocorrelation around the expected period: cents of error, 9999 if the note is not there.
static double cents (const Buf& b, size_t at, double fs, double hz)
{
    const double T = fs / hz; const int lo = (int) (T * 0.89), hi = (int) (T * 1.12) + 1, N = (int) std::max (4 * T, 0.12 * fs);
    std::vector<double> c;
    for (int k = lo - 1; k <= hi + 1; ++k)
    {
        double s = 0, e0 = 1e-12, e1 = 1e-12;
        for (int i = 0; i < N; ++i) { const double x = b[at + (size_t) i], y = b[at + (size_t) (i + k)]; s += x * y; e0 += x * x; e1 += y * y; }
        c.push_back (s / std::sqrt (e0 * e1));
    }
    size_t m = 1; for (size_t i = 1; i + 1 < c.size(); ++i) if (c[i] > c[m]) m = i;
    if (c[m] < 0.8) return 9999;
    const double d = 0.5 * (c[m - 1] - c[m + 1]) / (c[m - 1] - 2 * c[m] + c[m + 1]);
    return 1200 * std::log2 (T / (lo - 1 + (double) m + d));
}
static double hzOf (int n) { return 440 * std::pow (2.0, (n - 69) / 12.0); }
static double centroid (const Buf& b, size_t at, double fs, double hz)
{
    double a = 0, w = 0; const int N = (int) (fs * 0.2);
    for (int h = 1; h * hz < 14000 && h < 80; ++h)
    {
        double re = 0, im = 0;
        for (int i = 0; i < N; ++i) { const double ww = 0.5 - 0.5 * std::cos (2 * kPi * i / N), ph = 2 * kPi * h * hz * i / fs; re += ww * b[at + (size_t) i] * std::cos (ph); im += ww * b[at + (size_t) i] * std::sin (ph); }
        const double m = std::sqrt (re * re + im * im); a += m; w += m * h * hz;
    }
    return w / a;
}

int main (int argc, char**)
{
    const bool verbose = argc > 1; int fails = 0;
    auto check = [&] (bool ok, const char* what) { printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); fails += ! ok; };
    char msg[256];
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        int total = 0, off = 0, slow = 0; double sumOn = 0, worst = 0;
        for (int ins = 0; ins < 5; ++ins)
            for (int n = specs[ins].low; n <= specs[ins].high; ++n)
                for (float ex : { 15.f, 50.f, 95.f })
                {
                    Engine e; e.setParam (pInstrument, (float) ins); e.setParam (pDynSource, 1); e.setParam (pExpression, ex); e.setParam (pRoomMix, 0); e.setParam (pHumanize, 0); e.setParam (pBreath, 0);
                    e.prepare (fs); e.noteOn (n, 0.8f);
                    const Buf b = render (e, fs, 1.0);
                    const double c = cents (b, (size_t) (fs * 0.5), fs, hzOf (n)), full = rms (b, (size_t) (fs * 0.6), (size_t) (fs * 0.9));
                    double on = 999; const size_t win = (size_t) (fs / hzOf (n)) + 1;
                    for (size_t i = 0; i + win < b.size(); i += win / 4 + 1) if (rms (b, i, i + win) > 0.5 * full) { on = 1000.0 * (double) (i + win) / fs; break; }
                    ++total; sumOn += on; if (on > (n < 28 ? 150 : 90)) ++slow;
                    if (std::abs (c) > (n < 28 ? 20 : 12)) { ++off; if (verbose) printf ("   %s note %d expr %.0f: %.1f cents, rms %.3f onset %.0f\n", ins == 0 ? "alto" : ins == 1 ? "tenor" : ins == 2 ? "tbass" : ins == 3 ? "bass" : "cbass", n, ex, c, full, on); }
                    else worst = std::max (worst, std::abs (c));
                }
        snprintf (msg, sizeof msg, "%.0f Hz: %d of %d notes in tune (12 cents, 20 below E1; worst accepted %.1f), mean onset %.0f ms, %d slow onsets", fs, total - off, total, worst, sumOn / total, slow);
        check (off == 0 && slow < total / 50, msg);
    }
    {
        double prevL = 0, prevC = 0; bool ok = true; printf ("      Tenor Bb3 dynamics:");
        for (float ex : { 5.f, 25.f, 50.f, 75.f, 100.f })
        {
            Engine e; e.setParam (pDynSource, 1); e.setParam (pExpression, ex); e.setParam (pRoomMix, 0); e.setParam (pBreath, 0); e.prepare (48000); e.noteOn (58, 0.8f);
            const Buf b = render (e, 48000, 1); const double l = 20 * std::log10 (rms (b, 24000, 40000)), c = centroid (b, 24000, 48000, hzOf (58));
            printf ("  %.0f%%: %.1f dB, centroid %.0f Hz;", ex, l, c); ok = ok && (prevC == 0 || (l > prevL && c > prevC)); prevL = l; prevC = c;
        }
        puts (""); check (ok, "louder is also brighter");
    }
    {
        bool ok = true; double worst = 0;
        for (int mode : { 0, 1 }) for (int iv = -12; iv <= 12; ++iv)
        {
            Engine e; e.setParam (pMode, (float) mode); e.setParam (pHumanize, 0); e.setParam (pRoomMix, 0); e.prepare (48000);
            e.noteOn (55, 0.7f); render (e, 48000, 0.5); e.noteOn (55 + iv, 0.7f); if (iv) e.noteOff (55);
            const Buf b = render (e, 48000, 0.9); const double c = cents (b, 20000, 48000, hzOf (55 + iv)); worst = std::max (worst, std::abs (c)); ok = ok && std::abs (c) < 12;
            if (verbose && std::abs (c) > 12) printf ("   legato mode %d interval %d: %.1f\n", mode, iv, c);
        }
        snprintf (msg, sizeof msg, "legato +-12 semitones lands in tune, slide and valves (worst %.1f cents)", worst); check (ok, msg);
    }
    {
        int bad = 0, total = 0;       // transitions must not fall into a neighbouring partial or a multiphonic
        for (int mode : { 0, 1 }) for (float ex : { 20.f, 60.f, 95.f }) for (int a = 40; a <= 73; a += 3) for (int iv = -7; iv <= 7; ++iv)
        {
            if (iv == 0) continue;
            Engine e; for (int q : { pBreath, pHumanize, pRoomMix }) e.setParam (q, 0);
            e.setParam (pMode, (float) mode); e.setParam (pDynSource, 1); e.setParam (pExpression, ex); e.setParam (pSlideTime, 100); e.prepare (48000);
            e.noteOn (a, 0.7f); render (e, 48000, 0.3); e.noteOn (a + iv, 0.7f); const Buf b = render (e, 48000, 0.6);
            for (double t : { 0.16, 0.35 }) { ++total; const double c = cents (b, (size_t) (t * 48000), 48000, hzOf (a + iv)); if (std::abs (c) > 25) { ++bad; if (verbose) printf ("   legato %d>%d mode %d expr %.0f: %.0f\n", a, a + iv, mode, ex, c); } }
        }
        snprintf (msg, sizeof msg, "legato is clean 160 and 350 ms after the change: %d bad of %d", bad, total); check (bad == 0, msg);
    }
    {
        int bad = 0, total = 0;       // swell pp-ff-pp with extreme lip and bore settings
        for (float ten : { -100.f, 0.f, 100.f }) for (float damp : { 0.f, 40.f, 100.f }) for (float bl : { 0.f, 100.f }) for (int n : { 40, 46, 53, 58, 65, 70, 74 })
        {
            Engine e; for (int q : { pBreath, pHumanize, pRoomMix }) e.setParam (q, 0);
            e.setParam (pDynSource, 1); e.setParam (pLipTension, ten); e.setParam (pLipDamping, damp); e.setParam (pBoreLoss, bl); e.setParam (pExpression, 10); e.prepare (48000); e.noteOn (n, 0.7f); render (e, 48000, 0.3);
            for (int i = 0; i <= 8; ++i) { e.setParam (pExpression, 10 + 90 * (float) std::sin (kPi * i / 8)); const Buf b = render (e, 48000, 0.25); ++total; if (std::abs (cents (b, 1500, 48000, hzOf (n))) > 40) { ++bad; if (verbose) printf ("   swell note %d tension %.0f damping %.0f loss %.0f step %d\n", n, ten, damp, bl, i); } }
        }
        snprintf (msg, sizeof msg, "swells hold the note at extreme lip and bore settings: %d bad of %d", bad, total); check (bad * 100 <= total, msg);
    }
    {
        // glissando: F3 (closed on Bb horn = partial 3) down to B2 on the same partial
        Engine e; e.setParam (pSlidePolicy, 2); e.setParam (pSlideTime, 600); e.setParam (pHumanize, 0); e.setParam (pRoomMix, 0); e.prepare (48000);
        e.noteOn (53, 0.8f); render (e, 48000, 0.5); e.noteOn (47, 0.3f); double last = 1e9; bool mono = true; double first = 0;
        for (int i = 0; i < 60; ++i) { render (e, 48000, 0.01); const double h = e.currentTargetHz(); mono = mono && h <= last + 1e-6; last = h; if (! i) first = h; }
        const Buf b = render (e, 48000, 0.6); const double c = cents (b, 10000, 48000, hzOf (47));
        snprintf (msg, sizeof msg, "6-semitone glissando is continuous %.1f -> %.1f Hz and settles %.1f cents off", first, last, c); check (mono && std::abs (c) < 12, msg);
    }
    {
        Engine e; e.setParam (pHumanize, 0); e.setParam (pRoomMix, 0); e.prepare (48000); e.noteOn (58, 0.8f); render (e, 48000, 0.3); e.pitchBend (-1);
        const Buf b = render (e, 48000, 0.8); const double c = cents (b, 15000, 48000, hzOf (56)); snprintf (msg, sizeof msg, "pitch bend -2 st: %.1f cents off", c); check (std::abs (c) < 12, msg);
        e.noteOff (58); const Buf t = render (e, 48000, 1.5); check (rms (t, 60000, 70000) < 1e-5, "silence after release");
    }
    {
        Noise r; double peak = 0; bool finite = true;
        for (double fs : { 44100.0, 48000.0, 88200.0, 192000.0 }) for (int run = 0; run < 30; ++run)
        {
            Engine e; e.prepare (fs);
            for (int i = 0; i < 60; ++i)
            {
                for (int k = 0; k < 6; ++k) { const int q = (int) ((r.next() * 0.5 + 0.5) * (numParams - 1)); const auto& pi = paramInfo[q]; float v = pi.min + (float) (r.next() * 0.5 + 0.5) * (pi.max - pi.min); if (pi.choices) v = std::round (v); if (q != pGain) e.setParam (q, v); }
                const int n = 10 + (int) ((r.next() * 0.5 + 0.5) * 110);
                if (r.next() > 0) e.noteOn (n, (float) (r.next() * 0.5 + 0.5)); else e.noteOff (n);
                if (r.next() > 0.7) e.setSustain (r.next() > 0);
                e.pitchBend ((float) r.next());
                const Buf b = render (e, fs, 0.03); for (float x : b) { finite = finite && std::isfinite (x); peak = std::max (peak, (double) std::abs (x)); }
            }
        }
        snprintf (msg, sizeof msg, "random notes and parameters: finite, peak %.2f", peak); check (finite && peak <= 1.0, msg);
    }
    {
        Engine e; e.prepare (48000); e.noteOn (58, 0.8f); auto t0 = std::chrono::steady_clock::now(); render (e, 48000, 20);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); snprintf (msg, sizeof msg, "one core load at 48 kHz: %.1f %%", s / 20 * 100); check (s < 4, msg);
    }
    printf (fails ? "%d FAILED\n" : "ALL PASSED\n", fails); return fails;
}
