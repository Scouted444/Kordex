// Real-time audio engine: voices for all 7 generators, sample-accurate
// sequencer, mixer with insert effects, metering and offline WAV export.
#include "app.h"

Transport TR;
volatile float meterL[NMIX], meterR[NMIX], chMeter[MAX_CH];
float SCOPE[512];
volatile int scopePos;
static int pendingTick = -1, exporting;

#define MAXV 48
#define BLOCK 32
#define PI2 6.2831853f

static inline float tsec(int v, float mx) { float u = v / 127.f; return u * u * mx + 0.0015f; }
static inline float ffloor(float x) { int i = (int)x; return (float)(x < i ? i - 1 : i); }
static inline float fastTanh(float x) { if (x < -3) return -1; if (x > 3) return 1; float x2 = x * x; return x * (27 + x2) / (27 + 9 * x2); }
static u32 nrng = 22222;
static inline float noise(void) { nrng = nrng * 1664525u + 1013904223u; return (float)(s32)nrng * (1.f / 2147483648.f); }
static float SINT[2049];
static inline float sinTab(float ph) { ph -= ffloor(ph); float x = ph * 2048; int i = (int)x; float f = x - i; return SINT[i] + (SINT[i + 1] - SINT[i]) * f; }

// ------------------------------------------------------------------ wavetables with band-limited mip levels
#define NLVL 4
static const int LVLH[NLVL] = {28, 12, 6, 2};
typedef float WTab[16][NLVL][256];
static WTab* builtinWT;            // [6]
static WTab* customWT[MAX_CH];     // per channel drawn wave
static void buildMips(WTab* out, const float src[16][256], int frames) {
    static float cs[256], sn[256]; static int init;
    if (!init) { for (int i = 0; i < 256; i++) { cs[i] = cosf(PI2 * i / 256); sn[i] = sinf(PI2 * i / 256); } init = 1; }
    for (int f = 0; f < 16; f++) {
        const float* w = src[f < frames ? f : frames - 1];
        float re[29], im[29];
        for (int h = 1; h <= 28; h++) {
            float r = 0, m = 0;
            for (int i = 0; i < 256; i++) { int k = (h * i) & 255; r += w[i] * cs[k]; m += w[i] * sn[k]; }
            re[h] = r / 128; im[h] = m / 128;
        }
        float pk = 1e-6f;
        for (int l = 0; l < NLVL; l++)
            for (int i = 0; i < 256; i++) {
                float v = 0;
                for (int h = 1; h <= LVLH[l]; h++) { int k = (h * i) & 255; v += re[h] * cs[k] + im[h] * sn[k]; }
                (*out)[f][l][i] = v;
                if (l == 0 && fabsf(v) > pk) pk = fabsf(v);
            }
        for (int l = 0; l < NLVL; l++) for (int i = 0; i < 256; i++) (*out)[f][l][i] /= pk;
    }
}
static void initWavetables(void) {
    builtinWT = (WTab*)malloc(sizeof(WTab) * 6);
    static float src[16][256];
    for (int t = 0; t < 6; t++) {
        for (int f = 0; f < 16; f++) for (int i = 0; i < 256; i++) src[f][i] = WAVETABLES[t][f][i] / 32767.f;
        buildMips(&builtinWT[t], (const float(*)[256])src, 16);
    }
}
static void buildCustom(WTab* dst, int ch) {
    static float src[16][256];
    const s8* w = S.ch[ch].wave;
    // frame f keeps progressively more detail: soft at position 0, full drawing at 100%
    for (int f = 0; f < 16; f++) {
        int k = (15 - f) * 2;
        for (int i = 0; i < 256; i++) { float a = 0; for (int d = -k; d <= k; d++) a += w[(i + d) & 255]; src[f][i] = a / (2 * k + 1) / 127.f; }
    }
    buildMips(dst, (const float(*)[256])src, 16);
}
static inline int mipFor(float hz) { float mh = 0.45f * SR / (hz > 1 ? hz : 1); return mh >= 28 ? 0 : mh >= 12 ? 1 : mh >= 6 ? 2 : 3; }

// ------------------------------------------------------------------ voice
typedef struct { float ic1, ic2, a1, a2, a3, k; int type; } Tpt;
static void tptSet(Tpt* f, float fc, float res, int type) {
    fc = clampf(fc, 20, SR * 0.45f);
    float g = tanf(3.14159265f * fc / SR), k = 2.f - 1.95f * res;
    f->a1 = 1.f / (1.f + g * (g + k)); f->a2 = g * f->a1; f->a3 = g * f->a2; f->k = k; f->type = type;
}
static inline float tptRun(Tpt* f, float v0) {
    float v3 = v0 - f->ic2, v1 = f->a1 * f->ic1 + f->a2 * v3, v2 = f->ic2 + f->a2 * f->ic1 + f->a3 * v3;
    f->ic1 = 2 * v1 - f->ic1; f->ic2 = 2 * v2 - f->ic2;
    return f->type == 0 ? v2 : f->type == 1 ? v1 : v0 - f->k * v1 - v2;
}

typedef struct { int stage; float lvl, att, dec, sus, rel; } Env;   // stage 0 atk 1 dec 2 sus 3 rel 4 done
static void envInit(Env* e, int a, int d, int s, int r) {
    e->stage = 0; e->lvl = 0;
    e->att = 1.f / (tsec(a, 2.f) * SR);
    e->dec = 1.f - expf(-1.f / (tsec(d, 1.5f) * SR * 0.3f));
    e->sus = s / 127.f;
    e->rel = 1.f - expf(-1.f / (tsec(r, 3.f) * SR * 0.3f));
}
static inline float envStep(Env* e, int n) {   // advance n samples, return level
    for (int i = 0; i < n; i++) {
        switch (e->stage) {
        case 0: e->lvl += e->att; if (e->lvl >= 1) { e->lvl = 1; e->stage = 1; } break;
        case 1: e->lvl += (e->sus - e->lvl) * e->dec; if (fabsf(e->lvl - e->sus) < 1e-4f) { e->lvl = e->sus; e->stage = 2; } break;
        case 2: break;
        case 3: e->lvl -= e->lvl * e->rel; if (e->lvl < 1e-4f) { e->lvl = 0; e->stage = 4; } break;
        }
    }
    return e->lvl;
}

typedef struct {
    int active, ch, key, vel, released, offTick, age, gen;
    float freq, gain, panL, panR, vgain;
    Env amp, env2;
    Tpt fL, fR;
    float last;                       // last amp (for click-free block ramps)
    // oscillators
    float ph[3][5], lfoPh, subPh;
    float fA[256], fB[256];
    int lastPA, lastPB;
    // sampler
    double spos, sinc;
    // fm
    float cPh, mPh, prevM, tone;
    // twang
    float* line; int lineLen; float lineFrac; int widx; float lp, g, damp;
    Tpt body;
    // thump
    int t; float tph; Tpt nf;
    // chip
    float duty; u32 lfsr; int arpIdx, arpTimer; float sweep, nzHold, nzPh;
} Voice;
static Voice V[MAXV];
static int ageCounter;
static float* twLines;

static float keyHz(int key) { return 440.f * powf(2.f, (key - 69) / 12.f); }

static Voice* allocVoice(void) {
    Voice* best = 0;
    for (int i = 0; i < MAXV; i++) if (!V[i].active) return &V[i];
    for (int i = 0; i < MAXV; i++) if (V[i].released && (!best || V[i].age < best->age)) best = &V[i];
    if (!best) for (int i = 0; i < MAXV; i++) if (!best || V[i].age < best->age) best = &V[i];
    return best;
}

static const u8 FMR2[16] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14, 16, 18, 20, 24, 28};
static const float LFOHZ[8] = {0.5f, 1, 2, 3, 4, 6, 8, 12};
static const s8 CHORDS[8][4] = {{0}, {0, 4, 7, 0}, {0, 3, 7, 0}, {0, 12, 0, 12}, {0, 7, 12, 7}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 5, 7, 5}};

static void startVoice(Voice* v, int ch, int key, int vel, int offTick) {
    Channel* c = &S.ch[ch];
    memset(v, 0, offsetof(Voice, line));
    v->active = 1; v->ch = ch; v->key = key; v->vel = vel; v->offTick = offTick; v->age = ++ageCounter; v->gen = c->gen;
    int k = key + c->pitch;
    v->freq = keyHz(k);
    float pan = (c->pan - 64) / 64.f;
    v->panL = sqrtf(0.5f * (1 - pan)); v->panR = sqrtf(0.5f * (1 + pan));
    v->vgain = (vel / 127.f) * (vel / 127.f) * (c->vol / 100.f);
    v->lastPA = v->lastPB = -1;
    u8* p = c->p;
    switch (c->gen) {
    case GEN_SAMPLER: {
        int si = clampi(c->sample, 0, NSAMPLES - 1);
        if (!NSAMPLES) { v->active = 0; return; }
        Sample* s = &SAMPLES[si];
        v->sinc = (double)s->rate / SR * pow(2.0, (k - s->root + (p[8] - 24)) / 12.0);
        v->spos = p[6] ? s->len - 2 : (double)s->len * p[7] / 140.0;
        envInit(&v->amp, p[0], p[1], p[2], p[3]);
        tptSet(&v->fL, 40.f * exp2f(p[4] / 127.f * 9.f), p[5] / 127.f, 0);
        v->fR = v->fL;
        break;
    }
    case GEN_ELIXIR:
        envInit(&v->amp, p[20], p[21], p[22], p[30]);
        envInit(&v->env2, p[23], p[24], 0, 30);
        for (int o = 0; o < 2; o++) for (int u = 0; u < 5; u++) v->ph[o][u] = (u * 0.618f + o * 0.31f);
        break;
    case GEN_TRIO:
        envInit(&v->amp, p[16], p[17], p[18], p[20]);
        envInit(&v->env2, 0, p[15], 0, 20);
        v->ph[0][0] = 0; v->ph[1][0] = 0.33f; v->ph[2][0] = 0.66f;
        break;
    case GEN_FERRUM:
        envInit(&v->amp, p[8], p[9], p[10], p[12]);
        envInit(&v->env2, 0, p[4], p[5], 30);
        break;
    case GEN_TWANG: {
        float N = SR / v->freq;
        if (N > 4000) N = 4000;
        if (N < 4) N = 4;
        v->line = twLines + (v - V) * 4096;
        v->lineLen = (int)N; v->lineFrac = N - (int)N;
        float lp = 0, la = 0.06f + p[0] / 127.f * 0.9f;
        int pk = 1 + p[2] * (v->lineLen / 2 - 1) / 127;
        for (int i = 0; i < v->lineLen; i++) { lp += (noise() - lp) * la; v->line[i] = lp; }
        for (int i = v->lineLen - 1; i >= pk; i--) v->line[i] -= v->line[i - pk] * 0.5f;
        v->widx = 0;
        float t60 = 0.3f + p[1] / 127.f * 6.f;
        v->g = powf(10.f, -3.f / (t60 * v->freq));
        v->damp = 0.25f + p[0] / 127.f * 0.7f;
        tptSet(&v->body, 420, 0.7f, 1);
        envInit(&v->amp, 0, 127, 127, 25);
        break;
    }
    case GEN_THUMP:
        tptSet(&v->nf, (p[0] == 3 ? 800.f : 400.f) * exp2f(p[6] / 127.f * 5.f), 0.3f, p[0] == 3 ? 2 : 1);
        envInit(&v->amp, 0, 127, 127, 10);
        break;
    case GEN_CHIP:
        envInit(&v->amp, p[7], p[8], p[9], p[10]);
        v->duty = p[0] == 0 ? .125f : p[0] == 1 ? .25f : .5f;
        v->lfsr = 1; v->sweep = 1;
        break;
    }
}

// ---- per-generator block renderers (add into L/R, n <= BLOCK)
static void renderSampler(Voice* v, Channel* c, float* L, float* R, int n) {
    Sample* s = &SAMPLES[clampi(c->sample, 0, NSAMPLES - 1)];
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    int rev = c->p[6];
    for (int i = 0; i < n; i++) {
        long ip = (long)v->spos;
        if (ip < 0 || ip >= s->len - 1) { v->active = 0; break; }
        float fr = (float)(v->spos - ip);
        float x = s->data[ip] + (s->data[ip + 1] - s->data[ip]) * fr;
        v->spos += rev ? -v->sinc : v->sinc;
        x = tptRun(&v->fL, x) * (a0 + (a1 - a0) * (float)i * (1.f / n));
        L[i] += x * v->panL; R[i] += x * v->panR;
    }
    v->last = a1;
    if (v->amp.stage == 4) v->active = 0;
}

static void elixirFrame(float* out, WTab* T, int posQ8, int lvl) {
    int f0 = posQ8 >> 8, f1 = f0 < 15 ? f0 + 1 : 15;
    float fr = (posQ8 & 255) / 256.f;
    const float* a = (*T)[f0][lvl]; const float* b = (*T)[f1][lvl];
    for (int i = 0; i < 256; i++) out[i] = a[i] + (b[i] - a[i]) * fr;
}
static inline float wtRead(const float* fr, float ph) { float x = ph * 256; int i = (int)x; float f = x - i; return fr[i & 255] + (fr[(i + 1) & 255] - fr[i & 255]) * f; }
static float lfoShape(int sh, float ph) {
    ph -= ffloor(ph);
    switch (sh & 3) { case 0: return sinTab(ph); case 1: return ph < .5f ? ph * 4 - 1 : 3 - ph * 4; case 2: return 1 - ph * 2; default: return ph < .5f ? 1 : -1; }
}
static void renderElixir(Voice* v, Channel* c, float* L, float* R, int n) {
    u8* p = c->p;
    float lfo = lfoShape(p[25], v->lfoPh) * p[28] / 127.f;
    v->lfoPh += LFOHZ[p[26] & 7] * n / SR;
    float pitchMul = p[27] == 3 ? exp2f(lfo * 0.08f) : 1;
    // oscillator frames
    WTab* TA = p[0] >= 6 ? customWT[v->ch] : &builtinWT[p[0]];
    WTab* TB = p[7] >= 6 ? customWT[v->ch] : &builtinWT[p[7]];
    if (!TA) TA = &builtinWT[0];
    if (!TB) TB = &builtinWT[0];
    float fa = v->freq * exp2f((p[3] - 24) / 12.f) * pitchMul, fb = v->freq * exp2f((p[10] - 24) / 12.f) * pitchMul;
    int pa = p[1] * 15 * 256 / 127 + (p[27] == 0 ? (int)(lfo * 15 * 128) : 0);
    int pb = p[8] * 15 * 256 / 127 + (p[27] == 1 ? (int)(lfo * 15 * 128) : 0);
    pa = clampi(pa, 0, 3840); pb = clampi(pb, 0, 3840);
    if (pa != v->lastPA) { elixirFrame(v->fA, TA, pa, mipFor(fa * 1.05f)); v->lastPA = pa; }
    if (p[6] && pb != v->lastPB) { elixirFrame(v->fB, TB, pb, mipFor(fb * 1.05f)); v->lastPB = pb; }
    float e2 = envStep(&v->env2, n);
    float oct = p[16] / 127.f * 9.f + (p[18] - 64) / 64.f * 6.f * e2 + (p[27] == 2 ? lfo * 4 : 0);
    tptSet(&v->fL, 30.f * exp2f(oct), p[17] / 127.f, p[15] % 3);
    v->fR.a1 = v->fL.a1; v->fR.a2 = v->fL.a2; v->fR.a3 = v->fL.a3; v->fR.k = v->fL.k; v->fR.type = v->fL.type;
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    int na = clampi(p[4], 1, 5), nb = clampi(p[11], 1, 5);
    float spread = p[31] / 127.f, la = p[2] / 127.f, lb = p[9] / 127.f, sub = p[13] / 127.f, nz = p[14] / 127.f;
    float drv = 1 + p[19] / 127.f * 6;
    float incA[5], incB[5], panA[5], panB[5];
    for (int u = 0; u < na; u++) { float d = na > 1 ? (u / (float)(na - 1) * 2 - 1) : 0; incA[u] = fa * exp2f(d * p[5] * 0.08f / 12.f * 3) / SR; panA[u] = d * spread; }
    for (int u = 0; u < nb; u++) { float d = nb > 1 ? (u / (float)(nb - 1) * 2 - 1) : 0; incB[u] = fb * exp2f(d * p[12] * 0.08f / 12.f * 3) / SR; panB[u] = d * spread; }
    float ga = la / sqrtf((float)na), gb = lb / sqrtf((float)nb);
    int mono = spread <= 0.001f || (na == 1 && (!p[6] || nb == 1));
    if (mono && v->fR.ic1 != v->fL.ic1) { v->fR.ic1 = v->fL.ic1; v->fR.ic2 = v->fL.ic2; }
    // work on local copies so the compiler keeps phases and filter state in registers
    float phA[5], phB[5], cA[5], cB[5], dA[5], dB[5];
    for (int u = 0; u < na; u++) { phA[u] = v->ph[0][u]; cA[u] = ga * (1 - panA[u]); dA[u] = ga * (1 + panA[u]); }
    for (int u = 0; u < nb; u++) { phB[u] = v->ph[1][u]; cB[u] = gb * (1 - panB[u]); dB[u] = gb * (1 + panB[u]); }
    const float* restrict wA = v->fA; const float* restrict wB = v->fB;
    Tpt fl = v->fL, fr = v->fR;
    float subPh = v->subPh, subInc = fa * 0.5f / SR, invN = 1.f / n, oscB = p[6] != 0;
    float gL = v->panL * 1.41f * 0.5f, gR = v->panR * 1.41f * 0.5f;
    for (int i = 0; i < n; i++) {
        float l = 0, r = 0;
        for (int u = 0; u < na; u++) {
            float s = wtRead(wA, phA[u]);
            phA[u] += incA[u]; if (phA[u] >= 1) phA[u] -= 1;
            l += s * cA[u]; r += s * dA[u];
        }
        if (oscB)
            for (int u = 0; u < nb; u++) {
                float s = wtRead(wB, phB[u]);
                phB[u] += incB[u]; if (phB[u] >= 1) phB[u] -= 1;
                l += s * cB[u]; r += s * dB[u];
            }
        if (sub > 0) { float s = sinTab(subPh) * sub; subPh += subInc; if (subPh >= 1) subPh -= 1; l += s; r += s; }
        if (nz > 0) { float s = noise() * nz * 0.5f; l += s; r += s; }
        if (drv > 1.01f) { l = fastTanh(l * drv * 0.5f); r = fastTanh(r * drv * 0.5f); }
        float amp = a0 + (a1 - a0) * (float)i * invN;
        if (mono) { float y = tptRun(&fl, l) * amp; L[i] += y * gL; R[i] += y * gR; }
        else { L[i] += tptRun(&fl, l) * amp * gL; R[i] += tptRun(&fr, r) * amp * gR; }
    }
    for (int u = 0; u < na; u++) v->ph[0][u] = phA[u];
    for (int u = 0; u < nb; u++) v->ph[1][u] = phB[u];
    v->fL = fl; v->fR = fr; v->subPh = subPh;
    v->last = a1;
    if (v->amp.stage == 4) v->active = 0;
}

static inline float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}
static void renderTrio(Voice* v, Channel* c, float* L, float* R, int n) {
    u8* p = c->p;
    float e2 = envStep(&v->env2, n);
    tptSet(&v->fL, 30.f * exp2f(p[12] / 127.f * 9.f + (p[14] - 64) / 64.f * 6.f * e2), p[13] / 127.f, 0);
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    float inc[3], lvl[3]; int shp[3];
    for (int o = 0; o < 3; o++) {
        inc[o] = v->freq * exp2f((p[o * 4 + 1] - 24) / 12.f + (p[o * 4 + 2] - 4) * 0.08f / 12.f) / SR;
        lvl[o] = p[o * 4 + 3] / 127.f; shp[o] = p[o * 4] % 6;
    }
    for (int i = 0; i < n; i++) {
        float x = 0;
        for (int o = 0; o < 3; o++) {
            if (lvl[o] <= 0) continue;
            float t = v->ph[o][0], dt = inc[o], s;
            switch (shp[o]) {
            case 0: s = sinTab(t); break;
            case 1: s = t < .5f ? t * 4 - 1 : 3 - t * 4; break;
            case 2: s = 2 * t - 1 - blep(t, dt); break;
            case 3: { s = t < .5f ? 1 : -1; s += blep(t, dt); float t2 = t + .5f; if (t2 >= 1) t2 -= 1; s -= blep(t2, dt); break; }
            case 4: { s = t < .25f ? 1 : -1; s += blep(t, dt); float t2 = t + .75f; if (t2 >= 1) t2 -= 1; s -= blep(t2, dt); break; }
            default: s = noise(); break;
            }
            x += s * lvl[o];
            v->ph[o][0] += dt; if (v->ph[o][0] >= 1) v->ph[o][0] -= 1;
        }
        x = tptRun(&v->fL, fastTanh(x * 0.6f)) * (a0 + (a1 - a0) * (float)i * (1.f / n));
        L[i] += x * v->panL; R[i] += x * v->panR;
    }
    v->last = a1;
    if (v->amp.stage == 4) v->active = 0;
}

static void renderFerrum(Voice* v, Channel* c, float* L, float* R, int n) {
    u8* p = c->p;
    float I = p[3] / 127.f * 9.f / PI2 * envStep(&v->env2, n);
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    float ci = v->freq * FMR2[p[0] & 15] * 0.5f / SR, mi = (v->freq * FMR2[p[1] & 15] * 0.5f + (p[2] - 4) * 0.7f) / SR;
    float fb = p[6] / 127.f * 0.25f;
    float ta = 1.f - expf(-PI2 * 300.f * exp2f(p[7] / 127.f * 5.f) / SR);
    for (int i = 0; i < n; i++) {
        float m = sinTab(v->mPh + v->prevM * fb);
        v->prevM = m;
        float s = sinTab(v->cPh + m * I);
        v->tone += (s - v->tone) * ta;
        v->mPh += mi; if (v->mPh >= 1) v->mPh -= 1;
        v->cPh += ci; if (v->cPh >= 1) v->cPh -= 1;
        float x = v->tone * (a0 + (a1 - a0) * (float)i * (1.f / n));
        L[i] += x * v->panL; R[i] += x * v->panR;
    }
    v->last = a1;
    if (v->amp.stage == 4) v->active = 0;
}

static void renderTwang(Voice* v, Channel* c, float* L, float* R, int n) {
    u8* p = c->p;
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    float body = p[3] / 127.f, drv = 1 + p[4] / 127.f * 8;
    int N = v->lineLen;
    for (int i = 0; i < n; i++) {
        int i0 = v->widx, i1 = v->widx + 1 >= N ? 0 : v->widx + 1;
        float cur = v->line[i0] * (1 - v->lineFrac) + v->line[i1] * v->lineFrac;
        float f = v->lp + (cur - v->lp) * v->damp;
        v->lp = cur;
        v->line[i0] = f * v->g;
        v->widx = i1;
        float y = cur + tptRun(&v->body, cur) * body;
        if (drv > 1.01f) y = fastTanh(y * drv) / fastTanh(drv);
        y *= (a0 + (a1 - a0) * (float)i * (1.f / n));
        L[i] += y * v->panL; R[i] += y * v->panR;
    }
    v->last = a1;
    v->t += n;
    if (v->amp.stage == 4 || v->t > SR * 8) v->active = 0;
}

static void renderThump(Voice* v, Channel* c, float* L, float* R, int n) {
    u8* p = c->p;
    int type = p[0] % 6;
    float f0 = 30.f * exp2f(p[1] / 127.f * 5.f) * exp2f((v->key + c->pitch - 60) / 12.f);
    float dec = 0.03f + tsec(p[4], 0.9f), pDec = 0.004f + tsec(p[3], 0.25f), pAmt = p[2] / 127.f * 8.f;
    float bodyLvl = type == 3 ? 0.f : type == 4 ? 0.1f : 1.f;
    float nLvl = p[5] / 127.f * (type == 0 || type == 5 ? 0.4f : 1.2f);
    if (type == 3 || type == 4) nLvl = 1.f;
    float drv = 1 + p[8] / 127.f * 5;
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    // exponential decays evaluated once per block, then stepped with a multiplier per sample
    float t0 = (float)v->t / SR;
    float nTau = type == 3 ? dec * 0.5f : dec * 0.8f;
    float eP = expf(-t0 / pDec), mP = expf(-1.f / (pDec * SR));
    float eB = expf(-t0 / dec),  mB = expf(-1.f / (dec * SR));
    float eN = expf(-t0 / nTau), mN = expf(-1.f / (nTau * SR));
    float eC[3], mC[3]; int oC[3];
    if (type == 4) for (int k = 0; k < 3; k++) {
        float tau = k < 2 ? 0.006f : dec * 0.7f; oC[k] = (int)(k * 0.011f * SR);
        eC[k] = v->t >= oC[k] ? expf(-(float)(v->t - oC[k]) / (tau * SR)) : 0; mC[k] = expf(-1.f / (tau * SR));
    }
    float clickLen = (float)(SR / 500), clickAmt = p[7] / 127.f, fInc = f0 / SR, invN = 1.f / n;
    for (int i = 0; i < n; i++, v->t++) {
        v->tph += fInc * (1.f + pAmt * eP); eP *= mP;
        float bd = sinTab(v->tph) * eB * bodyLvl, ne; eB *= mB;
        if (type == 4) {
            ne = 0;
            for (int k = 0; k < 3; k++) { if (v->t == oC[k]) eC[k] = 1; if (v->t >= oC[k]) { if (eC[k] > ne) ne = eC[k]; eC[k] *= mC[k]; } }
        } else { ne = eN; eN *= mN; }
        float nz = tptRun(&v->nf, noise()) * ne * nLvl;
        float click = v->t < SR / 500 ? clickAmt * (1.f - v->t / clickLen) * noise() : 0;
        float x = fastTanh((bd + nz + click) * drv) * (a0 + (a1 - a0) * (float)i * invN);
        L[i] += x * v->panL; R[i] += x * v->panR;
    }
    v->last = a1;
    if (v->amp.stage == 4 || v->t > (int)((dec * 5 + 0.05f) * SR)) v->active = 0;
}

static void renderChip(Voice* v, Channel* c, float* L, float* R, int n) {
    u8* p = c->p;
    int w = p[0] % 6;
    float a0 = v->last, a1 = envStep(&v->amp, n) * v->vgain;
    a1 = floorf(a1 * 15.f + 0.5f) / 15.f * (v->vgain > 0 ? 1 : 0);   // 4-bit volume steps
    if (a1 > v->vgain) a1 = v->vgain;
    // arpeggio
    int semis = 0;
    if (p[1]) {
        static const int DIV[4] = {6, 3, 2, 1};   // ticks per arp step (96 PPQ: 1/16 = 24 ticks)
        float spt = SR * 60.f / (S.bpm * PPQ);
        v->arpTimer += n;
        int stepS = (int)(spt * DIV[p[2] & 3] * 4);
        if (stepS < 1) stepS = 1;
        while (v->arpTimer >= stepS) { v->arpTimer -= stepS; v->arpIdx++; }
        const s8* ch = CHORDS[p[1] & 7];
        int cnt = ch[3] || (p[1] & 7) >= 5 ? 4 : 3;
        semis = ch[v->arpIdx % cnt];
    }
    // sweep + vibrato
    if (p[5]) { float sp = 1.f + p[6] / 127.f * 0.02f; v->sweep *= p[5] == 1 ? 1.f / powf(sp, n / 32.f) : powf(sp, n / 32.f); if (v->sweep < 0.05f) v->sweep = 0.05f; if (v->sweep > 16) v->sweep = 16; }
    v->lfoPh += (2 + p[4] / 127.f * 8) * n / SR;
    float vib = exp2f(sinTab(v->lfoPh) * p[3] / 127.f * 0.04f);
    float hz = v->freq * exp2f(semis / 12.f) * v->sweep * vib, inc = hz / SR;
    for (int i = 0; i < n; i++) {
        float s;
        float ph = v->ph[0][0];
        switch (w) {
        case 0: case 1: case 2: s = ph < v->duty ? 0.8f : -0.8f; break;
        case 3: { int st = (int)(ph * 32); s = (st < 16 ? st : 31 - st) / 7.5f - 1; break; }   // 4-bit triangle
        case 4: s = ffloor((1 - 2 * ph) * 8) / 8; break;
        default:
            v->nzPh += hz * 4 / SR;
            if (v->nzPh >= 1) { v->nzPh -= ffloor(v->nzPh); int b = ((v->lfsr ^ (v->lfsr >> 1)) & 1); v->lfsr = (v->lfsr >> 1) | (b << 14); v->nzHold = (v->lfsr & 1) ? 0.7f : -0.7f; }
            s = v->nzHold;
        }
        v->ph[0][0] += inc; if (v->ph[0][0] >= 1) v->ph[0][0] -= 1;
        float x = s * (a0 + (a1 - a0) * (float)i * (1.f / n)) * 0.6f;
        L[i] += x * v->panL; R[i] += x * v->panR;
    }
    v->last = a1;
    if (v->amp.stage == 4) v->active = 0;
}

// ------------------------------------------------------------------ engine
static float mixL[NMIX][BLOCK], mixR[NMIX][BLOCK];
static float clickPh, clickEnv, clickHz;
static int patLenC[MAX_PAT];
static SDL_AudioDeviceID dev;

void eng_channel_changed(int ch) {
    if (ch < 0 || ch >= MAX_CH) return;
    if (S.ch[ch].gen == GEN_ELIXIR) {
        // Build the new table off to the side, then swap it in with a lock held only
        // for a pointer swap, so the audio thread never reads a half-built table.
        WTab* nw = (WTab*)malloc(sizeof(WTab));
        if (!nw) return;
        buildCustom(nw, ch);
        SDL_LockAudio(); WTab* old = customWT[ch]; customWT[ch] = nw; SDL_UnlockAudio();
        free(old);
    }
}

static void releaseVoice(Voice* v) {
    if (v->released) return;
    v->released = 1;
    v->amp.stage = 3;
    if (v->env2.stage < 3) v->env2.stage = 3;
}

void eng_note_on(int ch, int key, int vel) {
    if (ch < 0 || ch >= S.nch) return;
    SDL_LockAudio();
    Voice* v = allocVoice();
    startVoice(v, ch, key, vel, -1);
    SDL_UnlockAudio();
}
void eng_note_off(int ch, int key) {
    SDL_LockAudio();
    for (int i = 0; i < MAXV; i++) if (V[i].active && V[i].ch == ch && V[i].key == key && V[i].offTick == -1) releaseVoice(&V[i]);
    SDL_UnlockAudio();
}
void eng_all_off(void) { for (int i = 0; i < MAXV; i++) V[i].active = 0; }
static void releaseSeq(void) { for (int i = 0; i < MAXV; i++) if (V[i].active && V[i].offTick >= 0) releaseVoice(&V[i]); }

static int previewSample = -1;
static double previewPos;
void eng_preview_sample(int s) { SDL_LockAudio(); previewSample = s; previewPos = 0; SDL_UnlockAudio(); }

void transport_play(void) {
    SDL_LockAudio();
    TR.tick = TR.songMode ? TR.startTick : 0;
    pendingTick = (int)TR.tick;
    TR.playing = 1;
    SDL_UnlockAudio();
}
void transport_stop(void) {
    SDL_LockAudio();
    TR.playing = 0; pendingTick = -1;
    releaseSeq();
    TR.tick = TR.songMode ? TR.startTick : 0;
    SDL_UnlockAudio();
}
void transport_toggle(void) { if (TR.playing) transport_stop(); else transport_play(); }
void transport_set_pos(int tick) {
    SDL_LockAudio();
    TR.startTick = tick;
    if (TR.playing) { releaseSeq(); TR.tick = tick; pendingTick = tick; }
    else TR.tick = tick;
    SDL_UnlockAudio();
}

static int anySolo(void) { for (int c = 0; c < S.nch; c++) if (S.ch[c].solo) return 1; return 0; }

static void trigNotes(int p, int local, int abs) {
    int sw = S.swing * 12 / 127, solo = anySolo();
    for (int c = 0; c < S.nch; c++) {
        if (S.ch[c].mute || (solo && !S.ch[c].solo)) continue;
        NoteList* l = &S.pat[p].nl[c];
        for (int i = 0; i < l->count; i++) {
            Note* n = &l->n[i];
            int trig = n->pos + ((n->pos % 48) == 24 ? sw : 0);
            if (trig != local) continue;
            Voice* v = allocVoice();
            startVoice(v, c, n->key, n->vel, abs + n->len);
        }
    }
}

static void processTick(int t) {
    if (TR.songMode) {
        int end = S.loopOn ? S.loopEnd : song_end_tick();
        if (end <= 0) end = BAR_TICKS;
        if (t >= end && exporting) { TR.playing = 0; releaseSeq(); return; }
        if (t >= end) {
            int to = S.loopOn ? S.loopStart : 0;
            releaseSeq();
            TR.tick = to + (TR.tick - t);
            t = to;
        }
    }
    for (int i = 0; i < MAXV; i++) if (V[i].active && V[i].offTick >= 0 && V[i].offTick <= t) releaseVoice(&V[i]);
    if (TR.songMode) {
        for (int i = 0; i < S.nclip; i++) {
            Clip* c = &S.clips[i];
            if (t < c->start || t >= c->start + c->len || S.trk[c->track].mute || !S.pat[c->pat].used) continue;
            int pl = patLenC[c->pat] > 0 ? patLenC[c->pat] : BAR_TICKS;
            trigNotes(c->pat, (t - c->start) % pl, t);
        }
    } else {
        int p = S.curPat, pl = patLenC[p] > 0 ? patLenC[p] : BAR_TICKS;
        trigNotes(p, t % pl, t);
    }
    if (TR.metronome && t % PPQ == 0) {
        int beatInBar = (TR.songMode ? t : t % (patLenC[S.curPat] ? patLenC[S.curPat] : BAR_TICKS)) / PPQ % 4;
        clickHz = beatInBar == 0 ? 1760 : 1320; clickEnv = 1; clickPh = 0;
    }
}

static void renderBlock(float* out, int n) {
    for (int m = 0; m < NMIX; m++) { memset(mixL[m], 0, sizeof(float) * n); memset(mixR[m], 0, sizeof(float) * n); }
    float tmpL[BLOCK], tmpR[BLOCK];
    for (int i = 0; i < MAXV; i++) {
        Voice* v = &V[i];
        if (!v->active) continue;
        if (v->ch >= S.nch) { v->active = 0; continue; }
        Channel* c = &S.ch[v->ch];
        memset(tmpL, 0, sizeof(float) * n); memset(tmpR, 0, sizeof(float) * n);
        if (c->gen != v->gen) { v->active = 0; continue; }
        switch (c->gen) {
        case GEN_SAMPLER: renderSampler(v, c, tmpL, tmpR, n); break;
        case GEN_ELIXIR: renderElixir(v, c, tmpL, tmpR, n); break;
        case GEN_TRIO: renderTrio(v, c, tmpL, tmpR, n); break;
        case GEN_FERRUM: renderFerrum(v, c, tmpL, tmpR, n); break;
        case GEN_TWANG: renderTwang(v, c, tmpL, tmpR, n); break;
        case GEN_THUMP: renderThump(v, c, tmpL, tmpR, n); break;
        case GEN_CHIP: renderChip(v, c, tmpL, tmpR, n); break;
        }
        int m = clampi(c->mix, 0, NMIX - 1);
        float pk = 0;
        for (int k = 0; k < n; k++) { mixL[m][k] += tmpL[k]; mixR[m][k] += tmpR[k]; float a = fabsf(tmpL[k]) + fabsf(tmpR[k]); if (a > pk) pk = a; }
        if (pk * 0.7f > chMeter[v->ch]) chMeter[v->ch] = pk * 0.7f;
    }
    // sample preview (browser)
    if (previewSample >= 0 && previewSample < NSAMPLES) {
        Sample* s = &SAMPLES[previewSample];
        double inc = (double)s->rate / SR;
        for (int k = 0; k < n; k++) {
            long ip = (long)previewPos;
            if (ip >= s->len - 1) { previewSample = -1; break; }
            float x = s->data[ip] * 0.7f;
            mixL[0][k] += x; mixR[0][k] += x;
            previewPos += inc;
        }
    }
    // metronome click straight to master
    if (clickEnv > 0.001f) {
        float vol = CFG.metronomeVol / 100.f * 0.5f;
        for (int k = 0; k < n; k++) { float x = sinTab(clickPh) * clickEnv * vol; clickPh += clickHz / SR; clickEnv *= 0.9985f; mixL[0][k] += x; mixR[0][k] += x; }
    }
    // inserts -> master
    int msolo = 0;
    for (int m = 1; m < NMIX; m++) if (S.mix[m].solo) msolo = 1;
    for (int m = 1; m < NMIX; m++) {
        MixTrack* M = &S.mix[m];
        for (int s = 0; s < NFX; s++) if (M->fx[s].type && M->fx[s].on) fx_process(m, s, mixL[m], mixR[m], n);
        float vol = M->mute || (msolo && !M->solo) ? 0 : (M->vol / 100.f) * (M->vol / 100.f);
        float pan = (M->pan - 64) / 64.f, gl = vol * (pan > 0 ? 1 - pan : 1), gr = vol * (pan < 0 ? 1 + pan : 1);
        float pl = 0, pr = 0;
        for (int k = 0; k < n; k++) {
            float l = mixL[m][k] * gl, r = mixR[m][k] * gr;
            mixL[0][k] += l; mixR[0][k] += r;
            if (fabsf(l) > pl) pl = fabsf(l);
            if (fabsf(r) > pr) pr = fabsf(r);
        }
        if (pl > meterL[m]) meterL[m] = pl;
        if (pr > meterR[m]) meterR[m] = pr;
    }
    MixTrack* M = &S.mix[0];
    for (int s = 0; s < NFX; s++) if (M->fx[s].type && M->fx[s].on) fx_process(0, s, mixL[0], mixR[0], n);
    float mv = (M->vol / 100.f) * (S.masterVol / 100.f) * (M->mute ? 0 : 1), pl = 0, pr = 0;
    for (int k = 0; k < n; k++) {
        float l = mixL[0][k] * mv, r = mixR[0][k] * mv;
        // soft limiter
        l = l > 0.9f ? 0.9f + fastTanh((l - 0.9f) * 4) * 0.1f : l < -0.9f ? -0.9f + fastTanh((l + 0.9f) * 4) * 0.1f : l;
        r = r > 0.9f ? 0.9f + fastTanh((r - 0.9f) * 4) * 0.1f : r < -0.9f ? -0.9f + fastTanh((r + 0.9f) * 4) * 0.1f : r;
        out[k * 2] = l; out[k * 2 + 1] = r;
        if (fabsf(l) > pl) pl = fabsf(l);
        if (fabsf(r) > pr) pr = fabsf(r);
        if ((k & 3) == 0) { SCOPE[scopePos] = (l + r) * 0.5f; scopePos = (scopePos + 1) & 511; }
    }
    if (pl > meterL[0]) meterL[0] = pl;
    if (pr > meterR[0]) meterR[0] = pr;
}

void eng_render(float* out, int frames) {
    for (int p = 0; p < MAX_PAT; p++) patLenC[p] = S.pat[p].used ? pat_len(p) : 0;
    if (TR.playing && pendingTick >= 0) { int t = pendingTick; pendingTick = -1; processTick(t); }
    int pos = 0;
    while (pos < frames) {
        int n = frames - pos;
        double spt = SR * 60.0 / (S.bpm * PPQ);
        if (TR.playing) {
            double toNext = (floor(TR.tick) + 1 - TR.tick) * spt;
            int k = (int)ceil(toNext - 1e-6);
            if (k < 1) k = 1;
            if (k < n) n = k;
        }
        if (n > BLOCK) n = BLOCK;
        renderBlock(out + pos * 2, n);
        if (TR.playing) {
            double old = TR.tick;
            TR.tick += n / spt;
            long a = (long)floor(old), b = (long)floor(TR.tick);
            for (long t = a + 1; t <= b && TR.playing; t++) {
                double before = TR.tick;
                processTick((int)t);
                if (TR.tick < before - 0.5) break;   // looped
            }
        }
        pos += n;
    }
}

#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#endif
static void audioCallback(void* ud, Uint8* stream, int len) {
    (void)ud;
    static int threadSetup;
    if (!threadSetup) {
        threadSetup = 1;
#ifdef __vita__
        sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_1);
#endif
#if defined(__arm__)
        // flush denormals to zero: decaying reverb/filter tails otherwise get very slow on ARM
        unsigned fpscr; __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr)); fpscr |= (1u << 24); __asm__ volatile("vmsr fpscr, %0" : : "r"(fpscr));
#endif
    }
    u64 t0 = SDL_GetPerformanceCounter();
    int frames = len / 4;
    static float buf[16384];
    if (frames > 8192) frames = 8192;
    eng_render(buf, frames);
    s16* o = (s16*)stream;
    for (int i = 0; i < frames * 2; i++) { float x = buf[i] * 32767.f; o[i] = (s16)(x > 32767 ? 32767 : x < -32768 ? -32768 : x); }
    double dt = (double)(SDL_GetPerformanceCounter() - t0) / SDL_GetPerformanceFrequency();
    float load = (float)(dt / ((double)frames / SR));
    TR.cpu = TR.cpu * 0.9f + load * 0.1f;
}

void audio_init(void) {
    for (int i = 0; i <= 2048; i++) SINT[i] = sinf(PI2 * i / 2048);
    initWavetables();
    twLines = (float*)calloc(MAXV * 4096, sizeof(float));
    SDL_AudioSpec want = {0}, have;
    want.freq = SR; want.format = AUDIO_S16SYS; want.channels = 2;
    want.samples = CFG.latency == 0 ? 512 : CFG.latency == 2 ? 2048 : 1024;
#ifdef __vita__
    want.samples *= 2;   // Vita: 1024 / 2048 / 4096 - its CPU needs more headroom between callbacks
#endif
    want.callback = audioCallback;
#ifdef __EMSCRIPTEN__
    if (want.samples < 2048) want.samples = 2048;   // browsers need a bigger buffer to avoid crackle
#endif
    (void)have;
    if (SDL_OpenAudio(&want, NULL) < 0) { SDL_Log("audio: %s", SDL_GetError()); return; }
    dev = 1;
    SDL_PauseAudio(0);
}
void audio_shutdown(void) { if (dev) SDL_CloseAudio(); }

// ------------------------------------------------------------------ WAV export (offline render)
static void wr32(FILE* f, u32 v) { fwrite(&v, 4, 1, f); }
static void wr16(FILE* f, u16 v) { fwrite(&v, 2, 1, f); }
int export_wav(const char* path, int (*progress)(float)) {
    FILE* f = fopen(path, "wb");
    if (!f) return -1;
    SDL_LockAudio();
    Transport saved = TR;
    eng_all_off(); fx_reset_all();
    TR.songMode = 1; TR.playing = 1; TR.tick = 0; pendingTick = 0;
    int loopOn = S.loopOn; S.loopOn = 0; exporting = 1;
    int end = song_end_tick();
    if (end <= 0) end = BAR_TICKS * 4;
    fwrite("RIFF\0\0\0\0WAVEfmt ", 1, 16, f);
    wr32(f, 16); wr16(f, 1); wr16(f, 2); wr32(f, SR); wr32(f, SR * 4); wr16(f, 4); wr16(f, 16);
    fwrite("data\0\0\0\0", 1, 8, f);
    static float buf[2048 * 2];
    s16 o[2048 * 2];
    long frames = 0;
    int tail = 0, ok = 1;
    while (1) {
        eng_render(buf, 2048);
        for (int i = 0; i < 4096; i++) { float x = buf[i] * 32767.f; o[i] = (s16)(x > 32767 ? 32767 : x < -32768 ? -32768 : x); }
        fwrite(o, 2, 4096, f);
        frames += 2048;
        if (!TR.playing) { tail += 2048; if (tail > SR * 2) break; }
        if (frames > (long)SR * 600) break;   // 10 min max
        if (progress && (frames & 16383) == 0) {
            SDL_UnlockAudio();
            if (!progress(TR.playing ? (float)(TR.tick / end) : 1.f)) ok = 0;
            SDL_LockAudio();
            if (!ok) break;
        }
    }
    u32 data = (u32)(frames * 4);
    fseek(f, 4, SEEK_SET); wr32(f, 36 + data);
    fseek(f, 40, SEEK_SET); wr32(f, data);
    fclose(f);
    S.loopOn = loopOn; exporting = 0;
    eng_all_off(); fx_reset_all();
    TR = saved; TR.playing = 0; pendingTick = -1;
    SDL_UnlockAudio();
    return ok ? 0 : -2;
}
