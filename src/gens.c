// Generator + effect definitions: parameter metadata, defaults and presets.
// Elixir/Trio/Ferrum/Twang/Thump keep FL DS's parameter layout, so FL DS
// plugin files (.fdp) import directly.
#include "app.h"
#include <stddef.h>

static const char* const WT[7] = {"Basic Shapes", "Harmonix", "PWM", "Vowel", "Fold", "Sync", "Custom"};
static const char* const FTYPE[3] = {"LP", "BP", "HP"};
static const char* const LFOSH[4] = {"Sine", "Tri", "Saw", "Square"};
static const char* const LFODST[4] = {"WT Pos A", "WT Pos B", "Cutoff", "Pitch"};
static const char* const ONOFF[2] = {"Off", "On"};
static const char* const SHAPES[6] = {"Sine", "Tri", "Saw", "Square", "Pulse", "Noise"};
static const char* const RATIOS[16] = {"0.5", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "9", "10", "12", "14"};
static const char* const DRUMS[6] = {"Kick", "Snare", "Tom", "Hat", "Clap", "Zap"};
static const char* const CHIPW[6] = {"Pulse 12%", "Pulse 25%", "Pulse 50%", "Triangle", "Saw", "Noise"};
static const char* const ARPS[8] = {"Off", "Major", "Minor", "Octave", "Power", "Maj7", "Min7", "Sus4"};
static const char* const ARPSPD[4] = {"1/16", "1/32", "1/48", "1/64"};
static const char* const SWEEP[3] = {"Off", "Down", "Up"};

// ------------------------------------------------------------------ sampler
static const char* const G_SMP[] = {"SAMPLE", "ENVELOPE", "FILTER"};
static const Param P_SMP[] = {
    {6, 0, 1, 0, PF_CHOICE, 0, "REVERSE", ONOFF}, {7, 0, 127, 0, PF_PCT, 0, "START", 0}, {8, 0, 48, 24, PF_SEMI, 0, "TUNE", 0},
    {0, 0, 127, 0, PF_PCT, 1, "ATK", 0}, {1, 0, 127, 127, PF_PCT, 1, "DEC", 0}, {2, 0, 127, 127, PF_PCT, 1, "SUS", 0}, {3, 0, 127, 20, PF_PCT, 1, "REL", 0},
    {4, 0, 127, 127, PF_HZ, 2, "CUTOFF", 0}, {5, 0, 127, 0, PF_PCT, 2, "RES", 0},
};
// ------------------------------------------------------------------ Elixir (wavetable)
static const char* const G_EL[] = {"OSC A", "OSC B", "SUB / NOISE", "FILTER", "AMP ENV", "FILTER ENV", "LFO", "OUTPUT"};
static const Param P_EL[] = {
    {0, 0, 6, 0, PF_CHOICE, 0, "TABLE", WT}, {1, 0, 127, 0, PF_PCT, 0, "POS", 0}, {2, 0, 127, 110, PF_PCT, 0, "LEVEL", 0},
    {4, 1, 5, 1, PF_UNI, 0, "UNISON", 0}, {5, 0, 4, 0, PF_RAW, 0, "DETUNE", 0}, {3, 0, 48, 24, PF_SEMI, 0, "SEMI", 0},
    {6, 0, 1, 0, PF_CHOICE, 1, "ON", ONOFF}, {7, 0, 6, 0, PF_CHOICE, 1, "TABLE", WT}, {8, 0, 127, 0, PF_PCT, 1, "POS", 0},
    {9, 0, 127, 80, PF_PCT, 1, "LEVEL", 0}, {11, 1, 5, 1, PF_UNI, 1, "UNISON", 0}, {12, 0, 4, 0, PF_RAW, 1, "DETUNE", 0}, {10, 0, 48, 24, PF_SEMI, 1, "SEMI", 0},
    {13, 0, 127, 0, PF_PCT, 2, "SUB", 0}, {14, 0, 127, 0, PF_PCT, 2, "NOISE", 0},
    {15, 0, 2, 0, PF_CHOICE, 3, "TYPE", FTYPE}, {16, 0, 127, 127, PF_HZ, 3, "CUTOFF", 0}, {17, 0, 127, 0, PF_PCT, 3, "RES", 0},
    {18, 0, 127, 64, PF_BIP, 3, "ENV AMT", 0}, {19, 0, 127, 0, PF_PCT, 3, "DRIVE", 0},
    {20, 0, 127, 0, PF_PCT, 4, "ATK", 0}, {21, 0, 127, 30, PF_PCT, 4, "DEC", 0}, {22, 0, 127, 127, PF_PCT, 4, "SUS", 0}, {30, 0, 127, 20, PF_PCT, 4, "REL", 0},
    {23, 0, 127, 0, PF_PCT, 5, "ATK", 0}, {24, 0, 127, 30, PF_PCT, 5, "DEC", 0},
    {25, 0, 3, 0, PF_CHOICE, 6, "SHAPE", LFOSH}, {26, 0, 7, 0, PF_LFOHZ, 6, "RATE", 0}, {27, 0, 3, 0, PF_CHOICE, 6, "DEST", LFODST}, {28, 0, 127, 0, PF_PCT, 6, "AMOUNT", 0},
    {31, 0, 127, 64, PF_PCT, 7, "SPREAD", 0}, {29, 0, 127, 110, PF_PCT, 7, "VOLUME", 0},
};
// ------------------------------------------------------------------ Trio (3x osc)
static const char* const G_TR[] = {"OSC 1", "OSC 2", "OSC 3", "FILTER", "AMP"};
static const Param P_TR[] = {
    {0, 0, 5, 2, PF_CHOICE, 0, "WAVE", SHAPES}, {1, 0, 48, 24, PF_SEMI, 0, "SEMI", 0}, {2, 0, 8, 4, PF_DET, 0, "FINE", 0}, {3, 0, 127, 110, PF_PCT, 0, "LEVEL", 0},
    {4, 0, 5, 2, PF_CHOICE, 1, "WAVE", SHAPES}, {5, 0, 48, 24, PF_SEMI, 1, "SEMI", 0}, {6, 0, 8, 5, PF_DET, 1, "FINE", 0}, {7, 0, 127, 90, PF_PCT, 1, "LEVEL", 0},
    {8, 0, 5, 3, PF_CHOICE, 2, "WAVE", SHAPES}, {9, 0, 48, 12, PF_SEMI, 2, "SEMI", 0}, {10, 0, 8, 4, PF_DET, 2, "FINE", 0}, {11, 0, 127, 60, PF_PCT, 2, "LEVEL", 0},
    {12, 0, 127, 90, PF_HZ, 3, "CUTOFF", 0}, {13, 0, 127, 20, PF_PCT, 3, "RES", 0}, {14, 0, 127, 80, PF_BIP, 3, "ENV AMT", 0}, {15, 0, 127, 40, PF_PCT, 3, "ENV DEC", 0},
    {16, 0, 127, 0, PF_PCT, 4, "ATK", 0}, {17, 0, 127, 40, PF_PCT, 4, "DEC", 0}, {18, 0, 127, 100, PF_PCT, 4, "SUS", 0}, {20, 0, 127, 20, PF_PCT, 4, "REL", 0}, {19, 0, 127, 110, PF_PCT, 4, "VOLUME", 0},
};
// ------------------------------------------------------------------ Ferrum (FM)
static const char* const G_FM[] = {"CARRIER", "MODULATOR", "MOD ENVELOPE", "AMP"};
static const Param P_FM[] = {
    {0, 0, 15, 1, PF_CHOICE, 0, "RATIO", RATIOS}, {7, 0, 127, 100, PF_PCT, 0, "TONE", 0},
    {1, 0, 15, 3, PF_CHOICE, 1, "RATIO", RATIOS}, {2, 0, 8, 4, PF_DET, 1, "FINE", 0}, {3, 0, 127, 50, PF_PCT, 1, "DEPTH", 0}, {6, 0, 127, 0, PF_PCT, 1, "FEEDBACK", 0},
    {4, 0, 127, 50, PF_PCT, 2, "DECAY", 0}, {5, 0, 127, 30, PF_PCT, 2, "SUSTAIN", 0},
    {8, 0, 127, 0, PF_PCT, 3, "ATK", 0}, {9, 0, 127, 50, PF_PCT, 3, "DEC", 0}, {10, 0, 127, 90, PF_PCT, 3, "SUS", 0}, {12, 0, 127, 30, PF_PCT, 3, "REL", 0}, {11, 0, 127, 110, PF_PCT, 3, "VOLUME", 0},
};
// ------------------------------------------------------------------ Twang (string)
static const char* const G_TW[] = {"STRING", "TONE"};
static const Param P_TW[] = {
    {0, 0, 127, 80, PF_PCT, 0, "BRIGHT", 0}, {1, 0, 127, 80, PF_PCT, 0, "DECAY", 0}, {2, 0, 127, 40, PF_PCT, 0, "PICK", 0},
    {3, 0, 127, 40, PF_PCT, 1, "BODY", 0}, {4, 0, 127, 0, PF_PCT, 1, "DRIVE", 0}, {5, 0, 127, 115, PF_PCT, 1, "VOLUME", 0},
};
// ------------------------------------------------------------------ Thump (drums)
static const char* const G_TH[] = {"DRUM", "BODY", "NOISE", "OUTPUT"};
static const Param P_TH[] = {
    {0, 0, 5, 0, PF_CHOICE, 0, "TYPE", DRUMS}, {7, 0, 127, 40, PF_PCT, 0, "CLICK", 0},
    {1, 0, 127, 30, PF_PCT, 1, "PITCH", 0}, {2, 0, 127, 60, PF_PCT, 1, "P.ENV", 0}, {3, 0, 127, 40, PF_PCT, 1, "P.DECAY", 0}, {4, 0, 127, 60, PF_PCT, 1, "DECAY", 0},
    {5, 0, 127, 0, PF_PCT, 2, "NOISE", 0}, {6, 0, 127, 64, PF_PCT, 2, "TONE", 0},
    {8, 0, 127, 20, PF_PCT, 3, "DRIVE", 0}, {9, 0, 127, 120, PF_PCT, 3, "VOLUME", 0},
};
// ------------------------------------------------------------------ Chip (8-bit)
static const char* const G_CH[] = {"VOICE", "ARPEGGIO", "PITCH", "ENVELOPE"};
static const Param P_CH[] = {
    {0, 0, 5, 1, PF_CHOICE, 0, "WAVE", CHIPW}, {11, 0, 127, 110, PF_PCT, 0, "VOLUME", 0},
    {1, 0, 7, 0, PF_CHOICE, 1, "CHORD", ARPS}, {2, 0, 3, 1, PF_CHOICE, 1, "SPEED", ARPSPD},
    {3, 0, 127, 0, PF_PCT, 2, "VIBRATO", 0}, {4, 0, 127, 60, PF_PCT, 2, "VIB RATE", 0}, {5, 0, 2, 0, PF_CHOICE, 2, "SWEEP", SWEEP}, {6, 0, 127, 50, PF_PCT, 2, "SWP SPEED", 0},
    {7, 0, 127, 0, PF_PCT, 3, "ATK", 0}, {8, 0, 127, 40, PF_PCT, 3, "DEC", 0}, {9, 0, 127, 90, PF_PCT, 3, "SUS", 0}, {10, 0, 127, 10, PF_PCT, 3, "REL", 0},
};

// ------------------------------------------------------------------ presets
#define EL(n, ...) {GEN_ELIXIR, n, {__VA_ARGS__}}
#define TRI(n, ...) {GEN_TRIO, n, {__VA_ARGS__}}
#define FM(n, ...) {GEN_FERRUM, n, {__VA_ARGS__}}
#define TW(n, ...) {GEN_TWANG, n, {__VA_ARGS__}}
#define TH(n, ...) {GEN_THUMP, n, {__VA_ARGS__}}
#define CP(n, ...) {GEN_CHIP, n, {__VA_ARGS__}}
const Preset PRESETS[] = {
    {GEN_SAMPLER, "Default", {0, 127, 127, 20, 127, 0, 0, 0, 24}},
    {GEN_SAMPLER, "Soft Pad", {70, 127, 127, 80, 90, 10, 0, 0, 24}},
    {GEN_SAMPLER, "Reversed", {0, 127, 127, 30, 127, 0, 1, 0, 24}},
    {GEN_SAMPLER, "Lo-Fi", {0, 127, 127, 20, 60, 30, 0, 0, 24}},
    //            aTb aPos aLv aSm aU aD  bOn bTb bPos bLv bSm bU bD  sub nse  fT cut res fEnv drv  atk dec sus e2A e2D  lSh lRt lDs lAm  vol rel spread
    EL("Init",        0,  0,  110, 24, 1, 0,  0,  0,  0,  80, 24, 1, 0,  0,  0,   0, 127, 0, 64, 0,   0, 30, 127, 0, 30,  0, 0, 0, 0,  110, 20, 64),
    EL("Supersaw",    0,  85, 110, 24, 5, 2,  1,  0,  85, 55, 36, 3, 1,  20, 0,   0, 100, 20, 70, 10, 2, 40, 112, 0, 40,  0, 0, 0, 0,  115, 40, 120),
    EL("Glass Pluck", 1,  70, 110, 24, 3, 1,  1,  2,  40, 45, 36, 1, 0,  0,  4,   0, 52, 45, 112, 0,  0, 46, 0,   0, 28,  0, 0, 0, 0,  120, 45, 90),
    EL("Growl Bass",  5,  60, 120, 12, 1, 0,  1,  4,  70, 60, 12, 1, 0,  95, 0,   0, 62, 70, 72, 80, 0, 20, 127, 0, 20,  0, 2, 0, 100, 120, 15, 20),
    EL("Wobble",      0,  85, 110, 12, 3, 1,  0,  0,  0,  80, 24, 1, 0,  90, 0,   0, 34, 85, 64, 40, 0, 20, 127, 0, 20,  0, 1, 2, 110, 120, 15, 40),
    EL("Vowel Pad",   3,  40, 100, 24, 5, 1,  1,  3,  90, 70, 31, 3, 1,  0,  6,   0, 88, 25, 64, 0,  70, 80, 100, 0, 40, 1, 0, 0, 60,  110, 70, 127),
    EL("Reese",       0,  85, 110, 12, 5, 1,  1,  0,  85, 90, 12, 2, 2,  85, 0,   0, 50, 35, 64, 50, 0, 20, 127, 0, 20,  0, 0, 0, 0,  120, 20, 70),
    EL("Digital Keys",4,  50, 110, 24, 2, 1,  1,  1,  30, 50, 36, 1, 0,  0,  0,   0, 70, 30, 96, 10, 0, 60, 40, 0, 45,  0, 3, 3, 14,  115, 40, 80),
    EL("Pulse Lead",  2,  25, 110, 24, 1, 0,  1,  2,  70, 40, 36, 1, 0,  0,  0,   0, 120, 0, 64, 0,  0, 30, 110, 0, 30,  1, 3, 1, 90,  105, 25, 64),
    EL("Hand Drawn",  6, 127, 110, 24, 3, 1,  0,  0,  0,  80, 24, 1, 0,  40, 0,   0, 96, 30, 80, 0,  0, 40, 100, 0, 35,  0, 1, 0, 70,  110, 25, 80),
    EL("Dream Pad",   5,  30, 100, 24, 5, 1,  1,  3,  60, 70, 36, 5, 1,  0,  8,   0, 75, 20, 64, 0,  90, 90, 110, 0, 40, 0, 0, 0, 70,  105, 90, 127),
    EL("Neon Arp",    1,  95, 110, 24, 3, 1,  1,  0,  60, 50, 36, 1, 0,  0,  0,   0, 60, 50, 110, 0, 0, 38, 20,  0, 30,  0, 0, 0, 0,  115, 30, 100),
    //                s1 sm1 d1 l1   s2 sm2 d2 l2   s3 sm3 d3 l3  cut res fEnv fDec atk dec sus vol rel
    TRI("Init",        2, 24, 4, 110, 2, 24, 4, 0,   2, 24, 4, 0,  127, 0, 64, 30,  0, 30, 127, 110, 20),
    TRI("Fat Lead",    2, 24, 4, 110, 2, 24, 6, 100, 3, 12, 4, 60, 95, 25, 80, 40,  1, 40, 110, 110, 30),
    TRI("Analog Bass", 2, 12, 4, 120, 3, 12, 5, 80,  0, 0, 4, 90,  55, 40, 100, 25, 0, 25, 110, 120, 15),
    TRI("Brass",       2, 24, 3, 110, 2, 24, 5, 110, 2, 36, 4, 40, 60, 15, 110, 55, 20, 60, 100, 110, 35),
    TRI("Organ",       0, 24, 4, 110, 0, 36, 4, 80,  0, 43, 4, 60, 127, 0, 64, 10,  2, 10, 127, 105, 15),
    TRI("Square Pluck",3, 24, 4, 110, 4, 36, 4, 60,  5, 24, 4, 8,  40, 50, 120, 30, 0, 45, 0,   120, 35),
    TRI("Soft Pad",    1, 24, 3, 100, 2, 24, 5, 70,  1, 36, 4, 50, 70, 10, 70, 80,  80, 80, 110, 105, 80),
    TRI("Acid Line",   2, 12, 4, 120, 0, 0, 4, 0,    0, 0, 4, 0,   30, 110, 115, 30, 0, 30, 100, 115, 10),
    TRI("Hoover",      2, 24, 0, 110, 2, 24, 8, 110, 4, 12, 4, 80, 85, 20, 80, 60,  10, 60, 115, 110, 40),
    //                cR mR mF idx iDc iSu fb tone atk dec sus vol rel
    FM("Init",         1, 1, 4, 40, 50, 30, 0,  110, 0, 40, 110, 110, 30),
    FM("E. Piano",     1, 13, 4, 55, 55, 8,  0,  90,  0, 70, 40, 115, 40),
    FM("Rhodes-ish",   1, 1, 5, 45, 60, 12, 10, 85,  0, 80, 50, 115, 45),
    FM("Bell",         1, 8, 6, 80, 85, 10, 0,  120, 0, 100, 0, 115, 70),
    FM("Tubular Bell", 1, 10, 5, 90, 100, 15, 0, 110, 0, 110, 0, 115, 80),
    FM("FM Bass",      1, 1, 4, 85, 35, 25, 40, 70,  0, 30, 110, 120, 15),
    FM("Metal Hit",    1, 10, 7, 120, 40, 0, 90, 127, 0, 60, 0, 115, 30),
    FM("Glass Keys",   3, 15, 4, 50, 60, 15, 10, 127, 0, 65, 30, 110, 45),
    FM("Wood Block",   3, 14, 4, 70, 12, 0, 20, 100, 0, 14, 0, 120, 10),
    FM("Growl",        1, 3, 5, 100, 20, 70, 60, 80,  0, 20, 120, 115, 20),
    //                bright dec pick body drv vol
    TW("Nylon",        50, 80, 40, 60, 0, 115),
    TW("Steel",        110, 100, 20, 30, 0, 115),
    TW("Harp",         70, 110, 64, 50, 0, 115),
    TW("Koto",         100, 60, 10, 20, 20, 115),
    TW("Muted",        30, 20, 40, 40, 0, 120),
    TW("Banjo",        120, 50, 15, 10, 10, 115),
    TW("Bass Pluck",   40, 70, 50, 80, 20, 120),
    TW("Fuzz Guitar",  90, 90, 30, 20, 110, 110),
    //                type pit pEnv pDec dec noise tone click drv vol
    TH("808 Kick",     0, 22, 50, 45, 85, 0, 40, 30, 20, 120),
    TH("Punch Kick",   0, 30, 75, 30, 55, 10, 60, 90, 60, 120),
    TH("Trap Kick",    0, 18, 60, 55, 110, 0, 40, 60, 50, 120),
    TH("Snare",        1, 60, 30, 20, 50, 90, 70, 40, 30, 115),
    TH("Tight Snare",  1, 75, 25, 15, 30, 110, 90, 60, 50, 115),
    TH("Tom",          2, 50, 40, 45, 65, 10, 50, 20, 10, 115),
    TH("Rim Shot",     2, 110, 20, 10, 12, 60, 110, 90, 40, 110),
    TH("Hat",          3, 60, 0, 0, 25, 127, 90, 0, 0, 95),
    TH("Open Hat",     3, 60, 0, 0, 60, 127, 85, 0, 0, 90),
    TH("Clap",         4, 60, 0, 0, 55, 127, 60, 0, 20, 110),
    TH("Laser Zap",    5, 70, 127, 50, 45, 0, 64, 0, 40, 110),
    //               wave arp spd vib vibR swp swpS atk dec sus rel vol
    CP("Chip Lead",    1, 0, 1, 30, 70, 0, 50, 0, 40, 90, 10, 110),
    CP("Chip Arp",     2, 1, 1, 0, 60, 0, 50, 0, 50, 70, 5, 95),
    CP("Chip Bass",    3, 0, 1, 0, 60, 0, 50, 0, 30, 110, 5, 120),
    CP("Chip Kick",    3, 0, 1, 0, 60, 1, 110, 0, 25, 0, 0, 127),
    CP("Chip Snare",   5, 0, 1, 0, 60, 1, 60, 0, 22, 0, 0, 110),
    CP("Chip Hat",     5, 0, 1, 0, 60, 0, 50, 0, 8, 0, 0, 80),
    CP("Coin",         0, 3, 0, 0, 60, 2, 20, 0, 40, 0, 10, 100),
    CP("Power Up",     2, 4, 2, 0, 60, 2, 70, 0, 80, 0, 10, 100),
    CP("Saw Lead",     4, 0, 1, 50, 80, 0, 50, 5, 40, 100, 20, 100),
};
const int NPRESETS = sizeof PRESETS / sizeof PRESETS[0];

#define N(a) (int)(sizeof(a) / sizeof(a[0]))
GenInfo GENS_RW[NGEN];
const GenInfo GENS[NGEN] = {
    {"Sampler", "SAMPLER", "Plays any sample (built-in kit or your own WAVs) with envelope and filter.", HEX(0x9ab0c8), P_SMP, N(P_SMP), G_SMP, N(G_SMP), 0, 0},
    {"Elixir", "WAVETABLE", "Two wavetable oscillators, unison, sub, noise, filter, two envelopes and an LFO. Draw your own wavetable.", HEX(0x7cf29a), P_EL, N(P_EL), G_EL, N(G_EL), 0, 0},
    {"Trio", "3x OSC", "Three analog-style oscillators into a resonant low-pass filter.", HEX(0xffb04a), P_TR, N(P_TR), G_TR, N(G_TR), 0, 0},
    {"Ferrum", "FM", "Two-operator FM: bells, e-pianos, metallic hits and growls.", HEX(0x6ac8ff), P_FM, N(P_FM), G_FM, N(G_FM), 0, 0},
    {"Twang", "STRING", "A physically modelled plucked string: guitar, harp, koto, banjo.", HEX(0xff7a8a), P_TW, N(P_TW), G_TW, N(G_TW), 0, 0},
    {"Thump", "DRUMS", "Synthesizes kicks, snares, toms, hats, claps and zaps from scratch.", HEX(0xc98bff), P_TH, N(P_TH), G_TH, N(G_TH), 0, 0},
    {"Chip", "8-BIT", "Retro console voice: pulse, triangle and noise with arpeggios, vibrato and pitch sweeps.", HEX(0xffe066), P_CH, N(P_CH), G_CH, N(G_CH), 0, 0},
};

int preset_first(int gen) { for (int i = 0; i < NPRESETS; i++) if (PRESETS[i].gen == gen) return i; return 0; }
int preset_count(int gen) { int n = 0; for (int i = 0; i < NPRESETS; i++) if (PRESETS[i].gen == gen) n++; return n; }

void gen_defaults(Channel* c, int gen) {
    c->gen = gen;
    memset(c->p, 0, NPRM);
    const GenInfo* G = &GENS[gen];
    for (int i = 0; i < G->nparams; i++) c->p[G->params[i].off] = G->params[i].def;
    int pr = preset_first(gen);
    if (PRESETS[pr].gen == gen) memcpy(c->p, PRESETS[pr].p, NPRM);
    for (int i = 0; i < 256; i++) c->wave[i] = (s8)(127 - i);   // saw
}

void preset_apply(Channel* c, int pr) {
    c->gen = PRESETS[pr].gen;
    memcpy(c->p, PRESETS[pr].p, NPRM);
}

// ------------------------------------------------------------------ effects
static const char* const DLY[8] = {"1/32", "1/16", "1/16 d", "1/8", "1/8 d", "1/4", "1/4 d", "1/2"};
static const Param X_RV[] = {{0, 0, 127, 80, PF_PCT, 0, "SIZE", 0}, {1, 0, 127, 50, PF_PCT, 0, "DAMP", 0}, {2, 0, 127, 100, PF_PCT, 0, "WIDTH", 0}};
static const Param X_DL[] = {{0, 0, 7, 3, PF_CHOICE, 0, "TIME", DLY}, {1, 0, 127, 50, PF_PCT, 0, "FEEDBACK", 0}, {2, 0, 1, 1, PF_CHOICE, 0, "PING-PONG", ONOFF}, {3, 0, 127, 70, PF_PCT, 0, "TONE", 0}};
static const Param X_CH[] = {{0, 0, 127, 40, PF_PCT, 0, "RATE", 0}, {1, 0, 127, 60, PF_PCT, 0, "DEPTH", 0}};
static const Param X_PH[] = {{0, 0, 127, 30, PF_PCT, 0, "RATE", 0}, {1, 0, 127, 80, PF_PCT, 0, "DEPTH", 0}, {2, 0, 127, 60, PF_PCT, 0, "FEEDBACK", 0}};
static const Param X_DR[] = {{0, 0, 127, 60, PF_PCT, 0, "DRIVE", 0}, {1, 0, 127, 80, PF_PCT, 0, "TONE", 0}, {2, 0, 127, 90, PF_PCT, 0, "OUTPUT", 0}};
static const Param X_CR[] = {{0, 0, 127, 70, PF_PCT, 0, "BITS", 0}, {1, 0, 127, 30, PF_PCT, 0, "RATE", 0}};
static const Param X_EQ[] = {{0, 0, 127, 64, PF_DB, 0, "LOW", 0}, {1, 0, 127, 64, PF_DB, 0, "MID", 0}, {2, 0, 127, 64, PF_DB, 0, "HIGH", 0}};
static const Param X_CO[] = {{0, 0, 127, 70, PF_PCT, 0, "THRESH", 0}, {1, 0, 127, 50, PF_PCT, 0, "RATIO", 0}, {2, 0, 127, 20, PF_PCT, 0, "ATTACK", 0}, {3, 0, 127, 50, PF_PCT, 0, "RELEASE", 0}, {4, 0, 127, 64, PF_PCT, 0, "MAKEUP", 0}};
static const Param X_FI[] = {{0, 0, 2, 0, PF_CHOICE, 0, "TYPE", FTYPE}, {1, 0, 127, 90, PF_HZ, 0, "CUTOFF", 0}, {2, 0, 127, 30, PF_PCT, 0, "RES", 0}, {3, 0, 7, 2, PF_LFOHZ, 0, "LFO RATE", 0}, {4, 0, 127, 0, PF_PCT, 0, "LFO AMT", 0}};
const FxInfo FXS[NFXTYPE] = {
    {"(empty)", "", HEX(0x606060), 0, 0},
    {"Reverb", "SPACE", HEX(0x6ac8ff), X_RV, N(X_RV)},
    {"Delay", "ECHO", HEX(0x7cf29a), X_DL, N(X_DL)},
    {"Chorus", "WIDEN", HEX(0xc98bff), X_CH, N(X_CH)},
    {"Phaser", "SWOOSH", HEX(0xff7ad9), X_PH, N(X_PH)},
    {"Drive", "WARMTH", HEX(0xff9a35), X_DR, N(X_DR)},
    {"Bitcrush", "LO-FI", HEX(0xffe066), X_CR, N(X_CR)},
    {"EQ", "TONE", HEX(0x9ab0c8), X_EQ, N(X_EQ)},
    {"Compressor", "PUNCH", HEX(0xff6e6e), X_CO, N(X_CO)},
    {"Filter", "SWEEP", HEX(0x3fd8e0), X_FI, N(X_FI)},
};
void fx_defaults(FxSlot* f, int type) {
    memset(f, 0, sizeof *f);
    f->type = type; f->on = 1;
    f->mix = (type == FX_REVERB || type == FX_DELAY) ? 45 : (type == FX_CHORUS || type == FX_PHASER) ? 70 : 127;
    for (int i = 0; i < FXS[type].nparams; i++) f->p[FXS[type].params[i].off] = FXS[type].params[i].def;
}

// ------------------------------------------------------------------ FL DS .fdp plugin files
// "FDPL" ver pad[3] | engine version name[14] author[16] p[44] | wave[256]
static const u8 FDP2GEN[6] = {0, GEN_ELIXIR, GEN_TRIO, GEN_FERRUM, GEN_TWANG, GEN_THUMP};
int fdp_import(const u8* d, int n, Channel* c) {
    if (n < 84 || memcmp(d, "FDPL", 4) || d[4] != 1) return -1;
    const u8* P = d + 8;
    int e = P[0];
    if (e < 1 || e > 5) return -1;
    c->gen = FDP2GEN[e];
    memset(c->p, 0, NPRM);
    memcpy(c->p, P + 32, 44);
    // new parameters that FL DS doesn't have
    if (c->gen == GEN_ELIXIR) { c->p[30] = 25; c->p[31] = 80; }
    if (c->gen == GEN_TRIO) c->p[20] = 25;
    if (c->gen == GEN_FERRUM) c->p[12] = 30;
    char name[15]; memcpy(name, P + 2, 14); name[14] = 0;
    if (name[0]) { strncpy(c->name, name, 23); c->name[23] = 0; }
    if (n >= 340) memcpy(c->wave, d + 84, 256);
    return 0;
}
int fdp_export(const Channel* c, u8* out) {
    static const u8 GEN2FDP[NGEN] = {0, 1, 2, 3, 4, 5, 0};
    if (!GEN2FDP[c->gen]) return -1;
    memset(out, 0, 340);
    memcpy(out, "FDPL", 4); out[4] = 1;
    u8* P = out + 8;
    P[0] = GEN2FDP[c->gen]; P[1] = 1;
    strncpy((char*)P + 2, c->name, 13);
    strcpy((char*)P + 16, "Kordex");
    memcpy(P + 32, c->p, 44);
    memcpy(out + 84, c->wave, 256);
    return 340;
}
