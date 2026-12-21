// The whole instrument: one to eight trombones and the supersaw layer, played by the same notes,
// then distortion per layer, the room, and the shared effects.
#pragma once
#include "Effects.h"
#include "monolith/supersaw/SuperSawEngine.h"

namespace tromboza
{
class Rig
{
public:
    static constexpr int maxPlayers = 8;

    Rig() { for (size_t i = 0; i < maxPlayers; ++i) players[i].setSeat (0x1234567u + 7919u * (uint32_t) i); }
    Rig (const Rig&) = delete;
    Rig& operator= (const Rig&) = delete;

    void setParam (int i, float v) { for (auto& e : players) e.setParam (i, v); }
    float getParam (int i) const { return trombone.getParam (i); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& e : players) e.prepare (fs, false);
        saw.prepare ((float) fs);
        room.prepare (fs); roomKey = -1;
        hornDirt.prepare (fs); sawDirt.prepare (fs); effects.prepare (fs);
        for (auto* b : { &lowL, &lowR, &highL, &highR, &subShelf[0], &subShelf[1], &presence[0], &presence[1] }) b->reset();
        tromboneGain = on (pTromboneOn); sawGain = 0; follow = 1;
        seated = seats(); for (size_t i = 0; i < maxPlayers; ++i) { wander[i] = wanderTo[i] = 0; wanderTime[i] = 0; }
        crowd = 1 / std::sqrt ((double) seated); rnd.s = 0x51ab1e5u;
        updateSaw();
    }

    void breathControllerUsed() { for (auto& e : players) e.breathControllerUsed(); }
    void noteOn (int n, float v)
    {
        seat();
        for (int i = 0; i < seated; ++i) players[(size_t) i].noteOn (n, v);
        updateSaw(); saw.noteOn (n, v, group (n));
    }
    void noteOff (int n)          { for (auto& e : players) e.noteOff (n); saw.noteOff (n, group (n)); }
    void setSustain (bool b)      { for (auto& e : players) e.setSustain (b); saw.setSustain (b); }
    void pitchBend (float v)      { for (auto& e : players) e.pitchBend (v); }
    void allNotesOff()            { for (auto& e : players) e.allNotesOff(); saw.allNotesOff(); }

    void process (float* L, float* R, int num)
    {
        updateTone();
        while (num > 0)
        {
            const int n = std::min (num, kBlock);
            block (L, R, n);
            L += n; R += n; num -= n;
        }
    }
    int sawVoices() const { return saw.activeVoiceCount(); }

private:
    static constexpr int kBlock = 32;
    enum Voices { followSlide, poly, mono, legato };

    double on (int p) const { return getParam (p) > 0.5f ? 1.0 : 0.0; }
    float pct (int p) const { return getParam (p) * 0.01f; }
    // One group per pitch class: that is how the temperament reaches each saw voice.
    static int group (int n) { return 1 + ((n % 12) + 12) % 12; }

    void updateSaw()
    {
        using namespace monolith::supersaw;
        SawParams s;
        const int voices = (int) (getParam (pSawVoices) + 0.5f);
        if (voices != lastVoices) { lastVoices = voices; saw.allNotesOff(); }  // held notes cannot change ownership between modes
        s.config = (SawConfig) (int) (getParam (pSawLayout) + 0.5f);
        s.density = getParam (pSawDensity);
        s.detune = pct (pSawDetune);
        s.mix = pct (pSawMix);
        s.width = pct (pSawWidth);
        s.octave = (int) std::lround (getParam (pSawOctave));
        s.subLevel = pct (pSawSub);
        s.cutoffHz = 40.0f * std::pow (450.0f, pct (pSawCutoff));             // 40 Hz .. 18 kHz
        s.resonance = pct (pSawReso);
        s.drive = pct (pSawDrive);
        s.ampEnv = { getParam (pSawAttack) * 0.001f, 0.4f, 1.0f, getParam (pSawRelease) * 0.001f };
        s.glide = voices == followSlide ? 0.0f : getParam (pSawGlide) * 0.001f;
        s.voiceMode = voices == poly ? VoiceMode::Poly : voices == mono ? VoiceMode::Mono : VoiceMode::Legato;
        s.velocity = getParam (pDynSource) > 0.5f && getParam (pDynSource) < 1.5f ? 0.0f : 0.5f;

        const double softer = pct (pSawFollow) * (1.0 - trombone.dynamics());  // quiet breath: softer and darker
        s.modCutoffSemis = (float) (-30.0 * softer);

        const float bent = (float) trombone.pitchBendNow() * getParam (pBendRange);
        if (voices == followSlide && saw.currentPitch() >= 0)
        {
            // exactly the horn's pitch: slide, vibrato, bend, tuning and temperament included
            s.modPitchSemis = (float) (69.0 + 12.0 * std::log2 (trombone.currentTargetHz() / 440.0)) - saw.currentPitch();
            saw.setPitchBend (0);
            for (int g = 1; g <= 12; ++g) saw.setGroupBend (g, 0);
        }
        else
        {
            s.modPitchSemis = std::round (getParam (pTranspose)) + 12.0f * std::log2 (getParam (pTune) / 440.0f);
            saw.setPitchBend (bent);
            for (int g = 1; g <= 12; ++g)
            {
                // A single gliding voice keeps the group of its first note, so all groups get the current note's tuning.
                const int n = (voices == poly ? 59 + g : trombone.currentNote()) + (int) std::lround (getParam (pTranspose));
                saw.setGroupBend (g, (float) (trombone.tempered (n) - n));
            }
        }
        saw.setParams (s);
    }

    void updateTone()
    {
        lowL.shelf (180, getParam (pLow), false, fs);  lowR.shelf (180, getParam (pLow), false, fs);
        highL.shelf (3500, getParam (pHigh), true, fs); highR.shelf (3500, getParam (pHigh), true, fs);
        for (auto& b : subShelf) b.shelf (95, getParam (pSub), false, fs);
        for (auto& b : presence) b.peak (1500, 0.45, getParam (pPresence), fs);
        const int key = (int) (getParam (pRoomType) + 0.5f) * 1000 + (int) (getParam (pRoomSize) * 5);
        if (key != roomKey) { roomKey = key; room.set ((int) (getParam (pRoomType) + 0.5f), getParam (pRoomSize) * 0.01); }
    }

    int seats() const { return std::clamp ((int) (getParam (pPlayers) + 0.5f), 1, maxPlayers); }
    void seat()
    {
        const int want = seats();
        for (int i = want; i < seated; ++i) players[(size_t) i].allNotesOff();     // the others finish their note and leave
        seated = want;
    }

    // SCATTER: every player but the first slides around on its own; at 0 they all meet on the note.
    void movePlayers (int n)
    {
        const double scatter = getParam (pScatter), dt = n / fs;
        for (size_t i = 1; i < maxPlayers; ++i)
        {
            if ((wanderTime[i] -= dt) <= 0) { wanderTime[i] = 1.0 + 0.8 * (rnd.next() + 1); wanderTo[i] = rnd.next(); }
            wander[i] += (wanderTo[i] * scatter - wander[i]) * std::min (1.0, dt * 1.8);
            const double detune = 0.07 * std::sin (2.4 * (double) i);              // a section is never perfectly in tune
            players[i].setOffset (detune + wander[i]);
        }
    }

    void block (float* L, float* R, int n)
    {
        seat();
        if (seated > 1) movePlayers (n);

        // --- trombones ---
        float hl[kBlock] {}, hr[kBlock] {}, one[kBlock];
        const double crowdTo = 1 / std::sqrt ((double) seated), ramp = 1.0 / (0.008 * fs);
        for (size_t i = 0; i < maxPlayers; ++i)
        {
            if ((int) i >= seated && players[i].isSilent()) continue;
            players[i].processDry (one, n);                                        // the first always runs: the saw may follow its slide
            const double pan = seated > 1 ? 0.8 * std::sin (2.4 * (double) i) : 0, a = (pan + 1) * kPi / 4;
            const double gl = std::cos (a) * std::sqrt (2.0), gr = std::sin (a) * std::sqrt (2.0);
            for (int k = 0; k < n; ++k) { hl[k] += (float) (one[k] * gl); hr[k] += (float) (one[k] * gr); }
        }
        for (int k = 0; k < n; ++k) { crowd += clampd (crowdTo - crowd, -ramp, ramp); hl[k] *= (float) crowd; hr[k] *= (float) crowd; }

        // --- supersaw ---
        float sl[kBlock] {}, sr[kBlock] {};
        if (saw.activeVoiceCount() > 0 || tail > 0)
        {
            updateSaw();
            saw.process ({ sl, sr, n });
            tail = saw.activeVoiceCount() > 0 ? (int) (0.05 * fs) : tail - n;     // lets fades and filters finish
        }
        const double f = pct (pSawFollow), breath = trombone.dynamics();
        const double followTo = dbToGain (-30.0 * f * (1.0 - breath)) * (1.0 - f * (1.0 - std::min (1.0, breath * 25)));
        for (int i = 0; i < n; ++i)
        {
            follow += (followTo - follow) * ramp;
            sl[i] = (float) highL.process (lowL.process (sl[i] * follow));
            sr[i] = (float) highR.process (lowR.process (sr[i] * follow));
        }

        // --- dirt, one unit per layer ---
        const double push = 1 - pct (pDirtFollow) * (1 - breath);
        Distortion::Settings d;
        d.ringHz = getParam (pRingHz); d.on = getParam (pHornDirt) > 0.5f;
        d.fuzz = pct (pHornFuzz) * push; d.fold = pct (pHornFold) * push; d.crush = pct (pHornCrush); d.ring = pct (pHornRing);
        d.toneHz = 400 * std::pow (50.0, (double) pct (pHornTone)); d.cleanLow = pct (pHornClean);
        hornDirt.process (hl, hr, n, d);
        d.fuzz = pct (pSawFuzz) * push; d.fold = pct (pSawFold) * push; d.crush = pct (pSawCrush); d.ring = pct (pSawRing);
        d.toneHz = 20000; d.cleanLow = 0; d.on = getParam (pSawDirt) > 0.5f;
        sawDirt.process (sl, sr, n, d);

        // --- mutes, room ---
        const double mix = getParam (pRoomMix) * 0.01, dry = 1 - 0.45 * mix, sawLevel = dbToGain (getParam (pSawLevel));
        const double tTo = on (pTromboneOn), sTo = on (pSawOn);
        for (int i = 0; i < n; ++i)
        {
            tromboneGain += clampd (tTo - tromboneGain, -ramp, ramp);
            sawGain += clampd (sTo - sawGain, -ramp, ramp);
            const double g = sawGain * sawLevel, a = hl[i] * tromboneGain + sl[i] * g, b = hr[i] * tromboneGain + sr[i] * g;
            double wl, wr; room.process (0.5 * (a + b), wl, wr);
            L[i] = (float) (a * dry + wl * mix);
            R[i] = (float) (b * dry + wr * mix);
        }

        // --- shared effects, output ---
        SharedEffects::Settings e;
        e.grainMix = pct (pGrainMix); e.grainMs = getParam (pGrainSize); e.grainSpray = getParam (pGrainSpray);
        e.reverse = getParam (pTapeMode) < 0.5f; e.tapeMix = pct (pTapeMix); e.tapeSec = getParam (pTapeLength) * 0.001; e.wow = pct (pTapeWow);
        e.stutter = getParam (pStutter) > 0.5f; e.stutterMs = getParam (pStutterTime); e.rush = pct (pStutterRush);
        e.delayMix = pct (pDelayMix); e.delayMs = getParam (pDelayTime); e.feedback = pct (pDelayFeedback);
        e.spaceMix = pct (pSpaceMix); e.spaceSec = getParam (pSpaceDecay);
        effects.process (L, R, n, e);
        const double out = dbToGain (getParam (pGain)) * 0.9;
        for (int i = 0; i < n; ++i)
        {
            L[i] = limit (presence[0].process (subShelf[0].process (L[i])) * out);
            R[i] = limit (presence[1].process (subShelf[1].process (R[i])) * out);
        }
    }
    static float limit (double x) { const double a = std::abs (x); if (a < 0.8) return (float) x; const double o = 0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2); return (float) (x < 0 ? -o : o); }

    std::array<Engine, maxPlayers> players;
    std::array<double, maxPlayers> wander {}, wanderTo {}, wanderTime {}; double crowd = 1; int seated = 1; Noise rnd;
    Distortion hornDirt, sawDirt; SharedEffects effects;
    monolith::supersaw::SuperSawEngine saw;
    Room room; Biquad lowL, lowR, highL, highR, subShelf[2], presence[2];
    double fs = 44100, tromboneGain = 1, sawGain = 0, follow = 1;
    int roomKey = -1, tail = 0, lastVoices = 0;

public:
    Engine& trombone { players[0] };                       // the lead: what the window shows and the saw follows
};
}
