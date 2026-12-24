// Tromboza - parameter table. Pure C++, no JUCE: shared by the engine, the plugin and the tests.
#pragma once
#include <initializer_list>

namespace tromboza
{
enum Param
{
    pInstrument, pMode, pSlidePolicy, pDynSource,
    pExpression, pAttack, pRelease, pVibDepth, pVibRate, pVibType, pFlutter, pGrowl,
    pSlideTime, pLegatoTongue, pBendRange,
    pLipTension, pLipDamping, pBrass, pBellTone, pBoreLoss, pBreath, pSlideNoise, pHumanize,
    pMute, pWah,
    pTune, pTranspose, pTemperament, pTemperRoot, pTuneAssist,
    pLow, pHigh, pRoomType, pRoomSize, pRoomMix, pGain,
    pTromboneOn, pSawOn, pSawLevel, pSawLayout, pSawVoices, pSawOctave, pSawDensity, pSawDetune, pSawMix, pSawWidth,
    pSawSub, pSawCutoff, pSawReso, pSawDrive, pSawAttack, pSawRelease, pSawGlide, pSawFollow,
    pHornFuzz, pHornFold, pHornCrush, pHornRing, pHornTone, pHornClean, pSawFuzz, pSawFold, pSawCrush, pSawRing, pRingHz, pDirtFollow,
    pPlayers, pScatter, pStutter, pStutterTime, pStutterRush, pTapeMode, pTapeMix, pTapeLength, pTapeWow,
    pGrainMix, pGrainSize, pGrainSpray, pDelayMix, pDelayTime, pDelayFeedback, pSpaceMix, pSpaceDecay, pSub, pPresence,
    pHornDirt, pSawDirt,
    numParams
};

struct ParamInfo
{
    const char* id;      // stable ID, never change it after release
    const char* name;
    const char* unit;
    float min, max, def;
    const char* choices; // '|' separated, nullptr for a continuous parameter
};

inline constexpr ParamInfo paramInfo[numParams] =
{
    { "instrument",  "Instrument",     "",   0, 4, 1, "Alto|Tenor|Tenor-Bass|Bass|Contrabass" },
    { "mode",        "Mechanism",      "",   0, 1, 0, "Slide|Valves" },
    { "slidepolicy", "Slide Choice",   "",   0, 2, 0, "Shortest move|Near bell|Glissando" },
    { "dynsource",   "Dynamics From",  "",   0, 2, 0, "Auto|Expression|Velocity" },
    { "expression",  "Expression",     "%",  0, 100, 65, nullptr },
    { "attack",      "Attack",         "%",  0, 100, 50, nullptr },
    { "release",     "Release",        "ms", 15, 400, 60, nullptr },
    { "vibdepth",    "Vibrato",        "%",  0, 100, 0, nullptr },
    { "vibrate",     "Vibrato Rate",   "Hz", 2, 9, 5.2f, nullptr },
    { "vibtype",     "Vibrato Type",   "",   0, 1, 0, "Lip|Slide" },
    { "flutter",     "Flutter Tongue", "%",  0, 100, 0, nullptr },
    { "growl",       "Growl",          "%",  0, 100, 0, nullptr },
    { "slidetime",   "Slide Time",     "ms", 20, 800, 130, nullptr },
    { "legtongue",   "Legato Tongue",  "%",  0, 100, 45, nullptr },
    { "bendrange",   "Bend Range",     "st", 0, 12, 2, nullptr },
    { "liptension",  "Lip Tension",    "%",  -100, 100, 0, nullptr },
    { "lipdamping",  "Lip Damping",    "%",  0, 100, 40, nullptr },
    { "brass",       "Brassiness",     "%",  0, 100, 55, nullptr },
    { "belltone",    "Bell Tone",      "%",  0, 100, 50, nullptr },
    { "boreloss",    "Bore Loss",      "%",  0, 100, 35, nullptr },
    { "breath",      "Breath Noise",   "%",  0, 100, 25, nullptr },
    { "slidenoise",  "Slide Noise",    "%",  0, 100, 15, nullptr },
    { "humanize",    "Humanize",       "%",  0, 100, 25, nullptr },
    { "mute",        "Mute",           "",   0, 5, 0, "Open|Straight|Cup|Harmon|Plunger|Bucket" },
    { "wah",         "Mute Opening",   "%",  0, 100, 50, nullptr },
    { "tune",        "Master Tune",    "Hz", 415, 466, 440, nullptr },
    { "transpose",   "Transpose",      "st", -24, 24, 0, nullptr },
    { "temperament", "Temperament",    "",   0, 3, 0, "Equal|Just|Pythagorean|Meantone" },
    { "temperroot",  "Tuning Root",    "",   0, 11, 0, "C|C#|D|Eb|E|F|F#|G|Ab|A|Bb|B" },
    { "tuneassist",  "Tuning Assist",  "%",  0, 100, 85, nullptr },
    { "low",         "Low",            "dB", -12, 12, 0, nullptr },
    { "high",        "High",           "dB", -12, 12, 0, nullptr },
    { "roomtype",    "Room Material",  "",   0, 3, 1, "Studio|Wood|Concrete|Stone" },
    { "roomsize",    "Room Size",      "%",  0, 100, 40, nullptr },
    { "roommix",     "Room Mix",       "%",  0, 100, 20, nullptr },
    { "gain",        "Output",         "dB", -36, 12, 0, nullptr },
    { "tromboneon",  "Trombone",       "",   0, 1, 1, "Muted|On" },
    { "sawon",       "Supersaw",       "",   0, 1, 0, "Muted|On" },
    { "sawlevel",    "Saw Level",      "dB", -36, 12, 0, nullptr },
    { "sawlayout",   "Saw Layout",     "",   0, 4, 0, "Classic|Wide|Dense|Asymmetric|Experimental" },
    { "sawvoices",   "Saw Voices",     "",   0, 3, 0, "Follow slide|Poly|Mono|Legato" },
    { "sawoctave",   "Octave",         "",   -2, 2, 0, nullptr },
    { "sawdensity",  "Density",        "",   1, 16, 7, nullptr },
    { "sawdetune",   "Detune",         "%",  0, 100, 35, nullptr },
    { "sawmix",      "Side Saws",      "%",  0, 100, 60, nullptr },
    { "sawwidth",    "Width",          "%",  0, 100, 80, nullptr },
    { "sawsub",      "Saw Sub",            "%",  0, 100, 0, nullptr },
    { "sawcutoff",   "Cutoff",         "%",  0, 100, 85, nullptr },
    { "sawreso",     "Resonance",      "%",  0, 100, 10, nullptr },
    { "sawdrive",    "Drive",          "%",  0, 100, 0, nullptr },
    { "sawattack",   "Saw Attack",     "ms", 1, 500, 15, nullptr },
    { "sawrelease",  "Saw Release",    "ms", 5, 1500, 120, nullptr },
    { "sawglide",    "Glide",          "ms", 0, 1000, 0, nullptr },
    { "sawfollow",   "Follow Breath",  "%",  0, 100, 60, nullptr },
    { "hornfuzz", "Trombone Fuzz", "%", 0, 100, 0, nullptr },
    { "hornfold", "Trombone Fold", "%", 0, 100, 0, nullptr },
    { "horncrush", "Trombone Crush", "%", 0, 100, 0, nullptr },
    { "hornring", "Trombone Ring", "%", 0, 100, 0, nullptr },
    { "horntone", "Dirt Tone", "%", 0, 100, 100, nullptr },
    { "hornclean", "Clean Low", "%", 0, 100, 0, nullptr },
    { "sawfuzz", "Saw Fuzz", "%", 0, 100, 0, nullptr },
    { "sawfold", "Saw Fold", "%", 0, 100, 0, nullptr },
    { "sawcrush", "Saw Crush", "%", 0, 100, 0, nullptr },
    { "sawring", "Saw Ring", "%", 0, 100, 0, nullptr },
    { "ringhz", "Ring Pitch", "Hz", 10, 1000, 60, nullptr },
    { "dirtfollow", "Breath to Dirt", "%", 0, 100, 0, nullptr },
    { "players", "Players", "", 1, 8, 1, nullptr },
    { "scatter", "Scatter", "st", 0, 12, 0, nullptr },
    { "stutter", "Stutter", "", 0, 1, 0, "Off|On" },
    { "stuttertime", "Stutter Time", "ms", 20, 500, 200, nullptr },
    { "stutterrush", "Rush", "%", 0, 100, 50, nullptr },
    { "tapemode", "Tape Mode", "", 0, 1, 0, "Reverse|Half speed" },
    { "tapemix", "Tape Mix", "%", 0, 100, 0, nullptr },
    { "tapelength", "Tape Length", "ms", 100, 2000, 900, nullptr },
    { "tapewow", "Wow", "%", 0, 100, 0, nullptr },
    { "grainmix", "Grain Mix", "%", 0, 100, 0, nullptr },
    { "grainsize", "Grain Size", "ms", 10, 300, 90, nullptr },
    { "grainspray", "Grain Spray", "s", 0.02f, 4, 1.5f, nullptr },
    { "delaymix", "Delay Mix", "%", 0, 100, 0, nullptr },
    { "delaytime", "Delay Time", "ms", 10, 2000, 300, nullptr },
    { "delayfb", "Feedback", "%", 0, 95, 50, nullptr },
    { "spacemix", "Space Mix", "%", 0, 100, 0, nullptr },
    { "spacedecay", "Space Decay", "s", 0.3f, 12, 4, nullptr },
    { "sub",         "Sub Level",            "dB", -24, 6, 0, nullptr },
    { "presence",    "Presence",       "dB", -6, 15, 0, nullptr },
    { "horndirt",    "Trombone Dirt",  "",   0, 1, 0, "Off|On" },
    { "sawdirt",     "Supersaw Dirt",  "",   0, 1, 0, "Off|On" },
};

inline constexpr bool isWhole (int p) { return paramInfo[p].choices != nullptr || p == pTranspose || p == pSawOctave || p == pPlayers; }

inline constexpr bool isSwitch (int p) { return p == pStutter || p == pHornDirt || p == pSawDirt; }   // shown as a button

struct Preset { const char* name; struct V { int p; float v; }; V v[48]; int n; };

// Every preset starts from the defaults above, then applies these values.
inline constexpr Preset presets[] =
{
    { "Init Tenor",       {}, 0 },
    { "Alto Classical",   { {pInstrument,0},{pBrass,35},{pVibDepth,12},{pRoomType,1},{pRoomMix,28} }, 5 },
    { "Orchestral Tenor", { {pInstrument,2},{pBrass,45},{pRoomType,3},{pRoomSize,65},{pRoomMix,32} }, 5 },
    { "Jazz Lead",        { {pInstrument,1},{pBrass,80},{pVibDepth,25},{pVibType,1},{pAttack,75},{pBellTone,65},{pRoomMix,14} }, 7 },
    { "Smooth Ballad",    { {pInstrument,1},{pBrass,20},{pVibDepth,30},{pVibType,1},{pAttack,20},{pSlideTime,220},{pBreath,40},{pRoomMix,30} }, 8 },
    { "Funk Bass Bone",   { {pInstrument,3},{pBrass,85},{pAttack,85},{pRelease,30},{pRoomType,0},{pRoomMix,10} }, 6 },
    { "Contrabass Doom",  { {pInstrument,4},{pBrass,90},{pLow,4},{pRoomType,2},{pRoomSize,80},{pRoomMix,30} }, 6 },
    { "Harmon Wah",       { {pInstrument,1},{pMute,3},{pWah,60},{pVibDepth,20},{pRoomMix,20},{pGain,5} }, 6 },
    { "Plunger Growl",    { {pInstrument,1},{pMute,4},{pWah,45},{pGrowl,45},{pBrass,70} }, 5 },
    { "Cup Mute Section", { {pInstrument,2},{pMute,2},{pRoomMix,26} }, 3 },
    { "Glissando FX",     { {pInstrument,2},{pSlidePolicy,2},{pSlideTime,500},{pLegatoTongue,0},{pBrass,70} }, 5 },
    { "Valve Trombone",   { {pInstrument,1},{pMode,1},{pLegatoTongue,10},{pBrass,50} }, 4 },
    { "Trombone + Supersaw", { {pInstrument,1},{pBrass,65},{pSawOn,1},{pSawLevel,-2},{pSawDetune,38},{pRoomMix,24} }, 6 },
    { "Bass Bone + Saw Wall", { {pInstrument,3},{pBrass,85},{pSawOn,1},{pSawLayout,2},{pSawDensity,14},{pSawDetune,55},{pSawSub,35},{pSawDrive,30},{pSawCutoff,75},{pRoomMix,14} }, 10 },
    { "Supersaw Only", { {pTromboneOn,0},{pSawOn,1},{pSawVoices,1},{pSawLevel,2},{pSawDetune,40},{pSawRelease,350},{pSawFollow,30},{pRoomMix,28} }, 8 },
    { "Experiment 1 - Drone", { {pInstrument,4},{pBrass,95},{pGrowl,45},{pHumanize,45},{pBreath,35},{pSlidePolicy,2},{pSlideTime,700},{pLegatoTongue,0},{pBendRange,7},{pRoomMix,0},{pSawOn,1},{pSawLevel,0},{pSawLayout,4},{pSawDensity,16},{pSawDetune,45},{pSawAttack,350},{pSawRelease,900},{pSawCutoff,78},{pSawSub,15},{pHornFuzz,95},{pHornFold,35},{pHornRing,25},{pRingHz,55},{pHornTone,74},{pHornClean,25},{pSawFuzz,50},{pDirtFollow,70},{pSpaceMix,50},{pSpaceDecay,4.5f},{pLow,-3},{pHigh,3},{pSub,-13},{pPresence,10},{pGain,1},{pHornDirt,1},{pSawDirt,1} }, 36 },
    { "Experiment 2 - Machine", { {pInstrument,3},{pBrass,100},{pAttack,100},{pRelease,20},{pHumanize,10},{pSlideTime,50},{pBendRange,12},{pRoomMix,0},{pSawOn,1},{pSawLevel,-3},{pSawOctave,1},{pSawLayout,2},{pSawDensity,16},{pSawDetune,60},{pSawAttack,1},{pSawRelease,30},{pSawCutoff,80},{pSawFollow,0},{pSawDrive,60},{pHornFuzz,82},{pHornCrush,40},{pHornClean,35},{pSawFuzz,45},{pSawCrush,50},{pStutterTime,203},{pStutterRush,40},{pDelayMix,18},{pDelayTime,304},{pDelayFeedback,50},{pSpaceMix,16},{pSpaceDecay,0.8f},{pHigh,3},{pSub,-6},{pPresence,6},{pGain,-2},{pHornDirt,1},{pSawDirt,1} }, 37 },
    { "Experiment 3 - Swarm", { {pInstrument,2},{pBrass,80},{pHumanize,60},{pRoomMix,0},{pPlayers,8},{pScatter,8},{pVibDepth,15},{pVibRate,5.0f},{pLegatoTongue,0},{pSlideTime,500},{pRelease,250},{pSawOn,1},{pSawLevel,-6},{pSawDetune,30},{pSawDensity,5},{pSawAttack,200},{pSawRelease,500},{pSawFollow,70},{pHornFuzz,45},{pHornFold,70},{pDirtFollow,85},{pSpaceMix,42},{pSpaceDecay,3.6f},{pPresence,3},{pHornDirt,1} }, 25 },
    { "Experiment 4 - Tape", { {pInstrument,1},{pBrass,85},{pVibDepth,25},{pVibType,1},{pGrowl,15},{pSlideTime,170},{pLegatoTongue,10},{pRoomMix,15},{pRoomType,3},{pRoomSize,80},{pSawOn,1},{pSawLevel,-5},{pSawLayout,1},{pSawDensity,12},{pSawDetune,45},{pSawAttack,250},{pSawRelease,1000},{pSawCutoff,62},{pSawFuzz,40},{pHornFuzz,62},{pHornTone,80},{pTapeMode,0},{pTapeMix,40},{pTapeLength,900},{pTapeWow,45},{pGrainMix,45},{pGrainSize,95},{pGrainSpray,2.5f},{pDelayMix,22},{pDelayTime,290},{pDelayFeedback,60},{pSpaceMix,32},{pSpaceDecay,2.4f},{pHornClean,45},{pPresence,2},{pGain,2},{pHornDirt,1},{pSawDirt,1} }, 38 },
    { "Fuzz Lead", { {pInstrument,1},{pBrass,90},{pVibDepth,30},{pVibType,1},{pAttack,80},{pHornFuzz,78},{pHornTone,78},{pHornClean,15},{pDelayMix,20},{pDelayTime,340},{pDelayFeedback,35},{pRoomMix,12},{pGain,1},{pHornDirt,1} }, 14 },
    { "Half-Speed Doom", { {pInstrument,3},{pBrass,90},{pHornFuzz,70},{pHornClean,15},{pHornTone,78},{pTapeMode,1},{pTapeMix,65},{pTapeLength,700},{pTapeWow,30},{pSpaceMix,35},{pSpaceDecay,6},{pRoomMix,0},{pSub,-15},{pPresence,11},{pGain,5},{pHornDirt,1} }, 16 },
    { "Folded Harmon", { {pInstrument,1},{pMute,3},{pWah,60},{pBrass,100},{pAttack,100},{pHornFold,78},{pHornRing,30},{pRingHz,220},{pDelayMix,38},{pDelayTime,228},{pDelayFeedback,62},{pRoomMix,0},{pGain,2},{pHornDirt,1} }, 14 },
    { "BRAAM Trailer", { {pInstrument,3},{pBrass,100},{pAttack,100},{pRelease,400},{pGrowl,20},{pHumanize,40},{pBellTone,60},{pRoomMix,0},{pPlayers,8},{pScatter,0},{pSawOn,1},{pSawLevel,-2},{pSawVoices,1},{pSawOctave,-1},{pSawLayout,2},{pSawDensity,16},{pSawDetune,32},{pSawSub,50},{pSawCutoff,90},{pSawReso,15},{pSawAttack,25},{pSawRelease,1500},{pSawFollow,80},{pHornDirt,1},{pHornFuzz,25},{pHornClean,65},{pHornTone,95},{pSawDirt,0},{pDirtFollow,30},{pSpaceMix,42},{pSpaceDecay,7},{pSub,-4},{pPresence,12},{pGain,-4} }, 34 },
    { "BRAAM Trailer Dirty", { {pInstrument,3},{pBrass,100},{pAttack,100},{pRelease,400},{pGrowl,20},{pHumanize,40},{pBellTone,60},{pRoomMix,0},{pPlayers,8},{pScatter,0},{pSawOn,1},{pSawLevel,-2},{pSawVoices,1},{pSawOctave,-1},{pSawLayout,2},{pSawDensity,16},{pSawDetune,32},{pSawSub,50},{pSawCutoff,90},{pSawReso,15},{pSawAttack,25},{pSawRelease,1500},{pSawFollow,80},{pHornDirt,1},{pHornFuzz,55},{pHornClean,65},{pHornTone,95},{pSawDirt,1},{pSawFuzz,28},{pDirtFollow,70},{pSpaceMix,42},{pSpaceDecay,7},{pSub,-4},{pPresence,12},{pGain,-6} }, 35 },
};
inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}
