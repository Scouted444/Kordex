// Song model, editing helpers, binary project format, undo/redo and demo songs.
#include "app.h"

Song S;

void song_lock(void) { SDL_LockAudio(); }
void song_unlock(void) { SDL_UnlockAudio(); }

// ------------------------------------------------------------------ basics
static void nl_free(NoteList* l) { free(l->n); l->n = 0; l->count = l->cap = 0; }

void song_free(void) {
    for (int p = 0; p < MAX_PAT; p++) for (int c = 0; c < MAX_CH; c++) nl_free(&S.pat[p].nl[c]);
    free(S.clips);
    memset(&S, 0, sizeof S);
}

void song_init_empty(void) {
    song_free();
    strcpy(S.title, "Untitled");
    strcpy(S.author, "Me");
    S.bpm = 120;
    S.masterVol = 100;
    S.swing = 0;
    for (int t = 0; t < NTRACKS; t++) { sprintf(S.trk[t].name, "Track %d", t + 1); S.trk[t].color = t % 12; }
    for (int m = 0; m < NMIX; m++) {
        MixTrack* M = &S.mix[m];
        if (m) sprintf(M->name, "Insert %d", m); else strcpy(M->name, "Master");
        M->vol = 100; M->pan = 64;
    }
    S.pat[0].used = 1;
    strcpy(S.pat[0].name, "Pattern 1");
    S.loopStart = 0; S.loopEnd = BAR_TICKS * 4;
}

int song_new_channel(int gen, const char* name) {
    if (S.nch >= MAX_CH) return -1;
    song_lock();
    int i = S.nch++;
    Channel* c = &S.ch[i];
    memset(c, 0, sizeof *c);
    strncpy(c->name, name ? name : GENS[gen].name, 23);
    c->vol = 100; c->pan = 64; c->color = i % 12;
    c->mix = clampi(i + 1, 1, NMIX - 1);
    gen_defaults(c, gen);
    song_unlock();
    eng_channel_changed(i);
    return i;
}

void song_delete_channel(int ch) {
    if (ch < 0 || ch >= S.nch) return;
    song_lock();
    eng_all_off();
    for (int p = 0; p < MAX_PAT; p++) {
        nl_free(&S.pat[p].nl[ch]);
        memmove(&S.pat[p].nl[ch], &S.pat[p].nl[ch + 1], sizeof(NoteList) * (MAX_CH - ch - 1));
        memset(&S.pat[p].nl[MAX_CH - 1], 0, sizeof(NoteList));
    }
    memmove(&S.ch[ch], &S.ch[ch + 1], sizeof(Channel) * (S.nch - ch - 1));
    S.nch--;
    song_unlock();
    for (int c = 0; c < S.nch; c++) eng_channel_changed(c);
}

void song_clone_channel(int ch) {
    if (S.nch >= MAX_CH || ch < 0 || ch >= S.nch) return;
    int n = song_new_channel(S.ch[ch].gen, S.ch[ch].name);
    if (n < 0) return;
    song_lock();
    S.ch[n] = S.ch[ch];
    if (strlen(S.ch[n].name) < 20) strcat(S.ch[n].name, " 2");
    song_unlock();
    eng_channel_changed(n);
}

int song_new_pattern(void) {
    for (int p = 0; p < MAX_PAT; p++)
        if (!S.pat[p].used) {
            S.pat[p].used = 1; S.pat[p].len = 0; S.pat[p].color = p % 12;
            sprintf(S.pat[p].name, "Pattern %d", p + 1);
            return p;
        }
    return -1;
}

int pat_len(int p) {
    Pattern* P = &S.pat[p];
    if (P->len > 0) return P->len;
    int end = 0;
    for (int c = 0; c < S.nch; c++)
        for (int i = 0; i < P->nl[c].count; i++) { int e = P->nl[c].n[i].pos + P->nl[c].n[i].len; if (e > end) end = e; }
    int bars = (end + BAR_TICKS - 1) / BAR_TICKS;
    return (bars < 1 ? 1 : bars) * BAR_TICKS;
}

int song_end_tick(void) {
    int e = 0;
    for (int i = 0; i < S.nclip; i++) { int x = S.clips[i].start + S.clips[i].len; if (x > e) e = x; }
    return e;
}

int note_add(int p, int ch, int pos, int len, int key, int vel) {
    if (p < 0 || p >= MAX_PAT || ch < 0 || ch >= S.nch) return -1;
    NoteList* l = &S.pat[p].nl[ch];
    song_lock();
    if (l->count >= l->cap) {
        int nc = l->cap ? l->cap * 2 : 16;
        Note* nn = (Note*)realloc(l->n, sizeof(Note) * nc);
        if (!nn) { song_unlock(); return -1; }
        l->n = nn; l->cap = nc;
    }
    Note* n = &l->n[l->count];
    n->pos = pos < 0 ? 0 : pos; n->len = len < 1 ? 1 : len; n->key = clampi(key, 0, 127); n->vel = clampi(vel, 1, 127); n->pan = 64; n->sel = 0;
    int idx = l->count++;
    S.pat[p].used = 1;
    song_unlock();
    return idx;
}

void note_del(int p, int ch, int idx) {
    NoteList* l = &S.pat[p].nl[ch];
    if (idx < 0 || idx >= l->count) return;
    song_lock();
    l->n[idx] = l->n[--l->count];
    song_unlock();
}

void notes_clear(int p, int ch) { song_lock(); S.pat[p].nl[ch].count = 0; song_unlock(); }

int clip_add(int track, int start, int pat) {
    song_lock();
    if (S.nclip >= S.clipCap) {
        int nc = S.clipCap ? S.clipCap * 2 : 64;
        Clip* c = (Clip*)realloc(S.clips, sizeof(Clip) * nc);
        if (!c) { song_unlock(); return -1; }
        S.clips = c; S.clipCap = nc;
    }
    Clip* c = &S.clips[S.nclip];
    c->track = track; c->start = start < 0 ? 0 : start; c->pat = pat; c->len = pat_len(pat);
    int i = S.nclip++;
    song_unlock();
    return i;
}

void clip_del(int idx) {
    if (idx < 0 || idx >= S.nclip) return;
    song_lock();
    S.clips[idx] = S.clips[--S.nclip];
    song_unlock();
}

int clip_at(int track, int tick) {
    for (int i = S.nclip - 1; i >= 0; i--) {
        Clip* c = &S.clips[i];
        if (c->track == track && tick >= c->start && tick < c->start + c->len) return i;
    }
    return -1;
}

// ------------------------------------------------------------------ serialization
typedef struct { u8* d; int n, cap; } Buf;
static void put(Buf* b, const void* p, int n) {
    if (b->n + n > b->cap) { b->cap = (b->n + n) * 2 + 1024; b->d = (u8*)realloc(b->d, b->cap); }
    memcpy(b->d + b->n, p, n); b->n += n;
}
static void put32(Buf* b, s32 v) { put(b, &v, 4); }

#define MAGIC "KDX1"
int song_save_mem(u8** out) {
    Buf b = {0};
    put(&b, MAGIC, 4);
    put32(&b, 1);
    put(&b, S.title, sizeof S.title); put(&b, S.author, sizeof S.author);
    put(&b, &S.bpm, 4);
    put(&b, &S.swing, 1); put(&b, &S.masterVol, 1); put(&b, &S.curPat, 1); put(&b, &S.pad, 1);
    put32(&b, S.loopOn); put32(&b, S.loopStart); put32(&b, S.loopEnd);
    put32(&b, S.nch);
    put32(&b, sizeof(Channel));
    put(&b, S.ch, sizeof(Channel) * S.nch);
    put32(&b, sizeof(Track)); put(&b, S.trk, sizeof S.trk);
    put32(&b, sizeof(MixTrack)); put(&b, S.mix, sizeof S.mix);
    int np = 0;
    for (int p = 0; p < MAX_PAT; p++) if (S.pat[p].used) np++;
    put32(&b, np);
    for (int p = 0; p < MAX_PAT; p++) {
        Pattern* P = &S.pat[p];
        if (!P->used) continue;
        put32(&b, p); put(&b, P->name, sizeof P->name); put(&b, &P->color, 1); put32(&b, P->len);
        int nc = 0;
        for (int c = 0; c < S.nch; c++) if (P->nl[c].count) nc++;
        put32(&b, nc);
        for (int c = 0; c < S.nch; c++) {
            if (!P->nl[c].count) continue;
            put32(&b, c); put32(&b, P->nl[c].count);
            put(&b, P->nl[c].n, sizeof(Note) * P->nl[c].count);
        }
    }
    put32(&b, S.nclip);
    put(&b, S.clips, sizeof(Clip) * S.nclip);
    *out = b.d;
    return b.n;
}

typedef struct { const u8* d; int n, p, bad; } Rd;
static void get(Rd* r, void* out, int n) {
    if (r->p + n > r->n) { r->bad = 1; memset(out, 0, n); return; }
    memcpy(out, r->d + r->p, n); r->p += n;
}
static s32 get32(Rd* r) { s32 v; get(r, &v, 4); return v; }

int song_load_mem(const u8* d, int n) {
    Rd r = {d, n, 0, 0};
    char m[4]; get(&r, m, 4);
    if (memcmp(m, MAGIC, 4) || get32(&r) != 1) return -1;
    song_lock();
    eng_all_off();
    song_init_empty();
    get(&r, S.title, sizeof S.title); get(&r, S.author, sizeof S.author);
    S.title[31] = 0; S.author[23] = 0;
    get(&r, &S.bpm, 4);
    get(&r, &S.swing, 1); get(&r, &S.masterVol, 1); get(&r, &S.curPat, 1); get(&r, &S.pad, 1);
    S.loopOn = get32(&r); S.loopStart = get32(&r); S.loopEnd = get32(&r);
    S.nch = clampi(get32(&r), 0, MAX_CH);
    if (get32(&r) != (s32)sizeof(Channel)) r.bad = 1;
    get(&r, S.ch, sizeof(Channel) * S.nch);
    if (get32(&r) != (s32)sizeof(Track)) r.bad = 1;
    get(&r, S.trk, sizeof S.trk);
    if (get32(&r) != (s32)sizeof(MixTrack)) r.bad = 1;
    get(&r, S.mix, sizeof S.mix);
    memset(&S.pat[0], 0, sizeof(Pattern));
    int np = get32(&r);
    for (int k = 0; k < np && !r.bad; k++) {
        int p = get32(&r);
        if (p < 0 || p >= MAX_PAT) { r.bad = 1; break; }
        Pattern* P = &S.pat[p];
        P->used = 1;
        get(&r, P->name, sizeof P->name); P->name[23] = 0;
        get(&r, &P->color, 1); P->len = get32(&r);
        int nc = get32(&r);
        for (int j = 0; j < nc && !r.bad; j++) {
            int c = get32(&r), cnt = get32(&r);
            if (c < 0 || c >= MAX_CH || cnt < 0 || cnt > 100000) { r.bad = 1; break; }
            NoteList* l = &P->nl[c];
            l->n = (Note*)malloc(sizeof(Note) * (cnt + 8)); l->cap = cnt + 8; l->count = cnt;
            get(&r, l->n, sizeof(Note) * cnt);
        }
    }
    int nclip = get32(&r);
    if (nclip > 0 && nclip < 100000 && !r.bad) {
        S.clips = (Clip*)malloc(sizeof(Clip) * (nclip + 16)); S.clipCap = nclip + 16; S.nclip = nclip;
        get(&r, S.clips, sizeof(Clip) * nclip);
    }
    if (!S.pat[0].used && np == 0) { S.pat[0].used = 1; strcpy(S.pat[0].name, "Pattern 1"); }
    if (S.bpm < 20 || S.bpm > 400) S.bpm = 120;
    song_unlock();
    for (int c = 0; c < S.nch; c++) eng_channel_changed(c);
    eng_reset_fx();
    return r.bad ? -2 : 0;
}

int song_save_file(const char* path) {
    u8* d; int n = song_save_mem(&d);
    FILE* f = fopen(path, "wb");
    if (!f) { free(d); return -1; }
    int ok = fwrite(d, 1, n, f) == (size_t)n;
    fclose(f); free(d);
    return ok ? 0 : -1;
}

int song_load_file(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 64 * 1024 * 1024) { fclose(f); return -1; }
    u8* d = (u8*)malloc(n);
    int got = (int)fread(d, 1, n, f);
    fclose(f);
    int r = got == n ? song_load_mem(d, n) : -1;
    free(d);
    return r;
}

// ------------------------------------------------------------------ undo / redo
#define NUNDO 40
typedef struct { u8* d; int n; char what[32]; } Snap;
static Snap und[NUNDO], red[NUNDO];
static int nund, nred;
static void snap_free(Snap* s) { free(s->d); s->d = 0; }
static Snap take(const char* what) { Snap s; s.n = song_save_mem(&s.d); strncpy(s.what, what, 31); s.what[31] = 0; return s; }

void undo_push(const char* what) {
    if (nund == NUNDO) { snap_free(&und[0]); memmove(und, und + 1, sizeof(Snap) * (NUNDO - 1)); nund--; }
    und[nund++] = take(what);
    for (int i = 0; i < nred; i++) snap_free(&red[i]);
    nred = 0;
}
int undo(void) {
    if (!nund) return 0;
    Snap cur = take(und[nund - 1].what);
    if (nred == NUNDO) { snap_free(&red[0]); memmove(red, red + 1, sizeof(Snap) * (NUNDO - 1)); nred--; }
    red[nred++] = cur;
    Snap s = und[--nund];
    int playing = TR.playing; double t = TR.tick;
    song_load_mem(s.d, s.n);
    TR.playing = playing; TR.tick = t;
    snap_free(&s);
    return 1;
}
int redo(void) {
    if (!nred) return 0;
    Snap cur = take(red[nred - 1].what);
    und[nund++] = cur;
    Snap s = red[--nred];
    int playing = TR.playing; double t = TR.tick;
    song_load_mem(s.d, s.n);
    TR.playing = playing; TR.tick = t;
    snap_free(&s);
    return 1;
}
const char* undo_label(void) { return nund ? und[nund - 1].what : 0; }

// ------------------------------------------------------------------ demo songs (original)
const char* DEMO_NAMES[NDEMO] = {"Neon Drive", "Lo-Fi Sunday", "Arcade Rush"};

static int presetByName(const char* n) {
    for (int i = 0; i < NPRESETS; i++) if (!strcmp(PRESETS[i].name, n)) return i;
    return 0;
}
static int addPresetCh(const char* preset, const char* name, int mix) {
    int pr = presetByName(preset);
    int c = song_new_channel(PRESETS[pr].gen, name);
    preset_apply(&S.ch[c], pr);
    S.ch[c].mix = mix;
    eng_channel_changed(c);
    return c;
}
static int addSampleCh(const char* sample, const char* name, int mix) {
    int c = song_new_channel(GEN_SAMPLER, name);
    for (int i = 0; i < NSAMPLES; i++) if (!strcmp(SAMPLES[i].name, sample)) S.ch[c].sample = i;
    S.ch[c].mix = mix;
    eng_channel_changed(c);
    return c;
}
static void steps(int p, int ch, const char* s, int vel) {
    int n = (int)strlen(s);
    for (int i = 0; i < n; i++)
        if (s[i] != '.' && s[i] != ' ') note_add(p, ch, i * STEP_TICKS, STEP_TICKS, 60, s[i] == 'X' ? 127 : s[i] == 'o' ? vel * 2 / 3 : vel);
}
static void nt(int p, int ch, int step, int len, int key, int vel) { note_add(p, ch, step * STEP_TICKS, len * STEP_TICKS, key, vel); }
static void chordAt(int p, int ch, int step, int len, const int* keys, int n, int vel) { for (int i = 0; i < n; i++) nt(p, ch, step, len, keys[i], vel); }
static int pat(const char* name, int bars) {
    int p = song_new_pattern();
    if (p == 0 && S.pat[0].nl[0].count == 0) {}
    strncpy(S.pat[p].name, name, 23);
    S.pat[p].len = bars * BAR_TICKS;
    return p;
}
static void place(int track, int bar, int p, int times) {
    for (int i = 0; i < times; i++) clip_add(track, (bar + i * (pat_len(p) / BAR_TICKS)) * BAR_TICKS, p);
}
static void fx(int m, int slot, int type, const u8* p, int n, int mix) {
    FxSlot* f = &S.mix[m].fx[slot];
    fx_defaults(f, type);
    for (int i = 0; i < n; i++) f->p[i] = p[i];
    f->mix = mix;
}

void demo_load(int which) {
    song_lock();
    eng_all_off();
    song_init_empty();
    S.pat[0].used = 0;
    song_unlock();
    if (which == 0) {   // ---------------- Neon Drive: synthwave, 104 BPM
        strcpy(S.title, "Neon Drive"); S.bpm = 104;
        int kick = addSampleCh("Kick Big", "Kick", 1), snare = addSampleCh("Snare Gated", "Snare", 2);
        int hat = addSampleCh("Hat Closed", "Hats", 3), clap = addSampleCh("Clap", "Clap", 2);
        int bass = addPresetCh("Analog Bass", "Bass", 4), pad = addPresetCh("Vowel Pad", "Pad", 5);
        int lead = addPresetCh("Supersaw", "Lead", 6), arp = addPresetCh("Glass Pluck", "Arp", 7);
        strcpy(S.mix[1].name, "Kick"); strcpy(S.mix[2].name, "Snare"); strcpy(S.mix[3].name, "Hats");
        strcpy(S.mix[4].name, "Bass"); strcpy(S.mix[5].name, "Pad"); strcpy(S.mix[6].name, "Lead"); strcpy(S.mix[7].name, "Arp");
        int beat = pat("Drums", 1), fill = pat("Fill", 1);
        steps(beat, kick, "x...x...x...x...", 120); steps(beat, snare, "....x.......x...", 110);
        steps(beat, hat, "o.x.o.x.o.x.o.xx", 90); steps(beat, clap, "....x.......x..o", 70);
        steps(fill, kick, "x...x...x.x.x...", 120); steps(fill, snare, "....x...x.xoxxXX", 100); steps(fill, hat, "o.x.o.x.........", 90);
        int prog[4] = {45, 41, 48, 43};   // Am F C G
        static const int CH[4][3] = {{57, 60, 64}, {57, 60, 65}, {55, 60, 64}, {55, 59, 62}};
        int bp = pat("Bassline", 4), pp = pat("Pads", 4), lp = pat("Lead", 4), ap = pat("Arp", 4);
        for (int b = 0; b < 4; b++) {
            for (int e = 0; e < 8; e++) nt(bp, bass, b * 16 + e * 2, 2, prog[b] - 12 + (e & 1 ? 12 : 0), e & 1 ? 90 : 115);
            chordAt(pp, pad, b * 16, 16, CH[b], 3, 85);
            for (int s = 0; s < 16; s++) nt(ap, arp, b * 16 + s, 1, CH[b][s % 3] + 12 * ((s / 3) & 1), s % 4 ? 80 : 110);
        }
        static const int mel[] = {76, 0, 74, 72, 0, 69, 0, 72, 74, 0, 76, 0, 79, 0, 76, 74};
        for (int b = 0; b < 4; b++)
            for (int s = 0; s < 16; s++) if (mel[s] && (b != 3 || s < 12)) nt(lp, lead, b * 16 + s, s == 12 ? 4 : 2, mel[s] + (b == 2 ? -2 : 0), 105);
        strcpy(S.trk[0].name, "Drums"); strcpy(S.trk[1].name, "Bass"); strcpy(S.trk[2].name, "Pads"); strcpy(S.trk[3].name, "Lead"); strcpy(S.trk[4].name, "Arp");
        place(2, 0, pp, 6); place(4, 4, ap, 5);
        place(0, 4, beat, 11); place(0, 15, fill, 1); place(0, 16, beat, 7); place(0, 23, fill, 1);
        place(1, 8, bp, 4); place(3, 12, lp, 3);
        static const u8 rv[] = {90, 60, 100}, dl[] = {4, 55, 1, 60};
        fx(5, 0, FX_REVERB, rv, 3, 70); fx(6, 0, FX_DELAY, dl, 4, 35); fx(6, 1, FX_REVERB, rv, 3, 40); fx(7, 0, FX_DELAY, dl, 4, 45);
        fx(0, 0, FX_COMP, (const u8[]){105, 30, 25, 50, 62}, 5, 127);
        S.loopEnd = BAR_TICKS * 24;
    } else if (which == 1) {   // ---------------- Lo-Fi Sunday: 82 BPM, swing
        strcpy(S.title, "Lo-Fi Sunday"); S.bpm = 82; S.swing = 45;
        int kick = addSampleCh("Kick Soft", "Kick", 1), snare = addSampleCh("Snare Brush", "Snare", 2);
        int hat = addSampleCh("Hat Closed", "Hats", 2), shk = addSampleCh("Shaker", "Shaker", 2);
        int keys = addPresetCh("Rhodes-ish", "Keys", 3), bass = addPresetCh("Bass Pluck", "Bass", 4), gtr = addPresetCh("Nylon", "Guitar", 5);
        strcpy(S.mix[1].name, "Kick"); strcpy(S.mix[2].name, "Kit"); strcpy(S.mix[3].name, "Keys"); strcpy(S.mix[4].name, "Bass"); strcpy(S.mix[5].name, "Guitar");
        int beat = pat("Boom Bap", 2);
        steps(beat, kick, "x......x..x.....x.......x.x.....", 110); steps(beat, snare, "....x.......x.......x.......x...", 95);
        steps(beat, hat, "x.x.x.x.x.x.x.xxx.x.x.x.x.x.x.x.", 70); steps(beat, shk, "..o...o...o...o...o...o...o...o.", 80);
        static const int CH[4][4] = {{50, 53, 57, 60}, {55, 59, 62, 65}, {48, 52, 55, 59}, {57, 60, 64, 67}};   // Dm7 G7 Cmaj7 Am7
        int kp = pat("Chords", 4), bp = pat("Bass", 4), gp = pat("Guitar", 4);
        for (int b = 0; b < 4; b++) {
            chordAt(kp, keys, b * 16, 6, CH[b], 4, 80);
            chordAt(kp, keys, b * 16 + 10, 4, CH[b], 4, 65);
            nt(bp, bass, b * 16, 6, CH[b][0] - 12, 110); nt(bp, bass, b * 16 + 7, 2, CH[b][0] - 12, 85); nt(bp, bass, b * 16 + 11, 4, CH[b][2] - 12, 90);
            for (int s = 0; s < 4; s++) nt(gp, gtr, b * 16 + 2 + s * 3, 3, CH[b][(s + 1) % 4] + 12, 75 + s * 5);
        }
        strcpy(S.trk[0].name, "Beat"); strcpy(S.trk[1].name, "Keys"); strcpy(S.trk[2].name, "Bass"); strcpy(S.trk[3].name, "Guitar");
        place(1, 0, kp, 5); place(0, 4, beat, 8); place(2, 4, bp, 4); place(3, 12, gp, 2);
        fx(2, 0, FX_CRUSH, (const u8[]){80, 30}, 2, 60);
        fx(3, 0, FX_CHORUS, (const u8[]){30, 70}, 2, 60); fx(3, 1, FX_REVERB, (const u8[]){80, 80, 90}, 3, 55);
        fx(5, 0, FX_DELAY, (const u8[]){5, 45, 0, 40}, 4, 30);
        fx(0, 0, FX_FILTER, (const u8[]){0, 108, 20, 0, 0}, 5, 127);
        fx(0, 1, FX_CRUSH, (const u8[]){100, 10}, 2, 25);
        S.loopEnd = BAR_TICKS * 20;
    } else {   // ---------------- Arcade Rush: chiptune, 150 BPM
        strcpy(S.title, "Arcade Rush"); S.bpm = 150;
        int kick = addPresetCh("Chip Kick", "Kick", 1), sn = addPresetCh("Chip Snare", "Snare", 1), hat = addPresetCh("Chip Hat", "Hat", 1);
        int bass = addPresetCh("Chip Bass", "Tri Bass", 2), lead = addPresetCh("Chip Lead", "Lead", 3), arp = addPresetCh("Chip Arp", "Arp", 4);
        strcpy(S.mix[1].name, "Drums"); strcpy(S.mix[2].name, "Bass"); strcpy(S.mix[3].name, "Lead"); strcpy(S.mix[4].name, "Arp");
        int beat = pat("Beat", 1);
        steps(beat, kick, "x.....x...x.....", 120); steps(beat, sn, "....x.......x..x", 110); steps(beat, hat, "x.x.x.x.x.x.x.x.", 80);
        int roots[4] = {48, 44, 46, 43};   // C Ab Bb G
        int bp = pat("Bass", 4), ap = pat("Arps", 4), lp = pat("Melody", 4);
        static const int Q[4][3] = {{60, 63, 67}, {56, 60, 63}, {58, 62, 65}, {55, 59, 62}};
        for (int b = 0; b < 4; b++) {
            for (int e = 0; e < 8; e++) nt(bp, bass, b * 16 + e * 2, 2, roots[b] - 12 + (e % 4 == 3 ? 12 : 0), 110);
            for (int s = 0; s < 16; s++) nt(ap, arp, b * 16 + s, 1, Q[b][s % 3] + 12, 90);
        }
        static const int mel[2][16] = {{72, 0, 75, 0, 79, 0, 77, 75, 74, 0, 75, 0, 72, 0, 0, 0}, {68, 0, 72, 0, 75, 0, 77, 0, 74, 0, 70, 0, 71, 0, 74, 0}};
        for (int b = 0; b < 4; b++) for (int s = 0; s < 16; s++) if (mel[b & 1][s]) nt(lp, lead, b * 16 + s, 2, mel[b & 1][s], 110);
        strcpy(S.trk[0].name, "Drums"); strcpy(S.trk[1].name, "Bass"); strcpy(S.trk[2].name, "Arps"); strcpy(S.trk[3].name, "Melody");
        place(2, 0, ap, 5); place(1, 4, bp, 4); place(0, 4, beat, 16); place(3, 8, lp, 3);
        fx(3, 0, FX_DELAY, (const u8[]){3, 40, 1, 50}, 4, 30);
        fx(4, 0, FX_REVERB, (const u8[]){50, 50, 100}, 3, 25);
        S.loopEnd = BAR_TICKS * 20;
    }
    S.curPat = 0;
    for (int p = 0; p < MAX_PAT; p++) if (S.pat[p].used) { S.curPat = p; break; }
    TR.songMode = 1;
    TR.tick = TR.startTick = 0;
    eng_reset_fx();
}
