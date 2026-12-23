// Kordex - a loop studio for the PlayStation Vita (and PC).
// Big sibling of FL DS: real-time synths, effects, full piano roll, playlist,
// mixer and themes. Rendering and audio go through SDL2.
#ifndef APP_H
#define APP_H

#include <SDL2/SDL.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stddef.h>

#define APP_NAME    "Kordex"
#define APP_VERSION "1.0"
#define SCREEN_W 960
#define SCREEN_H 544

typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64; typedef int64_t s64;

static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// ================================================================== font
typedef struct { short x, y, w, h, xo, yo; float adv; } Glyph;
typedef struct { int size, asc, desc; Glyph g[95]; } FontDef;
enum { F_SMALL, F_BODY, F_BOLD, F_MED, F_TITLE, F_BIG, F_HUGE, NFONT };
extern const FontDef FONTS[NFONT];
extern const unsigned char FONT_ATLAS[];
extern const int FONT_ATLAS_W, FONT_ATLAS_H;

// ================================================================== gfx (batched SDL_RenderGeometry)
typedef u32 Col;   // 0xAARRGGBB
#define RGB(r, g, b) ((Col)(0xFF000000u | ((r) << 16) | ((g) << 8) | (b)))
#define HEX(h) ((Col)(0xFF000000u | (h)))
Col col_a(Col c, int a);
Col col_mix(Col a, Col b, float t);
Col col_shade(Col c, float amt);   // -1..1
enum { BV_UP = 0, BV_DOWN = 1, BV_LIT = 2, BV_NOGLOW = 4 };
void g_bevel(float x, float y, float w, float h, float r, Col base, int state);
void g_well(float x, float y, float w, float h, float r, Col base);
void g_dome(float cx, float cy, float r, Col base);
void g_radial(float cx, float cy, float r, Col in, Col out);
void gfx_init(SDL_Renderer* r);
void gfx_begin(void);
void gfx_end(void);
void g_clip(float x, float y, float w, float h);
void g_unclip(void);
void g_rect(float x, float y, float w, float h, Col c);
void g_grad(float x, float y, float w, float h, Col top, Col bot);
void g_hgrad(float x, float y, float w, float h, Col left, Col right);
void g_round(float x, float y, float w, float h, float r, Col c);
void g_roundg(float x, float y, float w, float h, float r, Col top, Col bot);
void g_frame(float x, float y, float w, float h, float t, Col c);
void g_rframe(float x, float y, float w, float h, float r, float t, Col c);
void g_line(float x0, float y0, float x1, float y1, float th, Col c);
void g_tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c);
void g_circle(float cx, float cy, float r, Col c);
void g_ring(float cx, float cy, float r, float th, Col c);
void g_arc(float cx, float cy, float r, float th, float a0, float a1, Col c);
void g_shadow(float x, float y, float w, float h, float r, int strength);
float g_text(int font, float x, float y, const char* s, Col c);
float g_textw(int font, const char* s);
void g_textc(int font, float x, float y, float w, const char* s, Col c);
void g_textr(int font, float x, float y, const char* s, Col c);
void g_textfit(int font, float x, float y, float w, const char* s, Col c);
int  font_h(int font);
// icons drawn with primitives
enum { IC_PLAY, IC_STOP, IC_REC, IC_PAUSE, IC_PLUS, IC_MINUS, IC_X, IC_LEFT, IC_RIGHT, IC_UP, IC_DOWN, IC_MENU,
       IC_PENCIL, IC_BRUSH, IC_ERASE, IC_SELECT, IC_METRO, IC_LOOP, IC_UNDO, IC_REDO, IC_SAVE, IC_FOLDER,
       IC_GEAR, IC_PIANO, IC_RACK, IC_PLAYLIST, IC_MIXER, IC_BROWSER, IC_PLUG, IC_WAVE, IC_SPEAKER, IC_MAGNET,
       IC_ZOOMIN, IC_ZOOMOUT, IC_COPY, IC_CHORD, IC_HELP, IC_EXPORT, IC_STAR, IC_DICE, IC_MUTE, IC_PATTERN };
void g_icon(int ic, float cx, float cy, float s, Col c);

// ================================================================== themes
typedef struct {
    const char* name;
    Col bg, bg2, panel, panel2, header, header2, border, text, dim, accent, accent2, sel;
    Col good, warn, bad;
    Col stepA, stepB, stepOn, note, noteText, grid1, grid2, gridLine, gridBeat, gridBar;
    Col keyW, keyB, lcd, lcdText, knob, knobArc, meter1, meter2, meter3;
    Col pat[12];
    float radius;   // corner rounding
} Theme;
extern const Theme THEMES[];
extern const int NTHEMES;
extern const Theme* T;
void theme_set(int i);

// ================================================================== song model
#define PPQ        96
#define STEP_TICKS 24
#define BAR_TICKS  384
#define MAX_CH     32
#define MAX_PAT    99
#define NTRACKS    16
#define NMIX       17      // 0 = master
#define NFX        4
#define NPRM       64
#define MAX_BARS   256

enum { GEN_SAMPLER, GEN_ELIXIR, GEN_TRIO, GEN_FERRUM, GEN_TWANG, GEN_THUMP, GEN_CHIP, NGEN };
enum { FX_NONE, FX_REVERB, FX_DELAY, FX_CHORUS, FX_PHASER, FX_DRIVE, FX_CRUSH, FX_EQ, FX_COMP, FX_FILTER, NFXTYPE };

typedef struct { int pos, len; u8 key, vel, pan, sel; } Note;
typedef struct { Note* n; int count, cap; } NoteList;
typedef struct { char name[24]; u8 color, used; int len; NoteList nl[MAX_CH]; } Pattern;
typedef struct {
    char name[24];
    u8 gen, color, mute, solo, vol, pan, mix;
    s8 pitch;                  // semitones
    u8 p[NPRM];                // generator parameters
    s8 wave[256];              // drawn wavetable (Elixir)
    int sample;                // sampler: sample index
} Channel;
typedef struct { int track, start, len, pat; } Clip;
typedef struct { u8 type, on, mix, pad; u8 p[16]; } FxSlot;
typedef struct { char name[16]; u8 vol, pan, mute, solo; FxSlot fx[NFX]; } MixTrack;
typedef struct { char name[16]; u8 mute, color; } Track;
typedef struct {
    char title[32], author[24];
    float bpm;
    u8 swing, masterVol, curPat, pad;
    int nch;
    Channel ch[MAX_CH];
    Pattern pat[MAX_PAT];
    int nclip, clipCap;
    Clip* clips;
    Track trk[NTRACKS];
    MixTrack mix[NMIX];
    int loopOn, loopStart, loopEnd;
} Song;
extern Song S;

void song_init_empty(void);
void song_free(void);
int  song_new_channel(int gen, const char* name);
void song_delete_channel(int ch);
void song_clone_channel(int ch);
int  song_new_pattern(void);
int  pat_len(int p);                 // ticks
int  song_end_tick(void);
int  note_add(int p, int ch, int pos, int len, int key, int vel);
void note_del(int p, int ch, int idx);
void notes_clear(int p, int ch);
int  clip_add(int track, int start, int pat);
void clip_del(int idx);
int  clip_at(int track, int tick);
void song_lock(void);
void song_unlock(void);
// serialization (projects, undo)
int  song_save_mem(u8** out);
int  song_load_mem(const u8* d, int n);
int  song_save_file(const char* path);
int  song_load_file(const char* path);
void undo_push(const char* what);
int  undo(void);
int  redo(void);
const char* undo_label(void);
// demos
#define NDEMO 3
extern const char* DEMO_NAMES[NDEMO];
void demo_load(int i);

// ================================================================== generators & effects metadata
enum { PF_PCT, PF_RAW, PF_SEMI, PF_BIP, PF_HZ, PF_CHOICE, PF_UNI, PF_LFOHZ, PF_DET, PF_MS, PF_DB, PF_SYNC, PF_KEY };
typedef struct { u8 off, mn, mx, def, fmt, group; const char* label; const char* const* choices; } Param;
typedef struct {
    const char* name; const char* tag; const char* desc; Col color;
    const Param* params; int nparams;
    const char* const* groups; int ngroups;
    int presetBase, npresets;      // into PRESETS[]
} GenInfo;
extern const GenInfo GENS[NGEN];
typedef struct { u8 gen; const char* name; u8 p[NPRM]; } Preset;
extern const Preset PRESETS[];
extern const int NPRESETS;
void gen_defaults(Channel* c, int gen);
void preset_apply(Channel* c, int preset);
typedef struct { const char* name; const char* tag; Col color; const Param* params; int nparams; } FxInfo;
extern const FxInfo FXS[NFXTYPE];
void fx_defaults(FxSlot* f, int type);
int  fdp_import(const u8* data, int size, Channel* c);   // FL DS plugin files
int  fdp_export(const Channel* c, u8* out);

extern const s16 WAVETABLES[6][16][256];
extern const char* const WT_NAMES[6];

// ================================================================== samples
typedef struct { char name[32]; float* data; int len, rate, root, user; } Sample;
#define MAX_SAMPLES 128
extern Sample SAMPLES[MAX_SAMPLES];
extern int NSAMPLES, NBUILTIN_SAMPLES;
void samples_init(void);
int  sample_load_wav(const char* path, const char* name);

// ================================================================== audio engine
#define SR 48000
typedef struct {
    volatile int playing, songMode, recording, metronome, countIn;
    double tick;           // song position (ticks), fractional
    int startTick;         // where play starts
    float cpu;             // audio load 0..1
} Transport;
extern Transport TR;
extern volatile float meterL[NMIX], meterR[NMIX], chMeter[MAX_CH];
extern float SCOPE[512];
extern volatile int scopePos;
void audio_init(void);
void audio_shutdown(void);
void eng_render(float* out, int frames);          // interleaved stereo
void eng_note_on(int ch, int key, int vel);
void eng_note_off(int ch, int key);
void eng_all_off(void);
void eng_preview_sample(int sample);
void eng_channel_changed(int ch);                // params changed: refresh caches
void eng_reset_fx(void);
void transport_play(void);
void transport_stop(void);
void transport_toggle(void);
void transport_set_pos(int tick);
int  export_wav(const char* path, int (*progress)(float));
// dsp
void gen_voice_start(void* v, const Channel* c, int key, int vel);
void fx_process(int mixIdx, int slot, float* L, float* R, int n);
void fx_reset_all(void);

// ================================================================== platform
#ifdef __EMSCRIPTEN__
void web_download(const char* path);
#endif
const char* data_dir(void);                      // ux0:data/kordex or ./data
int  list_dir(const char* sub, const char* ext, char names[][64], int max);
void ensure_dirs(void);
extern int g_isVita;

// ================================================================== settings
typedef struct { int theme, metronomeVol, autosave, showHints, knobSens, latency, firstRun; } Settings;
extern Settings CFG;
void settings_load(void);
void settings_save(void);

// ================================================================== input + UI
typedef struct {
    float x, y;            // pointer
    int down, pressed, released;
    int doubleTap, longPress;
    float dx, dy;          // movement this frame
    float sx, sy;          // where the press started
    u32 pressTime;
    u32 buttons, bPressed, bRepeat;
    float lx, ly, rx, ry;  // analog sticks -1..1
    float wheel;
} Input;
extern Input IN;
enum { B_UP = 1, B_DOWN = 2, B_LEFT = 4, B_RIGHT = 8, B_CROSS = 16, B_CIRCLE = 32, B_SQUARE = 64, B_TRIANGLE = 128,
       B_L = 256, B_R = 512, B_START = 1024, B_SELECT = 2048 };
void app_init(SDL_Renderer* r);
void app_frame(float dt);
int  app_wants_quit(void);
void app_quit_save(void);
#endif
