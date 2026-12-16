// Channel rack, piano roll, playlist.
#include "ui.h"

static int stepOf(int p) {   // currently playing local tick in pattern p, or -1
    if (!TR.playing) return -1;
    int t = (int)TR.tick;
    if (!TR.songMode) return t % pat_len(p);
    for (int i = 0; i < S.nclip; i++) { Clip* c = &S.clips[i]; if (c->pat == p && t >= c->start && t < c->start + c->len) return (t - c->start) % pat_len(p); }
    return -1;
}
static void viewHeader(const char* title, int icon) {
    g_grad(U.mx, U.my, U.mw, 38, T->header, T->header2);
    g_rect(U.mx, U.my + 37, U.mw, 1, T->border);
    g_icon(icon, U.mx + 18, U.my + 19, 18, T->accent);
    g_text(F_TITLE, U.mx + 34, U.my + 8, title, T->text);
}
static int simpleRow(int p, int ch) {
    NoteList* l = &S.pat[p].nl[ch];
    for (int i = 0; i < l->count; i++) if (l->n[i].key != 60 || l->n[i].pos % STEP_TICKS || l->n[i].len > STEP_TICKS) return 0;
    return 1;
}

// ================================================================== CHANNEL RACK
static float rackScroll;
static int rackPage, paintMode = -1, paintCh, lastStep = -1;
static u32 chMenu = 101, genMenu = 102, routeMenu = 103, colorMenu = 104;
static int menuCh;

void open_plugin(int ch) { U.selCh = ch; U.view = V_PLUGIN; }

void view_rack(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    viewHeader("Channel rack", IC_RACK);
    int p = S.curPat;
    Pattern* P = &S.pat[p];
    char b[64];
    g_round(x + 190, y + 8, 160, 22, 5, T->lcd);
    g_round(x + 194, y + 12, 6, 14, 2, patCol(P->color));
    g_textfit(F_BOLD, x + 206, y + 11, 140, P->name, T->lcdText);
    // length
    g_text(F_SMALL, x + 362, y + 12, "BARS", T->dim);
    static const int LB[4] = {1, 2, 4, 8};
    int curBars = pat_len(p) / BAR_TICKS;
    for (int i = 0; i < 4; i++) {
        sprintf(b, "%d", LB[i]);
        if (button(x + 394 + i * 28, y + 8, 26, 22, b, curBars == LB[i])) { undo_push("Pattern length"); P->len = LB[i] * BAR_TICKS; mark_dirty(); }
    }
    g_text(F_SMALL, x + 514, y + 12, "SWING", T->dim);
    knob(&S.swing, 0, 127, 0, x + 566, y + 19, 10, T->accent2);
    if (button(x + w - 108, y + 6, 100, 26, "+ Channel", 0)) {
        static const char* G[NGEN] = {"Sampler", "Elixir (wavetable)", "Trio (3x osc)", "Ferrum (FM)", "Twang (string)", "Thump (drums)", "Chip (8-bit)"};
        menu_open(genMenu, x + w - 200, y + 34, G, NGEN);
    }
    int r = menu_result(genMenu);
    if (r >= 0) { undo_push("Add channel"); int c = song_new_channel(r, 0); if (c >= 0) { U.selCh = c; toast("Channel added"); } else toast("The rack is full (32 channels)"); }

    int steps = pat_len(p) / STEP_TICKS, shown = steps > 32 ? 32 : steps, pages = (steps + 31) / 32;
    if (rackPage >= pages) rackPage = 0;
    if (pages > 1) {
        for (int i = 0; i < pages && i < 4; i++) { sprintf(b, "P%d", i + 1); if (button(x + 588 + i * 30, y + 8, 28, 22, b, rackPage == i)) rackPage = i; }
    }
    // rows
    float top = y + 46, rowH = 36, sx = x + 268, sw = (w - 280 - 8) / shown;
    if (sw > 30) sw = 30;
    int visible = (int)((h - 54) / rowH);
    if (IN.ly < -0.3f || IN.ly > 0.3f) rackScroll += IN.ly * 0.3f;
    if (IN.bRepeat & B_UP) U.selCh = U.selCh > 0 ? U.selCh - 1 : 0;
    if (IN.bRepeat & B_DOWN) U.selCh = U.selCh < S.nch - 1 ? U.selCh + 1 : U.selCh;
    if (U.selCh < rackScroll) rackScroll = (float)U.selCh;
    if (U.selCh >= rackScroll + visible) rackScroll = (float)(U.selCh - visible + 1);
    rackScroll = clampf(rackScroll, 0, S.nch > visible ? S.nch - visible : 0);
    int first = (int)rackScroll;
    int playing = stepOf(p);
    // step position LEDs
    for (int s = 0; s < shown; s++) {
        int gs = rackPage * 32 + s;
        int on = playing >= 0 && playing / STEP_TICKS == gs;
        g_round(sx + s * sw + 2, top - 6, sw - 4, 3, 1, on ? T->accent : col_a(T->dim, 50));
    }
    g_clip(x, top, w, h - 46);
    for (int k = 0; k < visible + 1 && first + k < S.nch; k++) {
        int c = first + k;
        Channel* C = &S.ch[c];
        float ry = top + k * rowH;
        int sel = c == U.selCh;
        if (sel) g_round(x + 4, ry, w - 8, rowH - 2, T->radius, col_a(T->accent, 26));
        if (led(!C->mute, x + 16, ry + rowH / 2 - 1, 5)) { C->mute = !C->mute; mark_dirty(); }
        knob(&C->pan, 0, 127, 64, x + 42, ry + rowH / 2 - 1, 9, T->accent2);
        knob(&C->vol, 0, 127, 100, x + 70, ry + rowH / 2 - 1, 9, T->accent);
        // mixer route
        sprintf(b, "%d", C->mix);
        g_round(x + 88, ry + 7, 26, 20, 4, T->lcd);
        g_textc(F_BOLD, x + 88, ry + 9, 26, C->mix ? b : "M", T->lcdText);
        if (hit(x + 88, ry + 4, 26, 26)) {
            static const char* R[17] = {"Master", "Insert 1", "Insert 2", "Insert 3", "Insert 4", "Insert 5", "Insert 6", "Insert 7", "Insert 8", "Insert 9", "Insert 10", "Insert 11", "Insert 12", "Insert 13", "Insert 14", "Insert 15", "Insert 16"};
            menuCh = c; menu_open(routeMenu, x + 88, ry + 28, R, 17);
        }
        // name button
        Col gc = GENS[C->gen].color;
        float nx = x + 120, nw = 140;
        int down = uiInput && IN.down && held_in(nx, ry + 3, nw, rowH - 8);
        g_roundg(nx, ry + 3, nw, rowH - 8, T->radius, col_shade(sel ? col_mix(T->panel2, T->accent, .25f) : T->panel2, down ? .1f : .05f), col_shade(T->panel2, -.12f));
        g_rect(nx, ry + 3, 4, rowH - 8, patCol(C->color));
        g_textfit(F_BOLD, nx + 10, ry + 6, nw - 30, C->name, T->text);
        g_text(F_SMALL, nx + 10, ry + 20, GENS[C->gen].tag, gc);
        float mlev = clampf(chMeter[c] * 1.2f, 0, 1);
        g_rect(nx + nw - 8, ry + 5 + (rowH - 12) * (1 - mlev), 4, (rowH - 12) * mlev, T->meter1);
        if (hit(nx, ry + 3, nw, rowH - 8)) {
            U.selCh = c;
            if (IN.doubleTap) open_plugin(c);
            else eng_note_on(c, 60, 100);
        }
        if (IN.released && U.selCh == c) eng_note_off(c, 60);
        if (uiInput && IN.longPress && over(nx, ry + 3, nw, rowH - 8)) {
            static const char* M[] = {"Open plugin", "Piano roll", "Rename", "Color", "Clone", "Move up", "Move down", "-", "Delete"};
            menuCh = c; menu_open(chMenu, IN.x, IN.y, M, 9);
            eng_note_off(c, 60);
        }
        // steps / mini roll
        if (simpleRow(p, c)) {
            for (int s = 0; s < shown; s++) {
                int gs = rackPage * 32 + s;
                if (gs >= steps) break;
                float bx = sx + s * sw;
                int on = 0;
                NoteList* l = &S.pat[p].nl[c];
                int vel = 100;
                for (int i = 0; i < l->count; i++) if (l->n[i].pos == gs * STEP_TICKS) { on = 1; vel = l->n[i].vel; }
                Col face = on ? col_mix(col_shade(T->stepOn, -.35f), T->stepOn, vel / 127.f) : ((gs >> 2) & 1 ? T->stepB : T->stepA);
                g_roundg(bx + 1, ry + 4, sw - 3, rowH - 10, 3, col_shade(face, .1f), col_shade(face, -.1f));
                if (!on) g_rect(bx + 4, ry + rowH - 12, sw - 9, 2, col_shade(face, -.3f));
                if (playing >= 0 && playing / STEP_TICKS == gs) g_rframe(bx + 1, ry + 4, sw - 3, rowH - 10, 3, 1, T->accent);
            }
            if (uiInput && IN.pressed && over(sx, ry + 2, shown * sw, rowH - 4)) {
                int gs = rackPage * 32 + (int)((IN.x - sx) / sw);
                NoteList* l = &S.pat[p].nl[c];
                int on = 0;
                for (int i = 0; i < l->count; i++) if (l->n[i].pos == gs * STEP_TICKS) on = 1;
                undo_push("Steps");
                paintMode = !on; paintCh = c; lastStep = -1; U.selCh = c;
            }
        } else {
            float pw = shown * sw;
            g_round(sx + 1, ry + 4, pw - 2, rowH - 10, 3, col_mix(T->grid1, gc, .12f));
            NoteList* l = &S.pat[p].nl[c];
            int lo = 127, hi = 0;
            for (int i = 0; i < l->count; i++) { if (l->n[i].key < lo) lo = l->n[i].key; if (l->n[i].key > hi) hi = l->n[i].key; }
            int rng = hi - lo < 6 ? 6 : hi - lo;
            float t0 = rackPage * 32.f * STEP_TICKS, tw = shown * STEP_TICKS;
            g_clip(sx, ry, pw, rowH);
            for (int i = 0; i < l->count; i++) {
                Note* n = &l->n[i];
                float nx0 = sx + (n->pos - t0) / tw * pw, nw2 = n->len / tw * pw;
                g_rect(nx0 + 1, ry + rowH - 9 - (n->key - lo) * (rowH - 16) / (float)rng, nw2 - 1 > 1 ? nw2 - 1 : 1, 2, gc);
            }
            g_unclip();
            if (playing >= 0) { float px = sx + (playing - t0) / tw * pw; if (px >= sx && px < sx + pw) g_rect(px, ry + 4, 1, rowH - 10, T->accent); }
            if (hit(sx, ry + 2, pw, rowH - 4)) { U.selCh = c; U.view = V_PIANO; }
        }
    }
    // paint steps while dragging
    if (paintMode >= 0) {
        if (!IN.down) paintMode = -1;
        else if (over(sx, top, shown * sw, h)) {
            int gs = rackPage * 32 + (int)((IN.x - sx) / sw);
            if (gs != lastStep && gs >= 0 && gs < steps) {
                lastStep = gs;
                NoteList* l = &S.pat[p].nl[paintCh];
                int found = -1;
                for (int i = 0; i < l->count; i++) if (l->n[i].pos == gs * STEP_TICKS) found = i;
                if (paintMode && found < 0) { note_add(p, paintCh, gs * STEP_TICKS, STEP_TICKS, 60, 100); if (!TR.playing) { eng_note_on(paintCh, 60, 100); eng_note_off(paintCh, 60); } }
                if (!paintMode) for (int i = l->count - 1; i >= 0; i--) if (l->n[i].pos == gs * STEP_TICKS) note_del(p, paintCh, i);
                mark_dirty();
            }
        }
    }
    // add row
    float ay = top + (S.nch - first) * rowH;
    if (ay < y + h - 30 && S.nch < MAX_CH) {
        if (button(x + 120, ay + 4, 140, 26, "+", 0)) {
            static const char* G[NGEN] = {"Sampler", "Elixir (wavetable)", "Trio (3x osc)", "Ferrum (FM)", "Twang (string)", "Thump (drums)", "Chip (8-bit)"};
            menu_open(genMenu, x + 120, ay + 30, G, NGEN);
        }
    }
    g_unclip();
    if (!S.nch) g_textc(F_MED, x, y + h / 2, w, "No channels yet - tap \"+ Add channel\"", T->dim);
    // menus
    if ((r = menu_result(routeMenu)) >= 0) { S.ch[menuCh].mix = r; mark_dirty(); }
    if ((r = menu_result(chMenu)) >= 0) {
        int c = menuCh;
        if (r == 0) open_plugin(c);
        else if (r == 1) { U.selCh = c; U.view = V_PIANO; }
        else if (r == 2) kb_open("Channel name", S.ch[c].name, 23, 300);
        else if (r == 3) { static const char* CL[12] = {"Green", "Blue", "Purple", "Red", "Gold", "Teal", "Pink", "Olive", "Indigo", "Orange", "Mint", "Plum"}; menuCh = c; menu_open(colorMenu, IN.x, IN.y, CL, 12); }
        else if (r == 4) { undo_push("Clone channel"); song_clone_channel(c); }
        else if ((r == 5 && c > 0) || (r == 6 && c < S.nch - 1)) {
            int d = r == 5 ? c - 1 : c + 1;
            undo_push("Move channel");
            song_lock();
            Channel t = S.ch[c]; S.ch[c] = S.ch[d]; S.ch[d] = t;
            for (int q = 0; q < MAX_PAT; q++) { NoteList tl = S.pat[q].nl[c]; S.pat[q].nl[c] = S.pat[q].nl[d]; S.pat[q].nl[d] = tl; }
            song_unlock();
            eng_channel_changed(c); eng_channel_changed(d);
            U.selCh = d;
        } else if (r == 8) { undo_push("Delete channel"); song_delete_channel(c); }
    }
    if ((r = menu_result(colorMenu)) >= 0) { S.ch[menuCh].color = r; mark_dirty(); }
    hint("Tap steps to make a beat. Tap a name to hear it, double-tap for its plugin, hold for more.");
}

// ================================================================== PIANO ROLL
static float prKey = 48, prX = 0, prZoom = 1.2f;   // lowest visible key, left tick, px per tick
static int prTool, prSnap = 2, prChord, prScale, prRoot, prGhost = 1, prLastLen = 48, prVel = 100;
static int dragMode;   // 0 none 1 move 2 resize 3 select-rect 4 paint 5 velocity 6 erase 7 scroll-keys
static int dragIdx, dragOrigPos, dragOrigKey, dragOrigLen, dragAnchorTick, dragAnchorKey, prevKey = -1;
static float selX0, selY0;
static const int SNAPS[7] = {6, 12, 24, 48, 96, 192, 384};
static const char* SNAPN[7] = {"1/64", "1/32", "1/16", "1/8", "1/4 beat", "1/2 bar", "Bar"};
static const char* CHORDN[10] = {"No chord", "Major", "Minor", "7th", "Maj7", "Min7", "Sus2", "Sus4", "Power", "Octave"};
static const s8 CHORDS[10][4] = {{0, -1}, {0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 2, 7, -1}, {0, 5, 7, -1}, {0, 7, 12, -1}, {0, 12, -1}};
static const char* SCALEN[9] = {"No scale", "Major", "Minor", "Dorian", "Mixolydian", "Harm. minor", "Pent. major", "Pent. minor", "Blues"};
static const u16 SCALES[9] = {0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x6B5, 0x9AD, 0x295, 0x4A9, 0x4E9};
static const char* KEYN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static u32 snapMenu = 201, chordMenu = 202, scaleMenu = 203, rootMenu = 204, noteMenu = 205;

static int inScale(int k) { return (SCALES[prScale] >> ((k - prRoot + 120) % 12)) & 1; }
static int isBlack(int k) { int p = k % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }

void view_piano(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    if (!S.nch) { viewHeader("Piano roll", IC_PIANO); g_textc(F_MED, x, y + h / 2, w, "Add a channel in the channel rack first", T->dim); return; }
    int ch = U.selCh, p = S.curPat;
    Channel* C = &S.ch[ch];
    NoteList* L = &S.pat[p].nl[ch];
    // ---- toolbar
    g_grad(x, y, w, 40, T->header, T->header2);
    g_rect(x, y + 39, w, 1, T->border);
    if (ibutton(x + 6, y + 6, 26, 28, IC_LEFT, 0)) U.selCh = (ch + S.nch - 1) % S.nch;
    g_round(x + 34, y + 6, 130, 28, 5, T->lcd);
    g_rect(x + 36, y + 9, 4, 22, GENS[C->gen].color);
    g_textfit(F_BOLD, x + 44, y + 12, 116, C->name, T->lcdText);
    if (ibutton(x + 166, y + 6, 26, 28, IC_RIGHT, 0)) U.selCh = (ch + 1) % S.nch;
    static const int TI[4] = {IC_PENCIL, IC_BRUSH, IC_ERASE, IC_SELECT};
    for (int i = 0; i < 4; i++) if (ibutton(x + 200 + i * 32, y + 6, 30, 28, TI[i], prTool == i)) prTool = i;
    if (button(x + 334, y + 6, 70, 28, SNAPN[prSnap], 0)) menu_open(snapMenu, x + 334, y + 36, SNAPN, 7);
    if (button(x + 408, y + 6, 80, 28, CHORDN[prChord], prChord > 0)) menu_open(chordMenu, x + 408, y + 36, CHORDN, 10);
    char sc[32]; sprintf(sc, prScale ? "%s %s" : "%s", prScale ? KEYN[prRoot] : "Scale", prScale ? SCALEN[prScale] : "");
    if (button(x + 492, y + 6, 100, 28, sc, prScale > 0)) menu_open(scaleMenu, x + 492, y + 36, SCALEN, 9);
    if (prScale && button(x + 594, y + 6, 30, 28, KEYN[prRoot], 0)) menu_open(rootMenu, x + 594, y + 36, KEYN, 12);
    float bx = x + w - 6;
    bx -= 30; if (ibutton(bx, y + 6, 28, 28, IC_ZOOMIN, 0)) prZoom = clampf(prZoom * 1.25f, 0.2f, 6);
    bx -= 30; if (ibutton(bx, y + 6, 28, 28, IC_ZOOMOUT, 0)) prZoom = clampf(prZoom / 1.25f, 0.2f, 6);
    bx -= 34; if (ibutton(bx, y + 6, 30, 28, IC_MENU, 0)) {
        static const char* NM[] = {"Select all", "Deselect", "Delete selected", "Duplicate selected", "Quantize all", "Transpose +1", "Transpose -1", "Octave up", "Octave down", "Velocity +10", "Velocity -10", "Ghost notes on/off", "Clear channel"};
        menu_open(noteMenu, bx - 120, y + 36, NM, 13);
    }
    int r;
    if ((r = menu_result(snapMenu)) >= 0) prSnap = r;
    if ((r = menu_result(chordMenu)) >= 0) prChord = r;
    if ((r = menu_result(scaleMenu)) >= 0) prScale = r;
    if ((r = menu_result(rootMenu)) >= 0) prRoot = r;
    int anySel = 0;
    for (int i = 0; i < L->count; i++) if (L->n[i].sel) anySel = 1;
    if ((r = menu_result(noteMenu)) >= 0) {
        if (r >= 2 && r != 11) undo_push("Edit notes");
        if (r == 0) for (int i = 0; i < L->count; i++) L->n[i].sel = 1;
        else if (r == 1) for (int i = 0; i < L->count; i++) L->n[i].sel = 0;
        else if (r == 2) { for (int i = L->count - 1; i >= 0; i--) if (L->n[i].sel) note_del(p, ch, i); }
        else if (r == 3) {
            int lo = 1 << 30, hi = 0;
            for (int i = 0; i < L->count; i++) if (L->n[i].sel) { if (L->n[i].pos < lo) lo = L->n[i].pos; if (L->n[i].pos + L->n[i].len > hi) hi = L->n[i].pos + L->n[i].len; }
            int sh = ((hi - lo + BAR_TICKS / 4 - 1) / (BAR_TICKS / 4)) * (BAR_TICKS / 4), n0 = L->count;
            for (int i = 0; i < n0; i++) if (L->n[i].sel) { Note n = L->n[i]; L->n[i].sel = 0; int k = note_add(p, ch, n.pos + sh, n.len, n.key, n.vel); if (k >= 0) L->n[k].sel = 1; }
        } else if (r == 4) for (int i = 0; i < L->count; i++) { int q = SNAPS[prSnap]; L->n[i].pos = (L->n[i].pos + q / 2) / q * q; }
        else if (r >= 5 && r <= 10) {
            static const int DK[6] = {1, -1, 12, -12, 0, 0};
            for (int i = 0; i < L->count; i++) if (L->n[i].sel || !anySel) {
                if (r <= 8) L->n[i].key = clampi(L->n[i].key + DK[r - 5], 0, 127);
                else L->n[i].vel = clampi(L->n[i].vel + (r == 9 ? 10 : -10), 1, 127);
            }
        } else if (r == 11) prGhost = !prGhost;
        else if (r == 12) notes_clear(p, ch);
        mark_dirty();
    }
    // ---- geometry
    float kw = 54, gx = x + kw, gy = y + 40 + 20, gw = w - kw - 10, velH = 70, gh = h - 40 - 20 - velH - 12;
    float rowH = 12;
    int rows = (int)(gh / rowH) + 1;
    // scrolling (sticks, d-pad)
    prX = clampf(prX + IN.lx * 12 / prZoom, 0, 64 * BAR_TICKS);
    prKey = clampf(prKey - IN.ly * 0.5f, 0, 127 - rows + 1);
    if (IN.ry < -0.4f || IN.ry > 0.4f) prZoom = clampf(prZoom * (1 - IN.ry * 0.03f), 0.2f, 6);
    if (IN.bRepeat & B_UP) prKey = clampf(prKey + 1, 0, 127 - rows + 1);
    if (IN.bRepeat & B_DOWN) prKey = clampf(prKey - 1, 0, 127 - rows + 1);
    if (IN.bRepeat & B_LEFT) prX = clampf(prX - BAR_TICKS / 4, 0, 1e6f);
    if (IN.bRepeat & B_RIGHT) prX += BAR_TICKS / 4;
    int topKey = (int)prKey + rows - 1;
    float plen = pat_len(p);
    #define TX(t) (gx + ((t) - prX) * prZoom)
    #define KY(k) (gy + (topKey - (k)) * rowH)
    // ruler
    g_rect(gx, y + 40, gw, 20, T->bg2);
    for (int b2 = (int)(prX / BAR_TICKS); TX(b2 * BAR_TICKS) < gx + gw; b2++) {
        float bx2 = TX(b2 * BAR_TICKS);
        char s[16]; sprintf(s, "%d", b2 + 1);
        if (bx2 >= gx) g_text(F_SMALL, bx2 + 3, y + 43, s, b2 * BAR_TICKS < plen ? T->text : T->dim);
    }
    if (hit(gx, y + 40, gw, 20)) { int t2 = (int)((IN.x - gx) / prZoom + prX); S.pat[p].len = clampi((t2 + BAR_TICKS / 2) / BAR_TICKS, 1, 64) * BAR_TICKS; toast("Pattern length set"); mark_dirty(); }
    // grid
    g_clip(x, gy, w, gh);
    for (int i = 0; i < rows; i++) {
        int k = topKey - i;
        if (k < 0 || k > 127) continue;
        float ry = KY(k);
        Col rc = isBlack(k) ? T->grid2 : T->grid1;
        if (prScale && inScale(k)) rc = col_mix(rc, T->accent2, (k - prRoot) % 12 == 0 ? .22f : .1f);
        g_rect(gx, ry, gw, rowH, rc);
        g_rect(gx, ry + rowH - 1, gw, 1, k % 12 == 0 ? T->gridBar : col_a(T->gridLine, 120));
        // keyboard
        int bk = isBlack(k);
        int keyDown = prevKey == k;
        g_rect(x, ry, kw, rowH, bk ? T->keyB : (keyDown ? T->accent : T->keyW));
        if (bk) g_rect(x + kw * .62f, ry, kw * .38f, rowH, keyDown ? T->accent : T->keyW);
        g_rect(x, ry + rowH - 1, kw, 1, col_a(T->keyB, 70));
        if (k % 12 == 0) { char s[8]; sprintf(s, "C%d", k / 12); g_text(F_SMALL, x + kw - 22, ry - 1, s, col_a(T->keyB, 200)); }
    }
    // vertical lines
    int q = SNAPS[prSnap] < STEP_TICKS ? SNAPS[prSnap] : STEP_TICKS;
    if (q * prZoom < 6) q = PPQ;
    for (int t2 = ((int)prX / q) * q; TX(t2) < gx + gw; t2 += q) {
        float lx = TX(t2);
        if (lx < gx) continue;
        Col lc = t2 % BAR_TICKS == 0 ? T->gridBar : t2 % PPQ == 0 ? T->gridBeat : T->gridLine;
        g_rect(lx, gy, 1, gh, lc);
    }
    // pattern end shade
    float ex = TX(plen);
    if (ex < gx + gw) g_rect(ex > gx ? ex : gx, gy, gx + gw - (ex > gx ? ex : gx), gh, col_a(0, 60));
    // ghost notes
    if (prGhost)
        for (int c2 = 0; c2 < S.nch; c2++) {
            if (c2 == ch) continue;
            NoteList* G = &S.pat[p].nl[c2];
            for (int i = 0; i < G->count; i++) {
                Note* n = &G->n[i];
                if (n->key > topKey || n->key < topKey - rows) continue;
                g_round(TX(n->pos) + 1, KY(n->key) + 1, n->len * prZoom - 1, rowH - 2, 2, col_a(T->dim, 45));
            }
        }
    // notes
    Col nc = GENS[C->gen].color;
    nc = col_mix(T->note, nc, .35f);
    for (int i = 0; i < L->count; i++) {
        Note* n = &L->n[i];
        if (n->key > topKey + 1 || n->key < topKey - rows) continue;
        float nx = TX(n->pos), ny = KY(n->key), nw = n->len * prZoom;
        if (nx > gx + gw || nx + nw < gx) continue;
        Col f = col_mix(col_shade(nc, -.35f), nc, n->vel / 127.f);
        if (n->sel) f = col_mix(f, T->sel, .6f);
        g_roundg(nx + 1, ny, nw - 1, rowH - 1, 3, col_shade(f, .15f), col_shade(f, -.1f));
        g_rframe(nx + 1, ny, nw - 1, rowH - 1, 3, 1, n->sel ? T->sel : col_shade(f, -.55f));
        if (nw > 26) { char s[8]; sprintf(s, "%s%d", KEYN[n->key % 12], n->key / 12); g_text(F_SMALL, nx + 4, ny - 1, s, T->noteText); }
    }
    // playhead
    int ph = stepOf(p);
    if (ph >= 0) { float px = TX(ph); if (px >= gx) g_rect(px, gy, 2, gh, T->accent); }
    // selection rect
    if (dragMode == 3) { float a = fminf(selX0, IN.x), b = fminf(selY0, IN.y); g_rect(a, b, fabsf(IN.x - selX0), fabsf(IN.y - selY0), col_a(T->sel, 50)); g_frame(a, b, fabsf(IN.x - selX0), fabsf(IN.y - selY0), 1, T->sel); }
    g_unclip();

    // ---- interaction
    int snap = SNAPS[prSnap];
    if (uiInput && IN.pressed && over(x, gy, kw, gh)) {   // keyboard
        int k = topKey - (int)((IN.y - gy) / rowH);
        eng_note_on(ch, k, prVel); prevKey = k; dragMode = 7;
        if (TR.recording && TR.playing && !TR.songMode) U.recNotes[k & 127] = (int)TR.tick % pat_len(p);
    }
    if (uiInput && IN.pressed && over(gx, gy, gw, gh)) {
        int tk = (int)((IN.x - gx) / prZoom + prX), k = topKey - (int)((IN.y - gy) / rowH);
        int idx = -1;
        for (int i = L->count - 1; i >= 0; i--) { Note* n = &L->n[i]; if (n->key == k && tk >= n->pos && tk < n->pos + n->len) { idx = i; break; } }
        if (prTool == 2) { undo_push("Erase notes"); dragMode = 6; }
        else if (idx >= 0 && IN.doubleTap) { undo_push("Delete note"); note_del(p, ch, idx); dragMode = 0; }
        else if (idx >= 0) {
            undo_push("Edit notes");
            Note* n = &L->n[idx];
            if (!n->sel) { for (int i = 0; i < L->count; i++) L->n[i].sel = 0; }
            float right = TX(n->pos + n->len);
            dragIdx = idx; dragOrigPos = n->pos; dragOrigKey = n->key; dragOrigLen = n->len; dragAnchorTick = tk; dragAnchorKey = k;
            dragMode = IN.x > right - 8 ? 2 : 1;
            prLastLen = n->len;
            if (dragMode == 1) { eng_note_on(ch, n->key, n->vel); prevKey = n->key; }
        } else if (prTool == 3) { dragMode = 3; selX0 = IN.x; selY0 = IN.y; for (int i = 0; i < L->count; i++) L->n[i].sel = 0; }
        else {
            undo_push("Add note");
            for (int i = 0; i < L->count; i++) L->n[i].sel = 0;
            int pos = tk / snap * snap;
            for (int j = 0; j < 4 && CHORDS[prChord][j] >= 0; j++) {
                int ni = note_add(p, ch, pos, prLastLen, k + CHORDS[prChord][j], prVel);
                if (j == 0) dragIdx = ni;
            }
            dragOrigPos = pos; dragOrigKey = k; dragOrigLen = prLastLen; dragAnchorTick = tk;
            dragMode = prTool == 1 ? 4 : 2;
            eng_note_on(ch, k, prVel); prevKey = k;
        }
    }
    if (IN.down && dragMode) {
        int tk = (int)((IN.x - gx) / prZoom + prX), k = topKey - (int)((IN.y - gy) / rowH);
        if (dragMode == 1 && dragIdx < L->count) {
            int dt = ((tk - dragAnchorTick) / snap) * snap, dk = k - dragAnchorKey;
            Note* n = &L->n[dragIdx];
            int newPos = dragOrigPos + dt < 0 ? 0 : dragOrigPos + dt, newKey = clampi(dragOrigKey + dk, 0, 127);
            int mdT = newPos - n->pos, mdK = newKey - n->key;
            if (mdT || mdK) {
                if (n->sel) { for (int i = 0; i < L->count; i++) if (L->n[i].sel) { L->n[i].pos = L->n[i].pos + mdT < 0 ? 0 : L->n[i].pos + mdT; L->n[i].key = clampi(L->n[i].key + mdK, 0, 127); } }
                else { n->pos = newPos; n->key = newKey; }
                if (mdK) { eng_note_off(ch, prevKey); eng_note_on(ch, newKey, n->vel); prevKey = newKey; }
                mark_dirty();
            }
        } else if (dragMode == 2) {
            int newLen = ((tk - dragOrigPos) / snap + 1) * snap;
            if (newLen < snap / 2) newLen = snap < 6 ? 6 : snap;
            for (int i = 0; i < L->count; i++) {
                Note* n = &L->n[i];
                if (n->pos == dragOrigPos && (i == dragIdx || (prChord && n->len == L->n[dragIdx < L->count ? dragIdx : 0].len))) n->len = newLen;
            }
            if (dragIdx < L->count) L->n[dragIdx].len = newLen;
            prLastLen = newLen;
            mark_dirty();
        } else if (dragMode == 4) {   // paint
            int pos = tk / snap * snap;
            int exists = 0;
            for (int i = 0; i < L->count; i++) if (L->n[i].pos == pos && L->n[i].key == k) exists = 1;
            if (!exists && pos >= 0 && over(gx, gy, gw, gh)) { note_add(p, ch, pos, prLastLen, k, prVel); mark_dirty(); }
        } else if (dragMode == 6) {
            for (int i = L->count - 1; i >= 0; i--) { Note* n = &L->n[i]; if (n->key == k && tk >= n->pos && tk < n->pos + n->len) { note_del(p, ch, i); mark_dirty(); } }
        } else if (dragMode == 7 && over(x, gy, kw, gh)) {
            if (k != prevKey) { eng_note_off(ch, prevKey); eng_note_on(ch, k, prVel); prevKey = k; }
        }
    }
    if (IN.released && dragMode) {
        if (dragMode == 3) {
            float a = fminf(selX0, IN.x), b = fminf(selY0, IN.y), c = fmaxf(selX0, IN.x), d = fmaxf(selY0, IN.y);
            for (int i = 0; i < L->count; i++) {
                Note* n = &L->n[i];
                float nx = TX(n->pos), ny = KY(n->key);
                n->sel = nx + n->len * prZoom > a && nx < c && ny + rowH > b && ny < d;
            }
        }
        if (dragMode == 7 && TR.recording && TR.playing && !TR.songMode && prevKey >= 0 && U.recNotes[prevKey] >= 0) {
            int st = U.recNotes[prevKey], en = (int)TR.tick % pat_len(p);
            int pos = (st + snap / 2) / snap * snap, len = en > st ? en - st : snap;
            note_add(p, ch, pos, len < snap ? snap : (len + snap / 2) / snap * snap, prevKey, prVel);
            U.recNotes[prevKey] = -1; mark_dirty();
        }
        if (prevKey >= 0) eng_note_off(ch, prevKey);
        prevKey = -1; dragMode = 0;
    }
    // ---- velocity lane
    float vy = y + h - velH - 4;
    g_round(gx, vy, gw, velH, 4, T->bg2);
    g_text(F_SMALL, x + 6, vy + 4, "VEL", T->dim);
    g_clip(gx, vy, gw, velH);
    for (int i = 0; i < L->count; i++) {
        Note* n = &L->n[i];
        float nx = TX(n->pos);
        if (nx < gx - 4 || nx > gx + gw) continue;
        float bh = (velH - 8) * n->vel / 127.f;
        g_rect(nx + 1, vy + velH - 4 - bh, 4, bh, n->sel ? T->sel : nc);
        g_circle(nx + 3, vy + velH - 4 - bh, 4, n->sel ? T->sel : nc);
    }
    g_unclip();
    if (uiInput && IN.down && held_in(gx, vy, gw, velH)) {
        if (IN.pressed) undo_push("Velocity");
        int v = clampi((int)((vy + velH - 4 - IN.y) / (velH - 8) * 127), 1, 127);
        for (int i = 0; i < L->count; i++) { float nx = TX(L->n[i].pos); if (fabsf(IN.x - nx - 3) < 6 && (!anySel || L->n[i].sel)) L->n[i].vel = v; }
        prVel = v; mark_dirty();
    }
    // horizontal scrollbar
    float total = (pat_len(p) > (int)(prX + gw / prZoom) ? pat_len(p) : prX + gw / prZoom) + BAR_TICKS;
    float sbw = gw * (gw / prZoom) / total, sbx = gx + prX / total * gw;
    g_round(gx, vy - 10, gw, 6, 3, col_a(T->border, 120));
    g_round(sbx, vy - 10, sbw, 6, 3, T->dim);
    if (uiInput && IN.down && held_in(gx, vy - 14, gw, 12)) prX = clampf((IN.x - gx - sbw / 2) / gw * total, 0, total);
    hint(prTool == 0 ? "Tap to add notes, drag to move, drag the right edge to resize, double-tap to delete" : prTool == 1 ? "Paint: drag to paint notes" : prTool == 2 ? "Erase: drag over notes" : "Select: drag a box, then drag a selected note to move them all");
}

// ================================================================== PLAYLIST
static float plX = 0, plZoom = 0.14f, plTrackScroll;   // px per tick
static int plTool, clipDrag, clipIdx, clipOrigStart, clipOrigTrack, clipAnchorT, clipAnchorTrack, patScroll;
static u32 patMenu = 301, rulerMenu = 302, trkMenu = 303, clipMenu = 304;
static int menuPat, menuTrk, rulerTick;

void view_playlist(void) {
    float x = U.mx, y = U.my, w = U.mw, h = U.mh;
    g_rect(x, y, w, h, T->bg);
    // toolbar
    g_grad(x, y, w, 40, T->header, T->header2);
    g_rect(x, y + 39, w, 1, T->border);
    g_icon(IC_PLAYLIST, x + 18, y + 20, 18, T->accent);
    g_text(F_TITLE, x + 34, y + 9, "Playlist", T->text);
    static const int TI[3] = {IC_PENCIL, IC_ERASE, IC_SELECT};
    for (int i = 0; i < 3; i++) if (ibutton(x + 140 + i * 32, y + 6, 30, 28, TI[i], plTool == i)) plTool = i;
    if (!TR.songMode) { g_round(x + 250, y + 8, 200, 24, 5, col_a(T->warn, 50)); g_textc(F_SMALL, x + 250, y + 13, 200, "PATTERN MODE - press SELECT for song", T->warn); }
    if (ibutton(x + w - 36, y + 6, 28, 28, IC_ZOOMIN, 0)) plZoom = clampf(plZoom * 1.25f, 0.03f, 0.8f);
    if (ibutton(x + w - 66, y + 6, 28, 28, IC_ZOOMOUT, 0)) plZoom = clampf(plZoom / 1.25f, 0.03f, 0.8f);
    if (ibutton(x + w - 100, y + 6, 30, 28, IC_LOOP, S.loopOn)) { S.loopOn = !S.loopOn; mark_dirty(); }
    // pattern picker
    float px = x, pw = 120, py = y + 40;
    g_rect(px, py, pw, h - 40, T->bg2);
    g_text(F_SMALL, px + 8, py + 6, "PATTERNS", T->dim);
    if (ibutton(px + pw - 28, py + 2, 24, 20, IC_PLUS, 0)) { int np = song_new_pattern(); if (np >= 0) { S.curPat = np; mark_dirty(); } }
    int prow = 0;
    float listTop = py + 26, rh = 26;
    int maxRows = (int)((h - 70) / rh);
    if (IN.bRepeat & B_UP && !overlay_active()) { for (int q2 = S.curPat - 1; q2 >= 0; q2--) if (S.pat[q2].used) { S.curPat = q2; break; } }
    if (IN.bRepeat & B_DOWN && !overlay_active()) { for (int q2 = S.curPat + 1; q2 < MAX_PAT; q2++) if (S.pat[q2].used) { S.curPat = q2; break; } }
    g_clip(px, listTop, pw, h - 66);
    int idx = 0;
    for (int q2 = 0; q2 < MAX_PAT; q2++) {
        if (!S.pat[q2].used) continue;
        if (idx++ < patScroll) continue;
        float ry = listTop + prow * rh;
        if (prow++ > maxRows) break;
        int on = q2 == S.curPat;
        g_round(px + 4, ry, pw - 8, rh - 3, 4, on ? col_mix(T->panel2, patCol(S.pat[q2].color), .45f) : T->panel);
        g_round(px + 7, ry + 4, 5, rh - 11, 2, patCol(S.pat[q2].color));
        g_textfit(F_BODY, px + 16, ry + 4, pw - 24, S.pat[q2].name, T->text);
        if (hit(px + 4, ry, pw - 8, rh - 3)) {
            S.curPat = q2;
            if (IN.doubleTap) U.view = V_RACK;
        }
        if (uiInput && IN.longPress && over(px + 4, ry, pw - 8, rh - 3)) {
            static const char* M[] = {"Open in channel rack", "Rename", "Color", "Clone", "Delete"};
            menuPat = q2; menu_open(patMenu, IN.x, IN.y, M, 5);
        }
    }
    g_unclip();
    if (idx > maxRows) {
        if (ibutton(px + 4, y + h - 26, 54, 22, IC_UP, 0) && patScroll > 0) patScroll--;
        if (ibutton(px + 62, y + h - 26, 54, 22, IC_DOWN, 0) && patScroll < idx - maxRows) patScroll++;
    }
    // tracks
    float hx = x + pw, hw = 100, gx = hx + hw, gw = x + w - gx - 6, ry0 = y + 40 + 22, trH = 38;
    int visT = (int)((h - 62) / trH) + 1;
    plTrackScroll = clampf(plTrackScroll + IN.ly * 0.15f, 0, NTRACKS - visT + 1 > 0 ? NTRACKS - visT + 1 : 0);
    plX = clampf(plX + IN.lx * 20 / plZoom * 0.1f, 0, MAX_BARS * BAR_TICKS);
    if (IN.ry < -0.4f || IN.ry > 0.4f) plZoom = clampf(plZoom * (1 - IN.ry * 0.03f), 0.03f, 0.8f);
    int firstT = (int)plTrackScroll;
    #define PX(t) (gx + ((t) - plX) * plZoom)
    // ruler
    g_rect(gx, y + 40, gw, 22, T->bg2);
    int songEnd = song_end_tick();
    float barPx = BAR_TICKS * plZoom;
    int every = barPx < 14 ? 8 : barPx < 28 ? 4 : barPx < 50 ? 2 : 1;
    if (S.loopOn) { float a = PX(S.loopStart), b = PX(S.loopEnd); g_rect(fmaxf(a, gx), y + 56, fminf(b, gx + gw) - fmaxf(a, gx), 5, col_a(T->accent, 140)); }
    g_clip(gx, y + 40, gw, h);
    for (int b = (int)(plX / BAR_TICKS); PX(b * BAR_TICKS) < gx + gw; b++) {
        float bx = PX(b * BAR_TICKS);
        if (b % every == 0) { char s[16]; sprintf(s, "%d", b + 1); g_text(F_SMALL, bx + 3, y + 43, s, b * BAR_TICKS < songEnd ? T->text : T->dim); }
        g_rect(bx, y + 56, 1, 6, T->border);
    }
    g_unclip();
    if (hit(gx, y + 40, gw, 22)) { int t2 = (int)((IN.x - gx) / plZoom + plX); transport_set_pos(t2 / BAR_TICKS * BAR_TICKS); }
    if (uiInput && IN.longPress && over(gx, y + 40, gw, 22)) {
        static const char* M[] = {"Loop starts here", "Loop ends here", "Loop off", "Insert bar here", "Delete bar here"};
        rulerTick = (int)((IN.x - gx) / plZoom + plX) / BAR_TICKS * BAR_TICKS;
        menu_open(rulerMenu, IN.x, IN.y, M, 5);
    }
    // track rows
    g_clip(hx, ry0, w, h - 62);
    for (int k = 0; k < visT && firstT + k < NTRACKS; k++) {
        int t = firstT + k;
        float ty = ry0 + k * trH;
        g_roundg(hx + 2, ty + 1, hw - 4, trH - 3, T->radius, T->panel2, T->panel);
        g_textfit(F_BOLD, hx + 8, ty + 4, hw - 30, S.trk[t].name, S.trk[t].mute ? T->dim : T->text);
        if (led(!S.trk[t].mute, hx + hw - 14, ty + trH / 2, 5)) { S.trk[t].mute = !S.trk[t].mute; mark_dirty(); }
        if (uiInput && IN.longPress && over(hx, ty, hw - 24, trH)) { static const char* M[] = {"Rename track", "Clear track"}; menuTrk = t; menu_open(trkMenu, IN.x, IN.y, M, 2); }
        g_rect(gx, ty, gw, trH - 1, k & 1 ? T->grid2 : T->grid1);
        for (int b = (int)(plX / BAR_TICKS); PX(b * BAR_TICKS) < gx + gw; b++) {
            float bx = PX(b * BAR_TICKS);
            g_rect(bx, ty, 1, trH - 1, b % 4 == 0 ? T->gridBar : T->gridLine);
        }
    }
    g_unclip();
    // clips
    g_clip(gx, ry0, gw, h - 62);
    for (int i = 0; i < S.nclip; i++) {
        Clip* c = &S.clips[i];
        int k = c->track - firstT;
        if (k < 0 || k >= visT) continue;
        float cx = PX(c->start), cw = c->len * plZoom, cy = ry0 + k * trH;
        if (cx > gx + gw || cx + cw < gx) continue;
        Col pc = patCol(S.pat[c->pat].color);
        int dim = S.trk[c->track].mute;
        g_round(cx + 1, cy + 2, cw - 2, trH - 5, 4, col_a(col_shade(pc, -.45f), dim ? 110 : 255));
        g_round(cx + 1, cy + 2, cw - 2, 13, 4, col_a(pc, dim ? 120 : 255));
        g_textfit(F_SMALL, cx + 5, cy + 2, cw - 8, S.pat[c->pat].name, col_shade(pc, -.85f));
        // mini preview of the pattern's notes
        int plen = pat_len(c->pat);
        for (int ch = 0; ch < S.nch; ch++) {
            NoteList* l = &S.pat[c->pat].nl[ch];
            for (int j = 0; j < l->count; j++) {
                Note* n = &l->n[j];
                for (int rep = 0; rep * plen < c->len; rep++) {
                    int st = rep * plen + n->pos;
                    if (st >= c->len) break;
                    float nx = cx + st * plZoom, nw = n->len * plZoom;
                    g_rect(nx + 1, cy + 17 + (ch % 8) * 2.4f, nw > 1 ? nw : 1, 1.6f, col_shade(pc, .45f));
                }
            }
        }
        if (clipDrag && clipIdx == i) g_rframe(cx + 1, cy + 2, cw - 2, trH - 5, 4, 2, T->sel);
    }
    // playhead
    float phx = PX(TR.playing && TR.songMode ? TR.tick : TR.startTick);
    if (phx >= gx && phx < gx + gw) { g_rect(phx, y + 40, 2, h - 40, T->accent); g_tri(phx - 6, y + 40, phx + 7, y + 40, phx + 1, y + 48, T->accent); }
    g_unclip();
    // interaction
    if (uiInput && IN.pressed && over(gx, ry0, gw, h - 62)) {
        int tk = (int)((IN.x - gx) / plZoom + plX), t = firstT + (int)((IN.y - ry0) / trH);
        int ci = t < NTRACKS ? clip_at(t, tk) : -1;
        if (plTool == 1) { undo_push("Erase clips"); clipDrag = 3; }
        else if (ci >= 0 && IN.doubleTap) { S.curPat = S.clips[ci].pat; U.view = V_RACK; }
        else if (ci >= 0) {
            undo_push("Move clip");
            Clip* c = &S.clips[ci];
            clipIdx = ci; clipOrigStart = c->start; clipOrigTrack = c->track; clipAnchorT = tk; clipAnchorTrack = t;
            clipDrag = IN.x > PX(c->start + c->len) - 10 ? 2 : 1;
            S.curPat = c->pat;
        } else if (plTool == 0 && t < NTRACKS) {
            undo_push("Add clip");
            int st = tk / BAR_TICKS * BAR_TICKS;
            clipIdx = clip_add(t, st, S.curPat); clipDrag = 1; clipOrigStart = st; clipOrigTrack = t; clipAnchorT = tk; clipAnchorTrack = t;
            mark_dirty();
        }
    }
    if (uiInput && IN.longPress && over(gx, ry0, gw, h - 62) && clipDrag == 1) {
        static const char* M[] = {"Open pattern", "Make unique (clone)", "Delete"};
        menu_open(clipMenu, IN.x, IN.y, M, 3); clipDrag = 0;
    }
    if (IN.down && clipDrag) {
        int tk = (int)((IN.x - gx) / plZoom + plX), t = firstT + (int)((IN.y - ry0) / trH);
        if (clipDrag == 3) { int t2 = t < NTRACKS ? clip_at(t, tk) : -1; if (t2 >= 0) { clip_del(t2); mark_dirty(); } }
        else if (clipIdx < S.nclip) {
            Clip* c = &S.clips[clipIdx];
            int snap = plZoom > 0.2f ? PPQ : BAR_TICKS;
            if (clipDrag == 1) {
                int ns = clipOrigStart + (int)roundf((tk - clipAnchorT) / (float)snap) * snap;
                c->start = ns < 0 ? 0 : ns;
                c->track = clampi(clipOrigTrack + t - clipAnchorTrack, 0, NTRACKS - 1);
            } else {
                int nl = ((tk - c->start) / snap + 1) * snap;
                c->len = nl < snap ? snap : nl;
            }
            mark_dirty();
        }
    }
    if (IN.released) clipDrag = 0;
    int r;
    if ((r = menu_result(clipMenu)) >= 0 && clipIdx < S.nclip) {
        Clip* c = &S.clips[clipIdx];
        if (r == 0) { S.curPat = c->pat; U.view = V_RACK; }
        else if (r == 1) {
            int np = song_new_pattern();
            if (np >= 0) {
                undo_push("Make unique");
                Pattern* A = &S.pat[c->pat]; Pattern* B = &S.pat[np];
                B->len = A->len; B->color = (A->color + 3) % 12; snprintf(B->name, 24, "%.18s b", A->name);
                for (int ch = 0; ch < S.nch; ch++) for (int j = 0; j < A->nl[ch].count; j++) { Note* n = &A->nl[ch].n[j]; note_add(np, ch, n->pos, n->len, n->key, n->vel); }
                c->pat = np; S.curPat = np;
            }
        } else { undo_push("Delete clip"); clip_del(clipIdx); }
    }
    if ((r = menu_result(patMenu)) >= 0) {
        int q2 = menuPat;
        if (r == 0) { S.curPat = q2; U.view = V_RACK; }
        else if (r == 1) kb_open("Pattern name", S.pat[q2].name, 23, 310);
        else if (r == 2) { S.pat[q2].color = (S.pat[q2].color + 1) % 12; mark_dirty(); }
        else if (r == 3) {
            int np = song_new_pattern();
            if (np >= 0) {
                undo_push("Clone pattern");
                Pattern* A = &S.pat[q2]; Pattern* B = &S.pat[np];
                B->len = A->len; B->color = A->color; snprintf(B->name, 24, "%.18s 2", A->name);
                for (int ch = 0; ch < S.nch; ch++) for (int j = 0; j < A->nl[ch].count; j++) { Note* n = &A->nl[ch].n[j]; note_add(np, ch, n->pos, n->len, n->key, n->vel); }
            }
        } else if (r == 4) {
            int used = 0; for (int k = 0; k < MAX_PAT; k++) used += S.pat[k].used;
            if (used > 1) {
                undo_push("Delete pattern");
                song_lock();
                for (int i = S.nclip - 1; i >= 0; i--) if (S.clips[i].pat == q2) S.clips[i] = S.clips[--S.nclip];
                for (int ch = 0; ch < MAX_CH; ch++) S.pat[q2].nl[ch].count = 0;
                S.pat[q2].used = 0;
                song_unlock();
                for (int k = 0; k < MAX_PAT; k++) if (S.pat[k].used) { S.curPat = k; break; }
            } else toast("A song needs at least one pattern");
        }
    }
    if ((r = menu_result(rulerMenu)) >= 0) {
        if (r == 0) { S.loopStart = rulerTick; if (S.loopEnd <= rulerTick) S.loopEnd = rulerTick + BAR_TICKS * 4; S.loopOn = 1; }
        else if (r == 1) { S.loopEnd = rulerTick + BAR_TICKS; if (S.loopStart >= S.loopEnd) S.loopStart = 0; S.loopOn = 1; }
        else if (r == 2) S.loopOn = 0;
        else { undo_push(r == 3 ? "Insert bar" : "Delete bar"); for (int i = S.nclip - 1; i >= 0; i--) { Clip* c = &S.clips[i]; if (c->start >= rulerTick + (r == 4 ? BAR_TICKS : 0)) c->start += r == 3 ? BAR_TICKS : -BAR_TICKS; else if (r == 4 && c->start >= rulerTick) clip_del(i); } }
        mark_dirty();
    }
    if ((r = menu_result(trkMenu)) >= 0) {
        if (r == 0) kb_open("Track name", S.trk[menuTrk].name, 15, 320);
        else { undo_push("Clear track"); for (int i = S.nclip - 1; i >= 0; i--) if (S.clips[i].track == menuTrk) clip_del(i); }
    }
    hint(plTool == 0 ? "Tap to place the selected pattern. Drag clips to move, drag their end to resize." : plTool == 1 ? "Erase: drag over clips" : "Drag clips to move them");
}
