// UI core: widgets, overlays (menus, keyboard, dialogs), top bar, frame loop.
#include "ui.h"

UiState U;
Input IN;
Settings CFG = {0, 60, 1, 1, 50, 1, 1};
int uiInput = 1;
u32 activeId;
static char hintText[96], toastText[96];
static int toastT, quitReq;
static u32 lastSave;

u32 uid(const void* p, int salt) { return (u32)(uintptr_t)p * 2654435761u ^ (u32)salt * 40503u; }
int over(float x, float y, float w, float h) { return IN.x >= x && IN.y >= y && IN.x < x + w && IN.y < y + h; }
int hit(float x, float y, float w, float h) { return uiInput && IN.pressed && over(x, y, w, h); }
int held_in(float x, float y, float w, float h) { return uiInput && IN.down && IN.sx >= x && IN.sy >= y && IN.sx < x + w && IN.sy < y + h; }
void hint(const char* s) { strncpy(hintText, s, 95); }
void toast(const char* s) { strncpy(toastText, s, 95); toastT = 150; }
void mark_dirty(void) { U.dirty = 1; }

// ------------------------------------------------------------------ widgets
int button(float x, float y, float w, float h, const char* label, int on) {
    int ho = uiInput && IN.down && over(x, y, w, h);
    g_bevel(x, y, w, h, T->radius + 1, on ? T->accent : T->panel2, (ho ? BV_DOWN : 0) | (on ? BV_LIT : 0));
    if (label) {
        int f = h >= 26 ? F_BOLD : F_SMALL;
        float ty = y + (h - font_h(f)) / 2 + (ho ? 1 : 0);
        Col tc = on ? col_shade(T->accent, -.85f) : T->text;
        if (!ho) g_textc(f, x, ty + 1, w, label, on ? col_a(0xFFFFFF, 70) : col_a(0, 120));   // engraved text
        g_textc(f, x, ty, w, label, tc);
    }
    return hit(x, y, w, h);
}
int ibutton(float x, float y, float w, float h, int icon, int on) {
    int ho = uiInput && IN.down && over(x, y, w, h);
    g_bevel(x, y, w, h, T->radius + 1, on ? T->accent : T->panel2, (ho ? BV_DOWN : 0) | (on ? BV_LIT : 0));
    float oy = ho ? 1 : 0;
    if (!ho) g_icon(icon, x + w / 2, y + h / 2 + 1, h * 0.62f, on ? col_a(0xFFFFFF, 70) : col_a(0, 120));
    g_icon(icon, x + w / 2, y + h / 2 + oy, h * 0.62f, on ? col_shade(T->accent, -.85f) : T->text);
    return hit(x, y, w, h);
}
int tbutton(float x, float y, float w, float h, int icon, const char* label, int on) {
    int ho = uiInput && IN.down && over(x, y, w, h);
    g_bevel(x, y, w, h, T->radius + 1, on ? col_mix(T->panel2, T->accent, .35f) : T->panel2, (ho || on ? BV_DOWN : 0));
    float oy = ho || on ? 1 : 0;
    g_icon(icon, x + 14, y + h / 2 + oy, 16, on ? T->accent : T->text);
    g_text(F_BODY, x + 26, y + (h - font_h(F_BODY)) / 2 + oy, label, on ? T->accent : T->text);
    return hit(x, y, w, h);
}

static float dragAcc;
static void valueTip(float x, float y, const char* s) {
    float w = g_textw(F_BOLD, s) + 14;
    g_round(x - w / 2, y - 30, w, 22, 6, col_a(T->bg2, 240));
    g_rframe(x - w / 2, y - 30, w, 22, 6, 1, T->accent);
    g_textc(F_BOLD, x - w / 2, y - 27, w, s, T->text);
}
int knob(u8* v, int mn, int mx, int def, float cx, float cy, float r, Col acc) {
    u32 id = uid(v, 77);
    int changed = 0;
    if (uiInput && IN.pressed && (IN.x - cx) * (IN.x - cx) + (IN.y - cy) * (IN.y - cy) < (r + 8) * (r + 8)) {
        if (IN.doubleTap) { *v = def; changed = 2; }
        else { activeId = id; dragAcc = *v; }
    }
    if (activeId == id) {
        if (IN.down) {
            float sens = (mx - mn) / (140.f - CFG.knobSens);
            dragAcc = clampf(dragAcc - IN.dy * sens + IN.dx * sens * 0.5f, mn, mx);
            int nv = (int)(dragAcc + 0.5f);
            if (nv != *v) { *v = nv; changed = 1; }
        } else { activeId = 0; changed = 2; }
    }
    float t = (*v - mn) / (float)(mx - mn ? mx - mn : 1);
    float a0 = 2.356f, a1 = 2.356f + 4.712f;
    g_arc(cx, cy, r + 4, 3, a0, a1, col_a(T->border, 200));
    g_arc(cx, cy, r + 4, 3, a0, a0 + (a1 - a0) * t, acc);
    g_dome(cx, cy, r, T->knob);
    float a = a0 + (a1 - a0) * t;
    g_line(cx + cosf(a) * r * .25f, cy + sinf(a) * r * .25f, cx + cosf(a) * r * .85f, cy + sinf(a) * r * .85f, 2.2f, T->text);
    if (activeId == id) { char b[16]; sprintf(b, "%d", *v); valueTip(cx, cy - r, b); }
    if (changed) mark_dirty();
    return changed;
}
int knobf(float* v, float mn, float mx, float def, float cx, float cy, float r, Col acc) {
    u8 tmp = (u8)clampi((int)((*v - mn) / (mx - mn) * 127 + .5f), 0, 127);
    int c = knob(&tmp, 0, 127, (int)((def - mn) / (mx - mn) * 127), cx, cy, r, acc);
    if (c) *v = mn + (mx - mn) * tmp / 127.f;
    return c;
}
int vfader(u8* v, int mx, float x, float y, float w, float h, Col acc) {
    u32 id = uid(v, 91);
    int changed = 0;
    if (uiInput && IN.pressed && over(x - 6, y - 6, w + 12, h + 12)) {
        if (IN.doubleTap) { *v = 100; changed = 2; } else activeId = id;
    }
    if (activeId == id) {
        if (IN.down) { int nv = clampi((int)((y + h - 8 - IN.y) / (h - 16) * mx), 0, mx); if (nv != *v) { *v = nv; changed = 1; } }
        else { activeId = 0; changed = 2; }
    }
    float cx = x + w / 2;
    g_well(cx - 3, y + 4, 6, h - 8, 3, col_shade(T->bg2, -.2f));
    float fy = y + h - 8 - (*v / (float)mx) * (h - 16);
    g_rect(cx - 1, fy, 2, y + h - 4 - fy, col_a(acc, 160));
    g_bevel(cx - w / 2 + 2, fy - 8, w - 4, 16, 3, T->knob, activeId == id ? BV_DOWN : 0);
    g_rect(cx - w / 2 + 4, fy - 1, w - 8, 2, acc);
    if (activeId == id) { char b[16]; sprintf(b, "%d%%", *v); valueTip(cx, fy, b); }
    if (changed) mark_dirty();
    return changed;
}
int led(int on, float cx, float cy, float r) {
    if (on) g_radial(cx, cy, r * 2.2f, col_a(T->good, 90), col_a(T->good, 0));
    g_circle(cx, cy + 1, r + 1.5f, col_a(0xFFFFFF, 30));
    g_circle(cx, cy, r + 1.5f, col_shade(T->bg2, -.55f));
    g_radial(cx, cy, r, on ? col_shade(T->good, .35f) : col_shade(T->good, -.6f), on ? col_shade(T->good, -.15f) : col_shade(T->good, -.85f));
    g_radial(cx - r * .3f, cy - r * .35f, r * .5f, col_a(0xFFFFFF, on ? 200 : 90), col_a(0xFFFFFF, 0));
    return hit(cx - r - 5, cy - r - 5, 2 * r + 10, 2 * r + 10);
}
void panel(float x, float y, float w, float h, const char* title) {
    g_round(x, y, w, h, T->radius, T->panel);
    g_rframe(x, y, w, h, T->radius, 1, T->border);
    if (title) {
        g_roundg(x + 1, y + 1, w - 2, 20, T->radius, col_shade(T->header, .08f), T->header2);
        g_rect(x + 1 + T->radius, y + 1, w - 2 - 2 * T->radius, 1, col_a(0xFFFFFF, 45));
        g_text(F_SMALL, x + 8, y + 4, title, T->dim);
    }
}
void lcd(float x, float y, float w, float h, const char* text, const char* label) {
    g_well(x, y, w, h, 4, T->lcd);
    int f = h >= 34 ? F_TITLE : F_BOLD;
    g_textc(f, x, y + (label ? 3 : (h - font_h(f)) / 2), w, text, T->lcdText);
    if (label) g_textc(F_SMALL, x, y + h - 14, w, label, col_a(T->lcdText, 120));
}
void meter(float x, float y, float w, float h, float lvl) {
    g_rect(x, y, w, h, col_shade(T->bg2, -.4f));
    float db = lvl > 1e-5f ? 20 * log10f(lvl) : -100, t = clampf((db + 48) / 54, 0, 1);
    int segs = (int)(h / 3);
    for (int i = 0; i < segs; i++) {
        float st = (float)i / segs;
        Col c = st < 0.7f ? T->meter1 : st < 0.88f ? T->meter2 : T->meter3;
        if (st > t) c = col_a(c, 40);
        g_rect(x, y + h - (i + 1) * 3, w, 2, c);
    }
}
void fmt_param(int fmt, int v, int mx, const char* const* ch, char* b) {
    static const float LF[8] = {0.5f, 1, 2, 3, 4, 6, 8, 12};
    switch (fmt) {
    case PF_SEMI: sprintf(b, "%+d st", v - 24); break;
    case PF_BIP: sprintf(b, "%+d%%", (v - 64) * 100 / 64); break;
    case PF_HZ: { int hz = (int)(30.f * exp2f(v / 127.f * 9.f)); if (hz >= 1000) sprintf(b, "%d.%dk", hz / 1000, hz % 1000 / 100); else sprintf(b, "%d Hz", hz); break; }
    case PF_CHOICE: strcpy(b, ch ? ch[v] : "?"); break;
    case PF_UNI: sprintf(b, "%d voice%s", v, v > 1 ? "s" : ""); break;
    case PF_LFOHZ: sprintf(b, "%g Hz", LF[v & 7]); break;
    case PF_DET: sprintf(b, "%+d", v - 4); break;
    case PF_DB: sprintf(b, "%+.1f dB", (v - 64) / 64.f * 12); break;
    case PF_PCT: sprintf(b, "%d%%", mx == 127 ? v * 100 / 127 : v); break;
    default: sprintf(b, "%d", v);
    }
}
void tooltip(const char* s) { valueTip(IN.x, IN.y - 10, s); }

// ------------------------------------------------------------------ menus (popup lists)
static u32 menuId, menuDoneId;
static int menuResult = -1, menuN;
static float menuX, menuY;
static u32 menuOpenFrame;   // the tap that opens a menu must not also close it
static u32 overlayOpenFrame = 0xffffffff; // same for dialogs
static const char* const* menuItems;
int menu_open(u32 id, float x, float y, const char* const* items, int n) {
    menuId = id; menuItems = items; menuN = n; menuX = x; menuY = y; menuOpenFrame = U.frame;
    float w = 0; for (int i = 0; i < n; i++) { float tw = g_textw(F_BODY, items[i]); if (tw > w) w = tw; }
    w += 30; float h = n * 26 + 8;
    if (menuX + w > SCREEN_W - 4) menuX = SCREEN_W - 4 - w;
    if (menuY + h > SCREEN_H - 4) menuY = SCREEN_H - 4 - h;
    if (menuY < 2) menuY = 2;
    return 1;
}
int menu_result(u32 id) { if (menuDoneId == id && menuResult >= 0) { int r = menuResult; menuResult = -1; menuDoneId = 0; return r; } return -1; }
static void drawMenu(void) {
    float w = 0; for (int i = 0; i < menuN; i++) { float tw = g_textw(F_BODY, menuItems[i]); if (tw > w) w = tw; }
    w += 30; float h = menuN * 26 + 8;
    int tap = IN.pressed && U.frame != menuOpenFrame;
    g_shadow(menuX, menuY, w, h, 8, 120);
    g_round(menuX, menuY, w, h, 8, T->bg2);
    g_rframe(menuX, menuY, w, h, 8, 1, T->border);
    for (int i = 0; i < menuN; i++) {
        float y = menuY + 4 + i * 26;
        if (!strcmp(menuItems[i], "-")) { g_rect(menuX + 8, y + 12, w - 16, 1, T->border); continue; }
        if (over(menuX, y, w, 26)) g_round(menuX + 4, y, w - 8, 26, 5, col_a(T->accent, 70));
        g_text(F_BODY, menuX + 14, y + 6, menuItems[i], T->text);
        if (tap && over(menuX, y, w, 26)) { menuResult = i; menuDoneId = menuId; menuId = 0; IN.pressed = 0; }
    }
    if (tap && !over(menuX, menuY, w, h)) { menuId = 0; IN.pressed = 0; }
}

// ------------------------------------------------------------------ on-screen keyboard
static int kbOpen, kbTag, kbDoneTag = -1, kbShift = 1, kbMax;
static char kbTitle[48], kbBuf[64];
static char* kbTarget;
void kb_open(const char* title, char* target, int maxlen, int tag) {
    overlayOpenFrame = U.frame;
    kbOpen = 1; kbTag = tag; kbTarget = target; kbMax = maxlen < 63 ? maxlen : 63;
    strncpy(kbTitle, title, 47); strncpy(kbBuf, target, 63); kbBuf[kbMax] = 0; kbShift = 0;
}
int kb_done(int tag) { if (kbDoneTag == tag) { kbDoneTag = -1; return 1; } return 0; }
static void drawKb(void) {
    g_rect(0, 0, SCREEN_W, SCREEN_H, col_a(0, 150));
    float x = 60, y = 90, w = 840, h = 380;
    g_shadow(x, y, w, h, 12, 160);
    g_round(x, y, w, h, 12, T->bg2);
    g_text(F_TITLE, x + 20, y + 14, kbTitle, T->text);
    g_round(x + 20, y + 50, w - 40, 44, 6, T->lcd);
    char shown[80]; snprintf(shown, sizeof shown, "%s%s", kbBuf, (U.frame / 30) & 1 ? "|" : "");
    g_text(F_TITLE, x + 32, y + 60, shown, T->lcdText);
    static const char* rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_.!"};
    float kw = 72, kh = 46;
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < 10; k++) {
            char c = rows[r][k];
            if (kbShift && c >= 'a' && c <= 'z') c -= 32;
            char s[2] = {c, 0};
            float kx = x + 26 + k * (kw + 7), ky = y + 106 + r * (kh + 6);
            if (button(kx, ky, kw, kh, s, 0)) { int l = (int)strlen(kbBuf); if (l < kbMax) { kbBuf[l] = c; kbBuf[l + 1] = 0; } if (kbShift == 1) kbShift = 0; }
        }
    float by = y + 106 + 4 * (kh + 6);
    if (button(x + 26, by, 150, kh, "Shift", kbShift)) kbShift = !kbShift;
    if (button(x + 186, by, 300, kh, "Space", 0)) { int l = (int)strlen(kbBuf); if (l < kbMax) { kbBuf[l] = ' '; kbBuf[l + 1] = 0; } }
    if (button(x + 496, by, 120, kh, "Delete", 0)) { int l = (int)strlen(kbBuf); if (l) kbBuf[l - 1] = 0; }
    if (button(x + 626, by, 90, kh, "Cancel", 0) || (IN.bPressed & B_CIRCLE)) kbOpen = 0;
    if (button(x + 726, by, 88, kh, "Done", 1) || (IN.bPressed & B_START)) {
        if (kbBuf[0]) { strncpy(kbTarget, kbBuf, kbMax); kbTarget[kbMax] = 0; }
        kbOpen = 0; kbDoneTag = kbTag; mark_dirty();
    }
}

// ------------------------------------------------------------------ confirm dialog
static int cfOpen, cfTag, cfRes = -1, cfResTag = -1;
static char cfText[128];
void confirm_open(const char* text, int tag) { overlayOpenFrame = U.frame; cfOpen = 1; cfTag = tag; strncpy(cfText, text, 127); }
int confirm_result(int tag) { if (cfResTag == tag) { cfResTag = -1; return cfRes; } return -1; }
static void drawConfirm(void) {
    g_rect(0, 0, SCREEN_W, SCREEN_H, col_a(0, 140));
    float w = 460, h = 150, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2;
    g_shadow(x, y, w, h, 12, 160);
    g_round(x, y, w, h, 12, T->bg2);
    g_textc(F_MED, x, y + 34, w, cfText, T->text);
    if (button(x + w / 2 - 170, y + 90, 160, 38, "Cancel", 0) || (IN.bPressed & B_CIRCLE)) { cfOpen = 0; cfRes = 0; cfResTag = cfTag; }
    if (button(x + w / 2 + 10, y + 90, 160, 38, "OK", 1) || (IN.bPressed & B_CROSS)) { cfOpen = 0; cfRes = 1; cfResTag = cfTag; }
}

// ------------------------------------------------------------------ file dialog (open project)
static int fdOpen, fdN, fdScroll;
static char fdNames[64][64];
void do_open_dialog(void) { overlayOpenFrame = U.frame; fdN = list_dir("projects", ".kdx", fdNames, 64); fdOpen = 1; fdScroll = 0; }
static void drawFileDialog(void) {
    g_rect(0, 0, SCREEN_W, SCREEN_H, col_a(0, 140));
    float w = 560, h = 420, x = (SCREEN_W - w) / 2, y = 62;
    g_shadow(x, y, w, h, 12, 160);
    g_round(x, y, w, h, 12, T->bg2);
    g_text(F_TITLE, x + 20, y + 14, "Open project", T->text);
    if (ibutton(x + w - 44, y + 12, 30, 30, IC_X, 0) || (IN.bPressed & B_CIRCLE)) fdOpen = 0;
    float ly = y + 56;
    g_text(F_SMALL, x + 20, ly, "DEMO SONGS", T->dim);
    for (int i = 0; i < NDEMO; i++)
        if (button(x + 20 + i * 176, ly + 16, 168, 34, DEMO_NAMES[i], 0)) { undo_push("Open demo"); demo_load(i); strcpy(U.projectName, ""); fdOpen = 0; toast(DEMO_NAMES[i]); }
    ly += 64;
    g_text(F_SMALL, x + 20, ly, "YOUR PROJECTS", T->dim);
    ly += 16;
    if (!fdN) { g_textc(F_BODY, x, ly + 60, w, "No saved projects yet. Use File > Save.", T->dim); return; }
    int rows = 7;
    for (int i = 0; i < rows && fdScroll + i < fdN; i++) {
        int k = fdScroll + i;
        float ry = ly + i * 34;
        if (button(x + 20, ry, w - 90, 30, fdNames[k], 0)) {
            char p[512]; snprintf(p, sizeof p, "%s/projects/%s", data_dir(), fdNames[k]);
            undo_push("Open project");
            if (song_load_file(p) == 0) { strncpy(U.projectName, fdNames[k], 63); char* d = strrchr(U.projectName, '.'); if (d) *d = 0; toast("Project loaded"); U.dirty = 0; }
            else toast("Couldn't open that project");
            fdOpen = 0;
        }
    }
    if (fdN > rows) {
        if (ibutton(x + w - 60, ly, 40, 40, IC_UP, 0)) fdScroll = fdScroll > 0 ? fdScroll - 1 : 0;
        if (ibutton(x + w - 60, ly + 200, 40, 40, IC_DOWN, 0)) fdScroll = fdScroll + rows < fdN ? fdScroll + 1 : fdScroll;
    }
}

// ------------------------------------------------------------------ help overlay
static int helpOpen;
static void drawHelp(void) {
    g_rect(0, 0, SCREEN_W, SCREEN_H, col_a(0, 160));
    float w = 760, h = 470, x = (SCREEN_W - w) / 2, y = 38;
    g_shadow(x, y, w, h, 12, 160);
    g_round(x, y, w, h, 12, T->bg2);
    g_text(F_TITLE, x + 24, y + 16, "Controls", T->text);
    if (ibutton(x + w - 46, y + 14, 32, 32, IC_X, 0) || (IN.bPressed & (B_CIRCLE | B_CROSS))) helpOpen = 0;
    static const char* L[][2] = {
        {"START", "Play / stop"}, {"SELECT", "Pattern / song mode"}, {"L / R", "Previous / next window"}, {"TRIANGLE", "Show / hide the browser"},
        {"SQUARE", "Undo  (hold L for redo)"}, {"CIRCLE", "Close menus and dialogs"}, {"Left stick", "Scroll the current window"}, {"Right stick", "Zoom (piano roll, playlist)"},
        {"D-pad", "Select channel / pattern, nudge"}, {"Touch", "Everything else: tap, drag, double-tap to reset knobs"}, {"Long press", "Context menus (channels, patterns, clips, notes)"}, {"Double tap", "Delete notes, open patterns, reset knobs"},
    };
    for (int i = 0; i < 12; i++) {
        float ry = y + 64 + i * 31;
        g_round(x + 24, ry, 140, 26, 6, T->panel2);
        g_textc(F_BOLD, x + 24, ry + 5, 140, L[i][0], T->accent);
        g_text(F_BODY, x + 180, ry + 5, L[i][1], T->text);
    }
    g_text(F_SMALL, x + 24, y + h - 26, APP_NAME " " APP_VERSION " - fan-made homebrew. All sounds are synthesized from scratch.", T->dim);
}

// ------------------------------------------------------------------ top bar
static u32 fileMenuId = 1, editMenuId = 2, viewMenuId = 3, optMenuId = 4, helpMenuId = 5;
static int exportReq;
void new_project(void) {
    undo_push("New project");
    song_lock(); eng_all_off(); song_init_empty(); song_unlock();
    song_new_channel(GEN_SAMPLER, "Kick");
    song_new_channel(GEN_SAMPLER, "Clap"); S.ch[1].sample = 8;
    song_new_channel(GEN_SAMPLER, "Hat"); S.ch[2].sample = 9;
    song_new_channel(GEN_SAMPLER, "Snare"); S.ch[3].sample = 4;
    song_new_channel(GEN_ELIXIR, "Elixir");
    TR.songMode = 0; S.curPat = 0;
    eng_reset_fx();
    strcpy(U.projectName, ""); U.selCh = 0; U.dirty = 0;
    toast("New project");
}
void do_save(int saveAs) {
    if (saveAs || !U.projectName[0]) {
        if (!U.projectName[0]) strncpy(U.projectName, S.title[0] && strcmp(S.title, "Untitled") ? S.title : "My Song", 63);
        kb_open("Save project as", U.projectName, 40, 900);
        return;
    }
    ensure_dirs();
    char p[512]; snprintf(p, sizeof p, "%s/projects/%s.kdx", data_dir(), U.projectName);
    if (song_save_file(p) == 0) { U.dirty = 0; char b[96]; snprintf(b, sizeof b, "Saved %s", U.projectName); toast(b); }
    else toast("Couldn't save (is the memory card full?)");
}
static int exportProgress(float f) {
    // draw a progress frame (the audio device is locked while exporting)
    (void)f;
    return 1;
}
void do_export(void) { exportReq = 1; }

static void topBar(void) {
    // row 1: menus
    g_grad(0, 0, SCREEN_W, 24, col_shade(T->bg2, .05f), T->bg2);
    // logo
    g_round(6, 4, 16, 16, 4, T->accent);
    for (int i = 0; i < 3; i++) g_rect(9 + i * 4, 15 - (i == 1 ? 8 : 5), 2, i == 1 ? 8 : 5, col_shade(T->accent, -.85f));
    static const char* MN[5] = {"FILE", "EDIT", "VIEW", "OPTIONS", "HELP"};
    float mx = 30;
    for (int i = 0; i < 5; i++) {
        float w = g_textw(F_BOLD, MN[i]) + 16;
        if (over(mx, 0, w, 24) && IN.down && uiInput) g_bevel(mx, 2, w, 20, 4, col_mix(T->header, T->accent, .4f), BV_DOWN);
        g_text(F_BOLD, mx + 8, 5, MN[i], T->text);
        if (hit(mx, 0, w, 24)) {
            static const char* FM[] = {"New project", "Open...", "Save", "Save as...", "-", "Export song to WAV", "-", "Demo: Neon Drive", "Demo: Lo-Fi Sunday", "Demo: Arcade Rush"};
            static const char* EM[] = {"Undo", "Redo", "-", "Rename song", "Rename pattern", "Clone pattern", "Clear pattern"};
            static const char* VM[] = {"Playlist", "Channel rack", "Piano roll", "Mixer", "Plugin", "Browser", "Settings & themes"};
            static const char* OM[] = {"Metronome on/off", "Loop region on/off", "Swing 0%", "Swing 50%", "Tempo 90", "Tempo 120", "Tempo 140", "Tempo 174"};
            static const char* HM[] = {"Controls", "About"};
            if (i == 0) menu_open(fileMenuId, mx, 24, FM, 10);
            if (i == 1) menu_open(editMenuId, mx, 24, EM, 7);
            if (i == 2) menu_open(viewMenuId, mx, 24, VM, 7);
            if (i == 3) menu_open(optMenuId, mx, 24, OM, 8);
            if (i == 4) menu_open(helpMenuId, mx, 24, HM, 2);
        }
        mx += w;
    }
    // hint / toast
    const char* h = toastT > 0 ? toastText : hintText;
    g_textfit(F_BODY, 330, 5, 380, h, toastT > 0 ? T->accent : T->dim);
    char t[80];
    snprintf(t, sizeof t, "%s%s", U.projectName[0] ? U.projectName : S.title, U.dirty ? " *" : "");
    g_textr(F_BOLD, SCREEN_W - 92, 5, t, T->text);
    snprintf(t, sizeof t, "CPU %d%%", (int)(TR.cpu * 100));
    g_well(SCREEN_W - 82, 4, 76, 16, 4, T->lcd);
    g_rect(SCREEN_W - 80, 15, 72 * clampf(TR.cpu, 0, 1), 3, TR.cpu > .8f ? T->bad : T->good);
    g_textc(F_SMALL, SCREEN_W - 82, 4, 76, t, T->lcdText);

    // row 2: toolbar
    g_grad(0, 24, SCREEN_W, TOP_H - 24, col_shade(T->header, .06f), T->header2);
    g_rect(0, 24, SCREEN_W, 1, col_a(0xFFFFFF, 40));
    g_rect(0, TOP_H - 1, SCREEN_W, 1, T->border);
    float y = 28, bh = 32;
    // PAT / SONG
    g_well(8, y, 66, bh, 6, T->lcd);
    g_text(F_BOLD, 16, y + 2, "PAT", TR.songMode ? T->dim : T->accent);
    g_text(F_BOLD, 16, y + 16, "SONG", TR.songMode ? T->accent : T->dim);
    g_circle(62, y + 9, 4, TR.songMode ? col_a(T->good, 50) : T->good);
    g_circle(62, y + 23, 4, TR.songMode ? T->good : col_a(T->good, 50));
    if (hit(8, y, 66, bh) || (IN.bPressed & B_SELECT)) { int p = TR.playing; if (p) transport_stop(); TR.songMode = !TR.songMode; if (p) transport_play(); }
    // transport
    if (ibutton(82, y, 40, bh, TR.playing ? IC_PAUSE : IC_PLAY, TR.playing) || (IN.bPressed & B_START)) transport_toggle();
    if (ibutton(126, y, 40, bh, IC_STOP, 0)) { transport_stop(); transport_set_pos(0); }
    if (ibutton(170, y, 40, bh, IC_REC, TR.recording)) { TR.recording = !TR.recording; toast(TR.recording ? "Recording: play the piano keys (pattern mode)" : "Recording off"); }
    if (TR.recording) g_circle(190, y + bh / 2, 7, T->bad);
    if (ibutton(214, y, 36, bh, IC_METRO, TR.metronome)) TR.metronome = !TR.metronome;
    if (ibutton(254, y, 36, bh, IC_LOOP, S.loopOn)) S.loopOn = !S.loopOn;
    // tempo
    char b[32];
    snprintf(b, sizeof b, "%.1f", S.bpm);
    lcd(298, y - 2, 86, bh + 4, b, "TEMPO");
    static float bpmAcc;
    if (hit(298, y - 2, 86, bh + 4)) { activeId = 0xB9; bpmAcc = S.bpm; }
    if (activeId == 0xB9) { if (IN.down) { bpmAcc = clampf(bpmAcc - IN.dy * 0.25f, 40, 300); S.bpm = roundf(bpmAcc); } else activeId = 0; }
    // tap tempo
    static u32 taps[4]; static int ntap;
    if (button(388, y, 34, bh, "TAP", 0)) {
        u32 now = SDL_GetTicks();
        if (ntap && now - taps[(ntap - 1) & 3] > 2000) ntap = 0;
        taps[ntap & 3] = now; ntap++;
        if (ntap >= 2) { int k = ntap < 4 ? ntap : 4; u32 a = taps[(ntap - k) & 3], z = taps[(ntap - 1) & 3]; S.bpm = clampf(roundf(60000.f * (k - 1) / (z - a)), 40, 300); }
    }
    // time display
    int tk = (int)TR.tick;
    snprintf(b, sizeof b, "%d:%d:%02d", tk / BAR_TICKS + 1, tk % BAR_TICKS / PPQ + 1, tk % PPQ / STEP_TICKS * 25);
    lcd(428, y - 2, 84, bh + 4, b, "BAR:BEAT:T");
    // pattern selector
    g_round(518, y, 172, bh, 6, T->lcd);
    if (ibutton(520, y + 2, 24, bh - 4, IC_LEFT, 0)) { for (int p = S.curPat - 1; p >= 0; p--) if (S.pat[p].used) { S.curPat = p; break; } }
    g_round(548, y + 6, 8, bh - 12, 2, patCol(S.pat[S.curPat].color));
    g_textfit(F_BOLD, 560, y + 8, 98, S.pat[S.curPat].name, T->lcdText);
    if (ibutton(664, y + 2, 24, bh - 4, IC_RIGHT, 0)) {
        int found = 0;
        for (int p = S.curPat + 1; p < MAX_PAT; p++) if (S.pat[p].used) { S.curPat = p; found = 1; break; }
        if (!found) { int p = song_new_pattern(); if (p >= 0) { S.curPat = p; toast("New pattern"); } }
    }
    // master volume + scope
    knob(&S.masterVol, 0, 127, 100, 714, y + bh / 2, 12, T->accent);
    g_round(738, y, 74, bh, 5, T->lcd);
    float sx = 740, smid = y + bh / 2;
    for (int i = 1; i < 70; i++) {
        int a = (scopePos - 140 + i * 2) & 511, c = (scopePos - 142 + i * 2) & 511;
        g_line(sx + i - 1, smid - SCOPE[c] * 14, sx + i, smid - SCOPE[a] * 14, 1.2f, T->lcdText);
    }
    meter(813, y, 4, bh, meterL[0]);
    meter(818, y, 4, bh, meterR[0]);
    // views
    static const int VI[6] = {IC_PLAYLIST, IC_RACK, IC_PIANO, IC_MIXER, IC_BROWSER, IC_GEAR};
    for (int i = 0; i < 6; i++) {
        float x = 828 + i * 22;
        int on = i == 4 ? U.browser : i == 5 ? U.view == V_SETTINGS : (i == 0 ? U.view == V_PLAYLIST : i == 1 ? U.view == V_RACK : i == 2 ? U.view == V_PIANO : U.view == V_MIXER);
        if (ibutton(x, y, 20, bh, VI[i], on)) {
            if (i == 4) U.browser = !U.browser;
            else U.view = i == 0 ? V_PLAYLIST : i == 1 ? V_RACK : i == 2 ? V_PIANO : i == 3 ? V_MIXER : V_SETTINGS;
        }
    }
}

static void handleMenus(void) {
    int r;
    if ((r = menu_result(fileMenuId)) >= 0) {
        if (r == 0) confirm_open("Start a new project? Unsaved changes are lost.", 1);
        else if (r == 1) do_open_dialog();
        else if (r == 2) do_save(0);
        else if (r == 3) do_save(1);
        else if (r == 5) do_export();
        else if (r >= 7) { undo_push("Open demo"); demo_load(r - 7); U.projectName[0] = 0; U.dirty = 0; toast(DEMO_NAMES[r - 7]); }
    }
    if ((r = menu_result(editMenuId)) >= 0) {
        if (r == 0) toast(undo() ? "Undo" : "Nothing to undo");
        else if (r == 1) toast(redo() ? "Redo" : "Nothing to redo");
        else if (r == 3) kb_open("Song title", S.title, 31, 901);
        else if (r == 4) kb_open("Pattern name", S.pat[S.curPat].name, 23, 902);
        else if (r == 5) {
            int p = song_new_pattern();
            if (p >= 0) {
                undo_push("Clone pattern");
                Pattern* A = &S.pat[S.curPat]; Pattern* B = &S.pat[p];
                B->len = A->len; B->color = A->color; snprintf(B->name, 24, "%.18s 2", A->name);
                for (int c = 0; c < S.nch; c++) for (int i = 0; i < A->nl[c].count; i++) { Note* n = &A->nl[c].n[i]; note_add(p, c, n->pos, n->len, n->key, n->vel); }
                S.curPat = p; toast("Pattern cloned");
            }
        } else if (r == 6) { undo_push("Clear pattern"); for (int c = 0; c < S.nch; c++) notes_clear(S.curPat, c); }
    }
    if ((r = menu_result(viewMenuId)) >= 0) {
        static const int MAP[7] = {V_PLAYLIST, V_RACK, V_PIANO, V_MIXER, V_PLUGIN, -1, V_SETTINGS};
        if (r == 5) U.browser = !U.browser; else U.view = MAP[r];
    }
    if ((r = menu_result(optMenuId)) >= 0) {
        if (r == 0) TR.metronome = !TR.metronome;
        else if (r == 1) S.loopOn = !S.loopOn;
        else if (r == 2) S.swing = 0;
        else if (r == 3) S.swing = 64;
        else { static const float BP[4] = {90, 120, 140, 174}; S.bpm = BP[r - 4]; }
    }
    if ((r = menu_result(helpMenuId)) >= 0) {
        if (r == 0) helpOpen = 1, overlayOpenFrame = U.frame;
        else toast(APP_NAME " " APP_VERSION " - a pocket studio by the FL DS project");
    }
    if (confirm_result(1) == 1) new_project();
    if (kb_done(900)) do_save(0);
}

// ------------------------------------------------------------------ frame
int overlay_active(void) { return menuId || kbOpen || cfOpen || fdOpen || helpOpen; }
int app_wants_quit(void) { return quitReq; }
void app_quit_save(void) {
    if (CFG.autosave) { ensure_dirs(); char p[512]; snprintf(p, sizeof p, "%s/autosave.kdx", data_dir()); song_save_file(p); }
    settings_save();
}

void app_init(SDL_Renderer* r) {
    gfx_init(r);
    settings_load();
    theme_set(CFG.theme);
    ensure_dirs();
    samples_init();
    audio_init();
    memset(&U, 0, sizeof U);
    for (int i = 0; i < 128; i++) U.recNotes[i] = -1;
    U.view = V_PLAYLIST;
    U.browser = 1;
    char p[512]; snprintf(p, sizeof p, "%s/autosave.kdx", data_dir());
    song_init_empty();
    if (!(CFG.autosave && !CFG.firstRun && song_load_file(p) == 0)) demo_load(0);
    CFG.firstRun = 0;
    lastSave = SDL_GetTicks();
    hint("Welcome! START plays, touch the windows to edit. HELP > Controls for buttons.");
}

void app_frame(float dt) {
    (void)dt;
    U.frame++;
    if (toastT > 0) toastT--;
    for (int m = 0; m < NMIX; m++) { meterL[m] *= 0.88f; meterR[m] *= 0.88f; }
    for (int c = 0; c < MAX_CH; c++) chMeter[c] *= 0.85f;
    // global buttons
    if (!overlay_active()) {
        if (IN.bPressed & B_L && !(IN.buttons & B_SQUARE)) U.view = (U.view + NVIEW - 1) % NVIEW;
        if (IN.bPressed & B_R) U.view = (U.view + 1) % NVIEW;
        if (U.view == V_FXEDIT && (IN.bPressed & (B_L | B_R))) U.view = IN.bPressed & B_L ? V_PLUGIN : V_SETTINGS;
        if (IN.bPressed & B_TRIANGLE) U.browser = !U.browser;
        if (IN.bPressed & B_SQUARE) toast((IN.buttons & B_L) ? (redo() ? "Redo" : "Nothing to redo") : (undo() ? "Undo" : "Nothing to undo"));
    }
    if (U.selCh >= S.nch) U.selCh = S.nch ? S.nch - 1 : 0;
    // autosave every 2 minutes
    if (CFG.autosave && U.dirty && SDL_GetTicks() - lastSave > 120000) {
        ensure_dirs();
        char p[512]; snprintf(p, sizeof p, "%s/autosave.kdx", data_dir());
        song_save_file(p); lastSave = SDL_GetTicks();
    }

    gfx_begin();
    g_rect(0, 0, SCREEN_W, SCREEN_H, T->bg);
    uiInput = !overlay_active();
    if (!uiInput && IN.pressed && menuId == 0 && !kbOpen && !cfOpen && !fdOpen && !helpOpen) uiInput = 1;
    U.mx = U.browser ? SIDE_W : 0; U.my = TOP_H; U.mw = SCREEN_W - U.mx; U.mh = SCREEN_H - TOP_H;
    int savedPressed = IN.pressed;
    if (!uiInput) IN.pressed = 0;
    switch (U.view) {
    case V_PLAYLIST: view_playlist(); break;
    case V_RACK: view_rack(); break;
    case V_PIANO: view_piano(); break;
    case V_MIXER: view_mixer(); break;
    case V_PLUGIN: view_plugin(); break;
    case V_FXEDIT: view_fxedit(); break;
    default: view_settings(); break;
    }
    if (U.browser) view_browser(0, TOP_H, SIDE_W, SCREEN_H - TOP_H);
    topBar();
    handleMenus();
    IN.pressed = savedPressed;
    if (overlayOpenFrame == U.frame) IN.pressed = 0;
    uiInput = 1;
    if (exportReq) {
        exportReq = 0;
        ensure_dirs();
        char p[512]; snprintf(p, sizeof p, "%s/exports/%s.wav", data_dir(), U.projectName[0] ? U.projectName : S.title);
        transport_stop();
        int r = export_wav(p, exportProgress);
        char b[160]; snprintf(b, sizeof b, r == 0 ? "Exported to %s" : "Export failed", p);
#ifdef __EMSCRIPTEN__
        if (r == 0) { web_download(p); snprintf(b, sizeof b, "Exported - check your downloads"); }
#endif
        toast(b);
    }
    if (menuId) drawMenu();
    if (fdOpen) drawFileDialog();
    if (cfOpen) drawConfirm();
    if (kbOpen) drawKb();
    if (helpOpen) drawHelp();
    if (menuId && (IN.bPressed & B_CIRCLE)) menuId = 0;
    gfx_end();
}
