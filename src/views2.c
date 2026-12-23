// Mixer, plugin editor, effect editor, settings and the browser sidebar.
#include "ui.h"

static void header(const char* title, int icon) {
    g_grad(U.mx, U.my, U.mw, 40, T->header, T->header2);
    g_rect(U.mx, U.my + 39, U.mw, 1, T->border);
    g_icon(icon, U.mx + 18, U.my + 20, 18, T->accent);
    g_text(F_TITLE, U.mx + 34, U.my + 9, title, T->text);
}

// ================================================================== MIXER
static u32 fxMenu = 401, mixMenu = 402;
static int fxMenuSlot;
static const char* FXNAMES[NFXTYPE] = {"(remove)", "Reverb", "Delay", "Chorus", "Phaser", "Drive", "Bitcrush", "EQ", "Compressor", "Filter"};

void view_mixer(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    header("Mixer", IC_MIXER);
    float side = 220, areaW = w - side - 8;
    float sw = areaW / NMIX;
    if (sw > 54) sw = 54;
    float sy = y + 46, sh = h - 52;
    char b[32];
    if (IN.bRepeat & B_LEFT) U.mixSel = (U.mixSel + NMIX - 1) % NMIX;
    if (IN.bRepeat & B_RIGHT) U.mixSel = (U.mixSel + 1) % NMIX;
    for (int m = 0; m < NMIX; m++) {
        MixTrack* M = &S.mix[m];
        float sx = x + 4 + m * sw;
        int sel = m == U.mixSel;
        g_roundg(sx + 1, sy, sw - 2, sh, T->radius, sel ? col_mix(T->panel2, T->accent, .18f) : (m ? T->panel : col_shade(T->panel2, .05f)), col_shade(T->panel, -.15f));
        if (hit(sx + 1, sy, sw - 2, 40)) { U.mixSel = m; if (IN.doubleTap) kb_open("Mixer track name", M->name, 15, 400); }
        sprintf(b, m ? "%d" : "M", m);
        g_textc(F_BOLD, sx, sy + 3, sw, b, sel ? T->accent : T->dim);
        g_textfit(F_SMALL, sx + 3, sy + 20, sw - 6, M->name, T->text);
        // fx dots
        for (int s = 0; s < NFX; s++) g_round(sx + 5 + s * (sw - 10) / 4.f, sy + 36, (sw - 10) / 4.f - 2, 4, 1, M->fx[s].type ? (M->fx[s].on ? FXS[M->fx[s].type].color : T->dim) : col_a(T->border, 160));
        knob(&M->pan, 0, 127, 64, sx + sw / 2, sy + 60, sw > 44 ? 10 : 8, T->accent2);
        float fy = sy + 82, fh = sh - 82 - 58;
        meter(sx + 5, fy, 4, fh, meterL[m]);
        meter(sx + 10, fy, 4, fh, meterR[m]);
        vfader(&M->vol, 127, sx + 16, fy, sw - 20, fh, T->accent);
        sprintf(b, "%d", M->vol);
        g_textc(F_SMALL, sx, fy + fh + 2, sw, b, T->dim);
        if (m) {
            if (button(sx + 3, sy + sh - 40, sw / 2 - 4, 18, "M", M->mute)) { M->mute = !M->mute; mark_dirty(); }
            if (button(sx + sw / 2 + 1, sy + sh - 40, sw / 2 - 4, 18, "S", M->solo)) { M->solo = !M->solo; mark_dirty(); }
        } else if (button(sx + 3, sy + sh - 40, sw - 6, 18, "MUTE", M->mute)) { M->mute = !M->mute; }
        if (sel) g_rect(sx + 4, sy + sh - 16, sw - 8, 3, T->accent);
    }
    // FX panel for the selected track
    float px = x + w - side - 2, pw = side - 2;
    MixTrack* M = &S.mix[U.mixSel];
    panel(px, sy, pw, sh, 0);
    g_textfit(F_TITLE, px + 10, sy + 8, pw - 20, M->name, T->text);
    g_text(F_SMALL, px + 10, sy + 34, U.mixSel ? "INSERT EFFECTS" : "MASTER EFFECTS", T->dim);
    for (int s = 0; s < NFX; s++) {
        FxSlot* F = &M->fx[s];
        float ry = sy + 52 + s * 58;
        if (F->type) g_bevel(px + 8, ry, pw - 16, 52, T->radius + 1, T->panel2, 0);
        else g_well(px + 8, ry, pw - 16, 52, T->radius + 1, col_shade(T->panel, -.1f));
        if (F->type) {
            Col fc = FXS[F->type].color;
            g_round(px + 8, ry, 5, 52, 2, fc);
            if (led(F->on, px + 24, ry + 14, 5)) { F->on = !F->on; mark_dirty(); }
            g_text(F_BOLD, px + 36, ry + 6, FXS[F->type].name, T->text);
            g_text(F_SMALL, px + 36, ry + 22, FXS[F->type].tag, fc);
            knob(&F->mix, 0, 127, 127, px + pw - 66, ry + 26, 11, fc);
            g_textc(F_SMALL, px + pw - 84, ry + 40, 36, "MIX", T->dim);
            if (ibutton(px + pw - 42, ry + 12, 28, 28, IC_PLUG, 0)) { U.fxSlot = s; U.view = V_FXEDIT; }
            if (hit(px + 14, ry + 30, 60, 20)) { fxMenuSlot = s; menu_open(fxMenu, IN.x, IN.y, FXNAMES, NFXTYPE); }
        } else {
            g_textc(F_BODY, px + 8, ry + 17, pw - 16, "+ add effect", T->dim);
            if (hit(px + 8, ry, pw - 16, 52)) { fxMenuSlot = s; menu_open(fxMenu, px + 10, ry + 20, FXNAMES + 1, NFXTYPE - 1); }
        }
    }
    // channels routed here
    float ly = sy + 52 + NFX * 58 + 6;
    g_text(F_SMALL, px + 10, ly, "CHANNELS ROUTED HERE", T->dim);
    int n = 0;
    for (int c = 0; c < S.nch && n < 6; c++) if (S.ch[c].mix == U.mixSel) { g_textfit(F_BODY, px + 14, ly + 14 + n * 17, pw - 24, S.ch[c].name, T->text); n++; }
    if (!n) g_text(F_BODY, px + 14, ly + 14, "(none)", T->dim);
    int r = menu_result(fxMenu);
    if (r >= 0) {
        FxSlot* F = &M->fx[fxMenuSlot];
        int type = F->type ? r : r + 1;
        undo_push("Change effect");
        SDL_LockAudio();
        if (type == 0) memset(F, 0, sizeof *F); else fx_defaults(F, type);
        SDL_UnlockAudio();
        mark_dirty();
    }
    hint("Drag faders and knobs. Tap a strip to select it, add effects on the right. Double-tap a name to rename.");
    (void)mixMenu;
}

// ================================================================== param panels (shared by plugin + fx editors)
typedef struct { float x, y, w, h; } Rc;
static void envGraph(float x, float y, float w, float h, int a, int d, int s, int rel, Col c) {
    g_round(x, y, w, h, 4, T->lcd);
    float ax = x + 4 + a / 127.f * w * .22f, dx = ax + 4 + d / 127.f * w * .25f, sx = x + w * .72f, rx = sx + 4 + rel / 127.f * w * .24f;
    float top = y + 5, bot = y + h - 5, sy = bot - s / 127.f * (bot - top);
    g_line(x + 4, bot, ax, top, 2, c);
    float py = top;
    for (int i = 1; i <= 10; i++) { float u = 1 - i / 10.f; float yy = sy - (sy - top) * u * u * u; g_line(ax + (i - 1) * (dx - ax) / 10, py, ax + i * (dx - ax) / 10, yy, 2, c); py = yy; }
    g_line(dx, sy, sx, sy, 2, c);
    g_line(sx, sy, fminf(rx, x + w - 4), bot, 2, col_a(c, 150));
}
static void filterGraph(float x, float y, float w, float h, int type, int cut, int res, Col c) {
    g_round(x, y, w, h, 4, T->lcd);
    float fc = 30.f * exp2f(cut / 127.f * 9.f), k = 2.f - 1.95f * (res / 127.f), py = 0;
    for (int i = 0; i < (int)w - 8; i++) {
        float f = 20.f * exp2f(i * 10.f / (w - 8)), wv = f / fc;
        float den = sqrtf((1 - wv * wv) * (1 - wv * wv) + (wv * k) * (wv * k));
        float m = type == 0 ? 1 / den : type == 1 ? wv * k / den : wv * wv / den;
        float yy = clampf(y + h * .4f - 20 * log10f(m + 1e-6f) * h * .025f, y + 3, y + h - 3);
        if (i) g_line(x + 3 + i, py, x + 4 + i, yy, 2, c);
        py = yy;
    }
}
static void paramPanels(u8* p, const Param* P, int np, const char* const* groups, int ng, Col acc, float x, float y, float w, float h, float* scroll, int gen) {
    // flow layout: one panel per group
    float cx = x, cy = y - *scroll, rowH = 112, maxY = 0;
    g_clip(x, y, w, h);
    char b[40];
    for (int g = 0; g < ng; g++) {
        int n = 0;
        for (int i = 0; i < np; i++) if (P[i].group == g) n++;
        if (!n) continue;
        int extra = 0;
        if (strstr(groups[g], "ENV") || !strcmp(groups[g], "AMP") || !strcmp(groups[g], "ENVELOPE")) extra = 120;
        if (!strcmp(groups[g], "FILTER")) extra = 120;
        float pw = 16 + n * 62 + extra;
        if (cx + pw > x + w && cx > x) { cx = x; cy += rowH + 8; }
        panel(cx, cy, pw, rowH, groups[g]);
        int k = 0;
        int a = -1, d = -1, s = -1, rel = -1, ft = 0, cut = -1, res = 0;
        for (int i = 0; i < np; i++) {
            if (P[i].group != g) continue;
            const Param* q = &P[i];
            float kx = cx + 16 + 31 + k * 62, ky = cy + 52;
            u8* v = &p[q->off];
            if (q->fmt == PF_CHOICE) {
                g_round(kx - 28, ky - 14, 56, 28, 5, T->lcd);
                g_textfit(F_SMALL, kx - 24, ky - 6, 50, q->choices[*v], acc);
                if (hit(kx - 28, ky - 14, 56, 28)) { *v = *v >= q->mx ? q->mn : *v + 1; eng_channel_changed(U.selCh); mark_dirty(); }
            } else if (knob(v, q->mn, q->mx, q->def, kx, ky, 17, acc) == 2 && gen == GEN_ELIXIR) eng_channel_changed(U.selCh);
            { float lw = g_textw(F_SMALL, q->label); g_textfit(F_SMALL, kx - (lw < 60 ? lw / 2 : 30), cy + 76, 60, q->label, T->dim); }
            fmt_param(q->fmt, *v, q->mx, q->choices, b);
            g_textc(F_BODY, kx - 31, cy + 90, 62, b, T->text);
            if (!strcmp(q->label, "ATK")) a = *v; else if (!strcmp(q->label, "DEC")) d = *v; else if (!strcmp(q->label, "SUS")) s = *v; else if (!strcmp(q->label, "REL")) rel = *v;
            if (!strcmp(q->label, "TYPE")) ft = *v; else if (!strcmp(q->label, "CUTOFF")) cut = *v; else if (!strcmp(q->label, "RES")) res = *v;
            k++;
        }
        if (extra && cut >= 0) filterGraph(cx + 16 + n * 62, cy + 28, extra - 12, rowH - 38, ft, cut, res, acc);
        else if (extra && a >= 0) envGraph(cx + 16 + n * 62, cy + 28, extra - 12, rowH - 38, a, d < 0 ? 40 : d, s < 0 ? 0 : s, rel < 0 ? 20 : rel, acc);
        cx += pw + 8;
        if (cy + rowH > maxY) maxY = cy + rowH;
    }
    g_unclip();
    float content = maxY + *scroll - y;
    if (content > h) {
        float bh = h * h / content, by = y + *scroll / content * h;
        g_round(x + w - 5, by, 4, bh, 2, T->dim);
        if (uiInput && IN.down && held_in(x + w - 20, y, 20, h)) *scroll = clampf((IN.y - y - bh / 2) / h * content, 0, content - h);
    }
    *scroll = clampf(*scroll + IN.ly * 6, 0, content > h ? content - h : 0);
}

// ---- playable keyboard (used by the plugin editor)
void piano_keys(float x, float y, float w, float h, int ch, int* oct) {
    static const int WH[7] = {0, 2, 4, 5, 7, 9, 11};
    static int held = -1;
    int nW = 15;
    float kw = w / nW;
    int base = *oct * 12;
    for (int i = 0; i < nW; i++) {
        int key = base + (i / 7) * 12 + (i == 14 ? 12 : WH[i % 7]);
        g_roundg(x + i * kw + 1, y, kw - 2, h, 3, held == key ? T->accent : T->keyW, held == key ? T->accent : col_shade(T->keyW, -.1f));
        if (key % 12 == 0) { char b[8]; sprintf(b, "C%d", key / 12); g_textc(F_SMALL, x + i * kw, y + h - 16, kw, b, col_a(T->keyB, 160)); }
    }
    for (int i = 0; i < 14; i++) {
        if (i % 7 == 2 || i % 7 == 6) continue;
        int key = base + (i / 7) * 12 + WH[i % 7] + 1;
        g_round(x + i * kw + kw * .68f, y, kw * .64f, h * .6f, 3, held == key ? T->accent : T->keyB);
    }
    if (uiInput && IN.down && held_in(x, y, w, h) && over(x, y, w, h)) {
        int i = clampi((int)((IN.x - x) / kw), 0, nW - 1), key = base + (i / 7) * 12 + (i == 14 ? 12 : WH[i % 7]);
        float rel = IN.x - x - i * kw;
        if (IN.y < y + h * .6f) {
            if (rel > kw * .68f && i % 7 != 2 && i % 7 != 6 && i < 14) key++;
            else if (rel < kw * .32f && i % 7 != 0 && i % 7 != 3 && i > 0) key--;
        }
        if (key != held) { if (held >= 0) eng_note_off(ch, held); eng_note_on(ch, key, 105); held = key; }
    } else if (held >= 0) { eng_note_off(ch, held); held = -1; }
}

// ================================================================== PLUGIN EDITOR
static float plugScroll;
static int plugOct = 4, drawMode, lastDrawI = -1, lastDrawV;
static u32 presetMenu = 501, genChangeMenu = 502, importMenu = 503, smpMenu = 504;
static char fdpNames[48][64];
static int fdpN;
static const char* presetNames[64];
static int presetIdx[64];

static void wavetable3D(float x, float y, float w, float h, int ch, int table, int pos, Col c) {
    g_round(x, y, w, h, 6, T->lcd);
    float amp = h * .16f, ww = w - 64;
    int fpos = pos * 15 * 256 / 127, cur = fpos >> 8;
    for (int f = 0; f < 16; f++) {
        float ox = x + 8 + f * 3.4f, oy = y + h - amp - 8 - f * (h - 2 * amp - 16) / 15;
        Col lc = f == cur ? c : col_a(c, 60 + f * 5);
        float py = 0;
        for (int i = 0; i <= 48; i++) {
            int j = i * 255 / 48;
            float v = table >= 6 ? S.ch[ch].wave[j] / 127.f : WAVETABLES[table][f][j] / 32767.f;
            if (table >= 6) { int k = (15 - f) * 2; float a2 = 0; for (int d = -k; d <= k; d++) a2 += S.ch[ch].wave[(j + d) & 255]; v = a2 / (2 * k + 1) / 127.f; }
            float yy = oy - v * amp;
            if (i) g_line(ox + (i - 1) * ww / 48, py, ox + i * ww / 48, yy, f == cur ? 2.2f : 1, lc);
            py = yy;
        }
    }
}

static void sampleView(float x, float y, float w, float h, int si, Col c) {
    g_round(x, y, w, h, 6, T->lcd);
    if (si < 0 || si >= NSAMPLES) return;
    Sample* s = &SAMPLES[si];
    float mid = y + h / 2;
    for (int i = 0; i < (int)w - 8; i++) {
        int a = (int)((long)i * s->len / (w - 8)), b = (int)((long)(i + 1) * s->len / (w - 8));
        float mn = 0, mx = 0;
        for (int k = a; k < b; k += 2) { if (s->data[k] < mn) mn = s->data[k]; if (s->data[k] > mx) mx = s->data[k]; }
        g_rect(x + 4 + i, mid - mx * h * .45f, 1, (mx - mn) * h * .45f + 1, c);
    }
    char b[64]; snprintf(b, sizeof b, "%s  -  %.2f s  %s", s->name, (float)s->len / s->rate, s->user ? "(your sample)" : "(built-in)");
    g_text(F_SMALL, x + 8, y + 4, b, T->lcdText);
}

void view_plugin(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    if (!S.nch) { header("Plugin", IC_PLUG); g_textc(F_MED, x, y + h / 2, w, "Add a channel first", T->dim); return; }
    int ch = U.selCh;
    Channel* C = &S.ch[ch];
    const GenInfo* G = &GENS[C->gen];
    Col acc = G->color;
    // header
    g_grad(x, y, w, 48, col_mix(T->header, acc, .15f), T->header2);
    g_rect(x, y + 47, w, 1, T->border);
    g_round(x + 8, y + 8, 32, 32, 8, acc);
    g_icon(IC_WAVE, x + 24, y + 24, 20, col_shade(acc, -.8f));
    g_text(F_TITLE, x + 48, y + 5, G->name, acc);
    g_text(F_SMALL, x + 48, y + 28, G->tag, T->dim);
    float hx = x + 150;
    if (ibutton(hx, y + 10, 26, 28, IC_LEFT, 0)) U.selCh = (ch + S.nch - 1) % S.nch;
    g_round(hx + 28, y + 10, 140, 28, 5, T->lcd);
    g_textfit(F_BOLD, hx + 34, y + 16, 128, C->name, T->lcdText);
    if (hit(hx + 28, y + 10, 140, 28)) kb_open("Channel name", C->name, 23, 500);
    if (ibutton(hx + 170, y + 10, 26, 28, IC_RIGHT, 0)) U.selCh = (ch + 1) % S.nch;
    // presets
    int np = 0;
    for (int i = 0; i < NPRESETS && np < 64; i++) if (PRESETS[i].gen == C->gen) { presetNames[np] = PRESETS[i].name; presetIdx[np++] = i; }
    if (button(hx + 206, y + 10, 120, 28, "Presets", 0)) menu_open(presetMenu, hx + 206, y + 40, presetNames, np);
    if (button(hx + 330, y + 10, 92, 28, "Instrument", 0)) {
        static const char* GN[NGEN] = {"Sampler", "Elixir", "Trio", "Ferrum", "Twang", "Thump", "Chip"};
        menu_open(genChangeMenu, hx + 330, y + 40, GN, NGEN);
    }
    if (button(x + w - 170, y + 10, 78, 28, "Import", 0)) {
        fdpN = list_dir("plugins", ".fdp", fdpNames, 48);
        if (!fdpN) toast("Put FL DS .fdp plugin files in the plugins folder");
        else { static const char* ptr[48]; for (int i = 0; i < fdpN; i++) ptr[i] = fdpNames[i]; menu_open(importMenu, x + w - 260, y + 40, ptr, fdpN); }
    }
    if (button(x + w - 88, y + 10, 80, 28, "Export", 0)) {
        u8 buf[340];
        if (fdp_export(C, buf) < 0) toast("This instrument can't be exported to FL DS");
        else {
            ensure_dirs();
            char p[512]; snprintf(p, sizeof p, "%s/plugins/%s.fdp", data_dir(), C->name);
            FILE* f = fopen(p, "wb");
            if (f) { fwrite(buf, 1, 340, f); fclose(f); toast("Saved as an FL DS plugin (.fdp)"); } else toast("Couldn't save");
        }
    }
    int r;
    if ((r = menu_result(presetMenu)) >= 0) { undo_push("Preset"); preset_apply(C, presetIdx[r]); eng_channel_changed(ch); eng_note_on(ch, 60, 100); eng_note_off(ch, 60); mark_dirty(); }
    if ((r = menu_result(genChangeMenu)) >= 0) { undo_push("Change instrument"); SDL_LockAudio(); gen_defaults(C, r); SDL_UnlockAudio(); eng_channel_changed(ch); mark_dirty(); }
    if ((r = menu_result(importMenu)) >= 0) {
        char p[512]; snprintf(p, sizeof p, "%s/plugins/%s", data_dir(), fdpNames[r]);
        FILE* f = fopen(p, "rb");
        if (f) {
            u8 buf[400]; int n = (int)fread(buf, 1, sizeof buf, f); fclose(f);
            undo_push("Import plugin");
            SDL_LockAudio(); int ok = fdp_import(buf, n, C); SDL_UnlockAudio();
            if (ok == 0) { eng_channel_changed(ch); toast("FL DS plugin imported"); mark_dirty(); } else toast("Not a valid FL DS plugin");
        }
    }
    // special top section
    float by = y + 56, keysH = 74, bodyH = h - 56 - keysH - 12;
    if (C->gen == GEN_ELIXIR) {
        float vh = 92;
        for (int o = 0; o < 2; o++) {
            float vx = x + 8 + o * ((w - 24) / 3 + 4), vw = (w - 24) / 3;
            int tab = o ? C->p[7] : C->p[0], pos = o ? C->p[8] : C->p[1];
            wavetable3D(vx, by, vw, vh, ch, tab, pos, o && !C->p[6] ? T->dim : acc);
            g_text(F_SMALL, vx + 6, by + 4, o ? "OSC B" : "OSC A", T->lcdText);
        }
        float dx = x + 8 + 2 * ((w - 24) / 3 + 4), dw = (w - 24) / 3;
        g_round(dx, by, dw, vh, 6, T->lcd);
        g_text(F_SMALL, dx + 6, by + 4, "DRAW YOUR WAVE", T->lcdText);
        g_rect(dx + 4, by + vh / 2, dw - 8, 1, col_a(T->lcdText, 50));
        float py = 0;
        for (int i = 0; i < 256; i += 2) {
            float px = dx + 4 + i * (dw - 8) / 256, yy = by + vh / 2 - C->wave[i] / 127.f * (vh / 2 - 10);
            if (i) g_line(px - 2 * (dw - 8) / 256, py, px, yy, 2, acc);
            py = yy;
        }
        if (uiInput && IN.down && held_in(dx, by, dw, vh)) {
            if (IN.pressed) { undo_push("Draw wave"); lastDrawI = -1; }
            int i = clampi((int)((IN.x - dx - 4) / (dw - 8) * 256), 0, 255), v = clampi((int)((by + vh / 2 - IN.y) / (vh / 2 - 10) * 127), -127, 127);
            if (lastDrawI >= 0) { int a = lastDrawI < i ? lastDrawI : i, b2 = lastDrawI < i ? i : lastDrawI; for (int k = a; k <= b2; k++) C->wave[k] = (s8)(b2 == a ? v : (lastDrawI < i ? lastDrawV + (v - lastDrawV) * (k - a) / (b2 - a) : v + (lastDrawV - v) * (k - a) / (b2 - a))); }
            else C->wave[i] = (s8)v;
            lastDrawI = i; lastDrawV = v; drawMode = 1;
        } else if (drawMode) {
            drawMode = 0;
            if (C->p[0] < 6 && !(C->p[6] && C->p[7] >= 6)) { C->p[0] = 6; toast("OSC A now plays your drawing"); }
            eng_channel_changed(ch); mark_dirty();
            eng_note_on(ch, 60, 100); eng_note_off(ch, 60);
        }
        by += vh + 8; bodyH -= vh + 8;
    } else if (C->gen == GEN_SAMPLER) {
        float vh = 80;
        sampleView(x + 8, by, w - 120, vh, C->sample, acc);
        if (button(x + w - 106, by, 98, 36, "Choose...", 0)) {
            static const char* SN[MAX_SAMPLES];
            for (int i = 0; i < NSAMPLES; i++) SN[i] = SAMPLES[i].name;
            menu_open(smpMenu, x + w - 300, by, SN, NSAMPLES > 18 ? 18 : NSAMPLES);
        }
        if (ibutton(x + w - 106, by + 42, 47, 36, IC_LEFT, 0)) { C->sample = (C->sample + NSAMPLES - 1) % NSAMPLES; eng_note_on(ch, 60, 100); eng_note_off(ch, 60); mark_dirty(); }
        if (ibutton(x + w - 55, by + 42, 47, 36, IC_RIGHT, 0)) { C->sample = (C->sample + 1) % NSAMPLES; eng_note_on(ch, 60, 100); eng_note_off(ch, 60); mark_dirty(); }
        if ((r = menu_result(smpMenu)) >= 0) { C->sample = r; eng_note_on(ch, 60, 100); eng_note_off(ch, 60); mark_dirty(); }
        by += vh + 8; bodyH -= vh + 8;
    }
    // knobs
    u8 before[NPRM]; memcpy(before, C->p, NPRM);
    paramPanels(C->p, G->params, G->nparams, G->groups, G->ngroups, acc, x + 8, by, w - 16, bodyH, &plugScroll, C->gen);
    if (memcmp(before, C->p, NPRM)) mark_dirty();
    // keyboard
    float ky = y + h - keysH - 4;
    if (ibutton(x + 8, ky, 30, keysH, IC_LEFT, 0)) plugOct = plugOct > 1 ? plugOct - 1 : 1;
    if (ibutton(x + w - 38, ky, 30, keysH, IC_RIGHT, 0)) plugOct = plugOct < 8 ? plugOct + 1 : 8;
    piano_keys(x + 42, ky, w - 84, keysH, ch, &plugOct);
    hint(C->gen == GEN_ELIXIR ? "Drag knobs (double-tap resets). Draw in the box to make your own wavetable. Play the keys below." : "Drag knobs (double-tap resets). Play the keys below. Presets and FL DS plugins at the top.");
}

// ================================================================== EFFECT EDITOR
static float fxScroll;
void view_fxedit(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    MixTrack* M = &S.mix[U.mixSel];
    FxSlot* F = &M->fx[U.fxSlot & 3];
    if (!F->type) { U.view = V_MIXER; return; }
    const FxInfo* I = &FXS[F->type];
    g_grad(x, y, w, 48, col_mix(T->header, I->color, .15f), T->header2);
    g_rect(x, y + 47, w, 1, T->border);
    if (ibutton(x + 8, y + 9, 30, 30, IC_LEFT, 0)) U.view = V_MIXER;
    g_text(F_TITLE, x + 48, y + 5, I->name, I->color);
    char b[64]; snprintf(b, sizeof b, "%s - slot %d", M->name, U.fxSlot + 1);
    g_text(F_SMALL, x + 48, y + 28, b, T->dim);
    if (button(x + w - 200, y + 10, 90, 28, F->on ? "ON" : "BYPASSED", F->on)) F->on = !F->on;
    g_text(F_SMALL, x + w - 100, y + 18, "MIX", T->dim);
    knob(&F->mix, 0, 127, 127, x + w - 50, y + 24, 14, I->color);
    // visual
    float vy = y + 58, vh = 140;
    g_round(x + 8, vy, w - 16, vh, 8, T->lcd);
    u8* p = F->p;
    float vx = x + 16, vw = w - 32;
    if (F->type == FX_EQ) {
        float py = 0;
        for (int i = 0; i < (int)vw; i++) {
            float f = 20 * exp2f(i * 10.f / vw), db = 0;
            db += (p[0] - 64) / 64.f * 12 / (1 + powf(f / 180, 2));
            db += (p[1] - 64) / 64.f * 12 * expf(-powf(log2f(f / 1200), 2) * 1.5f);
            db += (p[2] - 64) / 64.f * 12 / (1 + powf(5000 / f, 2));
            float yy = vy + vh / 2 - db / 14 * (vh / 2 - 10);
            if (i) g_line(vx + i - 1, py, vx + i, yy, 2.5f, I->color);
            py = yy;
        }
        g_rect(vx, vy + vh / 2, vw, 1, col_a(T->lcdText, 40));
    } else if (F->type == FX_FILTER) filterGraph(x + 8, vy, w - 16, vh, p[0], p[1], p[2], I->color);
    else if (F->type == FX_DELAY) {
        static const float DB[8] = {0.125f, 0.25f, 0.375f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};
        float g = 1;
        for (int k = 0; k < 12 && g > 0.02f; k++) {
            float tx = vx + 10 + k * DB[p[0] & 7] * vw / 4;
            if (tx > vx + vw) break;
            g_rect(tx, vy + vh - 12 - g * (vh - 30), 6, g * (vh - 30), (p[2] && (k & 1)) ? T->accent2 : I->color);
            g *= p[1] / 127.f * 0.9f;
        }
    } else if (F->type == FX_COMP) {
        float th = p[0] / 127.f, ratio = 1 + p[1] / 127.f * 19, py = 0;
        for (int i = 0; i < (int)vw; i++) { float in = i / vw, out = in < th ? in : th + (in - th) / ratio; float yy = vy + vh - 10 - out * (vh - 20); if (i) g_line(vx + i - 1, py, vx + i, yy, 2.5f, I->color); py = yy; }
    } else {
        // live output scope
        float py = 0, mid = vy + vh / 2;
        for (int i = 0; i < (int)vw; i += 2) { int a = (scopePos - 512 + i * 512 / (int)vw) & 511; float yy = mid - SCOPE[a] * (vh / 2 - 8); if (i) g_line(vx + i - 2, py, vx + i, yy, 2, I->color); py = yy; }
    }
    g_text(F_SMALL, x + 16, vy + 6, I->tag, T->lcdText);
    static const char* GR[1] = {"SETTINGS"};
    paramPanels(p, I->params, I->nparams, GR, 1, I->color, x + 8, vy + vh + 10, w - 16, h - vh - 80, &fxScroll, -1);
    hint("Tweak the effect while the song plays. MIX blends it with the dry sound.");
}

// ================================================================== SETTINGS
void view_settings(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    header("Settings & themes", IC_GEAR);
    float cy = y + 50;
    g_text(F_BOLD, x + 12, cy, "THEME", T->dim);
    cy += 20;
    int cols = (int)((w - 16) / 150);
    if (cols > 6) cols = 6;
    float cw = (w - 16 - (cols - 1) * 8) / cols, chh = 62;
    for (int i = 0; i < NTHEMES; i++) {
        const Theme* th = &THEMES[i];
        float tx = x + 8 + (i % cols) * (cw + 8), ty = cy + (i / cols) * (chh + 8);
        g_bevel(tx, ty, cw, chh, th->radius + 1, th->bg, CFG.theme == i ? BV_DOWN : 0);
        g_roundg(tx + 1, ty + 1, cw - 2, 18, th->radius, col_shade(th->header, .1f), th->header);
        g_text(F_BOLD, tx + 8, ty + 2, th->name, th->text);
        for (int k = 0; k < 6; k++) g_round(tx + 8 + k * 14, ty + 24, 10, 16, 2, (k & 1) ? th->stepB : th->stepA);
        g_round(tx + 8 + 2 * 14, ty + 24, 10, 16, 2, th->stepOn);
        g_round(tx + cw - 60, ty + 24, 50, 7, 3, th->note);
        g_round(tx + cw - 44, ty + 34, 34, 7, 3, th->note);
        for (int k = 0; k < 6; k++) g_round(tx + 8 + k * ((cw - 16) / 6), ty + 46, (cw - 16) / 6 - 3, 10, 3, th->pat[k]);
        g_round(tx + cw - 24, ty + 4, 16, 10, 3, th->accent);
        if (CFG.theme == i) g_rframe(tx - 2, ty - 2, cw + 4, chh + 4, th->radius + 2, 3, T->accent);
        if (hit(tx, ty, cw, chh)) { CFG.theme = i; theme_set(i); settings_save(); }
    }
    cy += ((NTHEMES + cols - 1) / cols) * (chh + 8) + 8;
    panel(x + 8, cy, w / 2 - 12, h - (cy - y) - 8, "AUDIO & PLAYBACK");
    float lx = x + 18, ly = cy + 28, pw2 = w / 2 - 12;
    g_text(F_BODY, lx, ly + 5, "Audio buffer", T->text);
#ifdef __vita__
    static const char* LAT[3] = {"1024", "2048", "4096"};
#else
    static const char* LAT[3] = {"512", "1024", "2048"};
#endif
    for (int i = 0; i < 3; i++) if (button(lx + 104 + i * 52, ly, 48, 26, LAT[i], CFG.latency == i)) { CFG.latency = i; settings_save(); toast("Restart the app to apply the new buffer size"); }
    ly += 34;
    g_text(F_BODY, lx, ly + 4, "Metronome", T->text);
    u8 mv = (u8)CFG.metronomeVol;
    if (knob(&mv, 0, 100, 60, lx + 112, ly + 10, 11, T->accent)) { CFG.metronomeVol = mv; }
    g_text(F_BODY, lx + 140, ly + 4, "Knobs", T->text);
    u8 ks = (u8)CFG.knobSens;
    if (knob(&ks, 0, 100, 50, lx + 200, ly + 10, 11, T->accent2) == 2) { CFG.knobSens = ks; settings_save(); }
    ly += 32;
    if (button(lx, ly, pw2 / 2 - 16, 26, CFG.autosave ? "Autosave: on" : "Autosave: off", CFG.autosave)) { CFG.autosave = !CFG.autosave; settings_save(); }
    if (button(lx + pw2 / 2 - 10, ly, pw2 / 2 - 16, 26, CFG.showHints ? "Hints: on" : "Hints: off", CFG.showHints)) { CFG.showHints = !CFG.showHints; settings_save(); }
    float rx = x + w / 2 + 4;
    panel(rx, cy, w / 2 - 12, h - (cy - y) - 8, "ABOUT");
    float ay = cy + 30;
    float aw = w / 2 - 36;
    g_text(F_MED, rx + 12, ay - 2, APP_NAME " " APP_VERSION, T->accent);
    g_textfit(F_SMALL, rx + 12, ay + 20, aw, "Big sibling of FL DS. 7 instruments, 9 effects,", T->text);
    g_textfit(F_SMALL, rx + 12, ay + 34, aw, "12 themes - every sound is made from scratch.", T->text);
    char b[160]; snprintf(b, sizeof b, "Files: %s", data_dir());
    g_textfit(F_SMALL, rx + 12, ay + 52, aw, b, T->dim);
    g_textfit(F_SMALL, rx + 12, ay + 66, aw, "projects  exports  samples (WAVs)  plugins (.fdp)", T->dim);
    g_textfit(F_SMALL, rx + 12, ay + 80, aw, "Font: Inter (SIL Open Font License)", T->dim);
    hint("Pick a theme - it changes every color in the app. Settings are saved automatically.");
}

// ================================================================== BROWSER
static int brSec = 1;
static float brScroll;
static char projNames[64][64], brFdp[48][64];
static int projN = -1, brFdpN = -1;
static const char* SECN[8] = {"Channels", "Instruments", "Presets", "Sample kit", "Your samples", "Effects", "Projects & demos", "FL DS plugins"};

static int item(float x, float y, float w, const char* label, Col dot, int sel, int plus) {
    int on = sel || (uiInput && IN.down && over(x, y, w, 24));
    if (on) g_round(x + 2, y, w - 4, 24, 4, col_a(T->accent, sel ? 60 : 30));
    g_circle(x + 12, y + 12, 4, dot);
    g_textfit(F_BODY, x + 22, y + 5, w - (plus ? 52 : 28), label, T->text);
    if (plus) { g_bevel(x + w - 28, y + 3, 22, 18, 4, T->panel2, uiInput && IN.down && over(x + w - 30, y, 30, 24) ? BV_DOWN : 0); g_icon(IC_PLUS, x + w - 17, y + 12, 12, T->accent); if (hit(x + w - 30, y, 30, 24)) return 2; }
    return hit(x, y, w - (plus ? 30 : 0), 24) ? 1 : 0;
}

void view_browser(float x, float y, float w, float h) {
    g_rect(x, y, w, h, T->bg2);
    g_rect(x + w - 1, y, 1, h, T->border);
    float cy = y + 6;
    for (int s = 0; s < 8; s++) {
        int open = brSec == s;
        g_bevel(x + 4, cy, w - 8, 24, T->radius + 1, open ? col_mix(T->header, T->accent, .2f) : T->header, open ? BV_DOWN : 0);
        g_icon(open ? IC_DOWN : IC_RIGHT, x + 15, cy + 12, 10, T->text);
        g_text(F_BOLD, x + 26, cy + 6, SECN[s], col_a(0, 110));
        g_text(F_BOLD, x + 26, cy + 5, SECN[s], T->text);
        if (hit(x + 4, cy, w - 8, 24)) { brSec = open ? -1 : s; brScroll = 0; if (s == 6) projN = -1; if (s == 7) brFdpN = -1; }
        cy += 27;
        if (!open) continue;
        // list area takes the remaining space
        float lh = h - (cy - y) - (7 - s) * 27 - 6;
        g_clip(x, cy, w, lh);
        float ly = cy - brScroll;
        int n = 0;
        char b[64];
        if (s == 0) {
            for (int c = 0; c < S.nch; c++, n++) {
                int r = item(x, ly + n * 25, w, S.ch[c].name, GENS[S.ch[c].gen].color, c == U.selCh, 0);
                if (r) { U.selCh = c; open_plugin(c); }
            }
        } else if (s == 1) {
            for (int g = 0; g < NGEN; g++, n++) {
                int r = item(x, ly + n * 25, w, GENS[g].name, GENS[g].color, 0, 1);
                if (r) { undo_push("Add channel"); int c = song_new_channel(g, 0); if (c >= 0) { U.selCh = c; if (r == 1) open_plugin(c); toast("Channel added"); } }
            }
        } else if (s == 2) {
            int gen = S.nch ? S.ch[U.selCh].gen : 0;
            for (int g = 0; g < NGEN; g++) {
                snprintf(b, sizeof b, "%s", GENS[g].name);
                g_text(F_SMALL, x + 10, ly + n * 25 + 8, b, GENS[g].color);
                n++;
                for (int i = 0; i < NPRESETS; i++) {
                    if (PRESETS[i].gen != g) continue;
                    int r = item(x + 8, ly + n * 25, w - 8, PRESETS[i].name, GENS[g].color, 0, 1);
                    if (r == 1 && S.nch) { undo_push("Preset"); preset_apply(&S.ch[U.selCh], i); eng_channel_changed(U.selCh); eng_note_on(U.selCh, 60, 100); eng_note_off(U.selCh, 60); mark_dirty(); }
                    if (r == 2) { undo_push("Add channel"); int c = song_new_channel(g, PRESETS[i].name); if (c >= 0) { preset_apply(&S.ch[c], i); eng_channel_changed(c); U.selCh = c; toast("Channel added"); } }
                    n++;
                }
            }
            (void)gen;
        } else if (s == 3 || s == 4) {
            for (int i = 0; i < NSAMPLES; i++) {
                if ((s == 3) == SAMPLES[i].user) continue;
                int r = item(x, ly + n * 25, w, SAMPLES[i].name, T->accent2, 0, 1);
                if (r == 1) eng_preview_sample(i);
                if (r == 2) { undo_push("Add channel"); int c = song_new_channel(GEN_SAMPLER, SAMPLES[i].name); if (c >= 0) { S.ch[c].sample = i; U.selCh = c; toast("Sample channel added"); } }
                n++;
            }
            if (s == 4 && !n) { g_text(F_SMALL, x + 10, ly + 6, "Put .wav files in", T->dim); g_text(F_SMALL, x + 10, ly + 20, "the samples folder", T->dim); g_text(F_SMALL, x + 10, ly + 34, "and restart.", T->dim); n = 2; }
        } else if (s == 5) {
            for (int f = 1; f < NFXTYPE; f++, n++) {
                snprintf(b, sizeof b, "%s  (%s)", FXS[f].name, FXS[f].tag);
                int r = item(x, ly + n * 25, w, b, FXS[f].color, 0, 1);
                if (r) {
                    MixTrack* M = &S.mix[U.mixSel];
                    int slot = -1;
                    for (int k = 0; k < NFX; k++) if (!M->fx[k].type) { slot = k; break; }
                    if (slot < 0) toast("That mixer track's 4 effect slots are full");
                    else { undo_push("Add effect"); SDL_LockAudio(); fx_defaults(&M->fx[slot], f); SDL_UnlockAudio(); snprintf(b, sizeof b, "%s added to %s", FXS[f].name, M->name); toast(b); U.fxSlot = slot; U.view = V_FXEDIT; mark_dirty(); }
                }
            }
        } else if (s == 6) {
            if (projN < 0) projN = list_dir("projects", ".kdx", projNames, 64);
            for (int d = 0; d < NDEMO; d++, n++) if (item(x, ly + n * 25, w, DEMO_NAMES[d], T->accent, 0, 0)) { undo_push("Open demo"); demo_load(d); U.projectName[0] = 0; toast(DEMO_NAMES[d]); }
            for (int i = 0; i < projN; i++, n++)
                if (item(x, ly + n * 25, w, projNames[i], T->accent2, 0, 0)) {
                    char p[512]; snprintf(p, sizeof p, "%s/projects/%s", data_dir(), projNames[i]);
                    undo_push("Open project");
                    if (song_load_file(p) == 0) { strncpy(U.projectName, projNames[i], 63); char* dot = strrchr(U.projectName, '.'); if (dot) *dot = 0; toast("Project loaded"); }
                }
        } else {
            if (brFdpN < 0) brFdpN = list_dir("plugins", ".fdp", brFdp, 48);
            for (int i = 0; i < brFdpN; i++, n++) {
                int r = item(x, ly + n * 25, w, brFdp[i], HEX(0x7cf29a), 0, 1);
                if (r) {
                    char p[512]; snprintf(p, sizeof p, "%s/plugins/%s", data_dir(), brFdp[i]);
                    FILE* f = fopen(p, "rb");
                    if (f) {
                        u8 buf[400]; int nn = (int)fread(buf, 1, sizeof buf, f); fclose(f);
                        int c = r == 2 || !S.nch ? song_new_channel(GEN_ELIXIR, 0) : U.selCh;
                        if (c >= 0) { undo_push("Import plugin"); SDL_LockAudio(); int ok = fdp_import(buf, nn, &S.ch[c]); SDL_UnlockAudio(); eng_channel_changed(c); U.selCh = c; toast(ok == 0 ? "FL DS plugin loaded" : "Not a valid plugin"); eng_note_on(c, 60, 100); eng_note_off(c, 60); }
                    }
                }
            }
            if (!brFdpN) { g_text(F_SMALL, x + 10, ly + 6, "Copy FL DS .fdp plugins", T->dim); g_text(F_SMALL, x + 10, ly + 20, "into the plugins folder.", T->dim); n = 2; }
        }
        g_unclip();
        float content = n * 25.f;
        if (content > lh) {
            if (uiInput && IN.down && held_in(x, cy, w, lh)) brScroll = clampf(brScroll - IN.dy, 0, content - lh);
            brScroll = clampf(brScroll + IN.ly * 0 , 0, content - lh);
            g_round(x + w - 5, cy + brScroll / content * lh, 3, lh * lh / content, 1, T->dim);
        }
        cy += lh;
    }
}
