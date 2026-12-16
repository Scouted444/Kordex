// Internal UI toolkit shared by all views (immediate-mode widgets).
#ifndef UI_H
#define UI_H
#include "app.h"

#define TOP_H 64
#define SIDE_W 210

enum { V_PLAYLIST, V_RACK, V_PIANO, V_MIXER, V_PLUGIN, V_FXEDIT, V_SETTINGS, NVIEW };
typedef struct {
    int view, browser, selCh, mixSel, fxSlot, frame;
    float mx, my, mw, mh;            // main area
    int dirty;
    char projectName[64];
    int recNotes[128];               // recording: note start ticks per key (-1 = off)
} UiState;
extern UiState U;

// input gating (overlays take input before the base layer)
extern int uiInput;                 // 1 if the current layer may react to input
int  hit(float x, float y, float w, float h);          // pressed inside this frame
int  over(float x, float y, float w, float h);         // pointer inside
int  held_in(float x, float y, float w, float h);      // held and started inside
u32  uid(const void* p, int salt);
extern u32 activeId;

// widgets
int  button(float x, float y, float w, float h, const char* label, int on);
int  ibutton(float x, float y, float w, float h, int icon, int on);
int  tbutton(float x, float y, float w, float h, int icon, const char* label, int on);
int  knob(u8* v, int mn, int mx, int def, float cx, float cy, float r, Col acc);
int  knobf(float* v, float mn, float mx, float def, float cx, float cy, float r, Col acc);
int  vfader(u8* v, int mx, float x, float y, float w, float h, Col acc);
int  led(int on, float cx, float cy, float r);
void panel(float x, float y, float w, float h, const char* title);
void lcd(float x, float y, float w, float h, const char* text, const char* label);
void meter(float x, float y, float w, float h, float lvl);
int  choice(float x, float y, float w, float h, const char* const* items, int n, u8* sel);
void fmt_param(int fmt, int v, int mx, const char* const* choices, char* out);
void tooltip(const char* s);

// overlays
int  menu_open(u32 id, float x, float y, const char* const* items, int n);
int  menu_result(u32 id);                        // -1 none, else picked index (once)
void kb_open(const char* title, char* target, int maxlen, int tag);
int  kb_done(int tag);                           // 1 once when Done pressed
void confirm_open(const char* text, int tag);
int  confirm_result(int tag);                    // -1 none, 0 no, 1 yes
void toast(const char* s);
void hint(const char* s);
int  overlay_active(void);

// views
void view_rack(void);
void view_piano(void);
void view_playlist(void);
void view_mixer(void);
void view_plugin(void);
void view_fxedit(void);
void view_settings(void);
void view_browser(float x, float y, float w, float h);
void piano_keys(float x, float y, float w, float h, int ch, int* octave);
int  preset_first(int gen);
int  preset_count(int gen);
void open_plugin(int ch);
void mark_dirty(void);
void do_save(int saveAs);
void do_open_dialog(void);
void do_export(void);
void new_project(void);

// pattern colors
static inline Col patCol(int i) { return T->pat[((i % 12) + 12) % 12]; }
#endif
