// Mixer insert effects. State is allocated per mixer slot the first time an
// effect runs there and rebuilt when the slot's effect type changes.
#include "app.h"

#define CMB 8
#define APS 4
static const int CTUNE[CMB] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
static const int ATUNE[APS] = {556, 441, 341, 225};
typedef struct { float* buf; int len, idx; float store; } Comb;
typedef struct { float* buf; int len, idx; } Allp;
typedef struct {
    int type;
    // reverb
    Comb cL[CMB], cR[CMB]; Allp aL[APS], aR[APS];
    // delay / chorus
    float* dl; float* dr; int dlen, didx; float lpL, lpR;
    // phaser
    float apL[6], apR[6], fbL, fbR;
    float lfo;
    // crush
    float holdL, holdR, cnt;
    // eq: 3 biquads x 2 ch
    float bq[3][5], zL[3][2], zR[3][2]; u8 eqp[3];
    // comp
    float envC, gC;
    // filter
    float f1L, f2L, f1R, f2R;
} FxState;
static FxState* ST[NMIX][NFX];
// cheap helpers: the Vita's ARMv7 CPU runs floorf/tanhf/sinf/powf as slow library calls
static inline float ffloor(float x) { int i = (int)x; return (float)(x < i ? i - 1 : i); }
static inline float ftanh(float x) { if (x < -3) return -1; if (x > 3) return 1; float x2 = x * x; return x * (27 + x2) / (27 + 9 * x2); }

static void freeState(FxState* s) {
    if (!s) return;
    for (int i = 0; i < CMB; i++) { free(s->cL[i].buf); free(s->cR[i].buf); }
    for (int i = 0; i < APS; i++) { free(s->aL[i].buf); free(s->aR[i].buf); }
    free(s->dl); free(s->dr); free(s);
}
static FxState* makeState(int type) {
    FxState* s = (FxState*)calloc(1, sizeof(FxState));
    s->type = type;
    float k = SR / 44100.f;
    if (type == FX_REVERB) {
        for (int i = 0; i < CMB; i++) {
            s->cL[i].len = (int)(CTUNE[i] * k); s->cR[i].len = (int)((CTUNE[i] + 23) * k);
            s->cL[i].buf = (float*)calloc(s->cL[i].len, 4); s->cR[i].buf = (float*)calloc(s->cR[i].len, 4);
        }
        for (int i = 0; i < APS; i++) {
            s->aL[i].len = (int)(ATUNE[i] * k); s->aR[i].len = (int)((ATUNE[i] + 23) * k);
            s->aL[i].buf = (float*)calloc(s->aL[i].len, 4); s->aR[i].buf = (float*)calloc(s->aR[i].len, 4);
        }
    } else if (type == FX_DELAY || type == FX_CHORUS) {
        s->dlen = type == FX_DELAY ? SR * 3 : 4096;
        s->dl = (float*)calloc(s->dlen, 4); s->dr = (float*)calloc(s->dlen, 4);
    }
    s->eqp[0] = s->eqp[1] = s->eqp[2] = 255;
    return s;
}

void fx_reset_all(void) {
    for (int m = 0; m < NMIX; m++) for (int s = 0; s < NFX; s++) { freeState(ST[m][s]); ST[m][s] = 0; }
}
void eng_reset_fx(void) { SDL_LockAudio(); fx_reset_all(); SDL_UnlockAudio(); }

static inline float combRun(Comb* c, float x, float fb, float damp) {
    float y = c->buf[c->idx];
    c->store = y * (1 - damp) + c->store * damp;
    c->buf[c->idx] = x + c->store * fb;
    if (++c->idx >= c->len) c->idx = 0;
    return y;
}
static inline float apRun(Allp* a, float x) {
    float b = a->buf[a->idx], y = -x + b;
    a->buf[a->idx] = x + b * 0.5f;
    if (++a->idx >= a->len) a->idx = 0;
    return y;
}
static void biquadPeak(float* c, float f0, float gainDb, float q, int kind) {   // kind 0 lowshelf 1 peak 2 highshelf
    float A = powf(10.f, gainDb / 40.f), w = 6.2831853f * f0 / SR, cs = cosf(w), sn = sinf(w), al = sn / (2 * q);
    float b0, b1, b2, a0, a1, a2;
    if (kind == 1) { b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A; }
    else {
        float sq = 2 * sqrtf(A) * al;
        if (kind == 0) { b0 = A * ((A + 1) - (A - 1) * cs + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - sq); a0 = (A + 1) + (A - 1) * cs + sq; a1 = -2 * ((A - 1) + (A + 1) * cs); a2 = (A + 1) + (A - 1) * cs - sq; }
        else { b0 = A * ((A + 1) + (A - 1) * cs + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - sq); a0 = (A + 1) - (A - 1) * cs + sq; a1 = 2 * ((A - 1) - (A + 1) * cs); a2 = (A + 1) - (A - 1) * cs - sq; }
    }
    c[0] = b0 / a0; c[1] = b1 / a0; c[2] = b2 / a0; c[3] = a1 / a0; c[4] = a2 / a0;
}
static inline float bqRun(const float* c, float* z, float x) {
    float y = c[0] * x + z[0];
    z[0] = c[1] * x - c[3] * y + z[1];
    z[1] = c[2] * x - c[4] * y;
    return y;
}
static const float DLYBEATS[8] = {0.125f, 0.25f, 0.375f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};
static const float LFOHZ[8] = {0.25f, 0.5f, 1, 2, 3, 4, 6, 8};

void fx_process(int m, int slot, float* L, float* R, int n) {
    FxSlot* F = &S.mix[m].fx[slot];
    FxState* s = ST[m][slot];
    if (!s || s->type != F->type) { freeState(s); s = ST[m][slot] = makeState(F->type); }
    u8* p = F->p;
    float wet = F->mix / 127.f, dry = 1 - wet;
    switch (F->type) {
    case FX_REVERB: {
        float fb = 0.7f + p[0] / 127.f * 0.28f, damp = p[1] / 127.f * 0.4f, width = p[2] / 127.f;
        for (int i = 0; i < n; i++) {
            float in = (L[i] + R[i]) * 0.015f, ol = 0, orr = 0;
            for (int k = 0; k < CMB; k++) { ol += combRun(&s->cL[k], in, fb, damp); orr += combRun(&s->cR[k], in, fb, damp); }
            for (int k = 0; k < APS; k++) { ol = apRun(&s->aL[k], ol); orr = apRun(&s->aR[k], orr); }
            float wl = ol * (0.5f + width / 2) + orr * (0.5f - width / 2), wr = orr * (0.5f + width / 2) + ol * (0.5f - width / 2);
            L[i] = L[i] * dry + wl * wet * 3; R[i] = R[i] * dry + wr * wet * 3;
        }
        break;
    }
    case FX_DELAY: {
        int d = (int)(DLYBEATS[p[0] & 7] * 60.f / S.bpm * SR);
        if (d >= s->dlen) d = s->dlen - 1;
        if (d < 1) d = 1;
        float fb = p[1] / 127.f * 0.9f, tone = 0.1f + p[3] / 127.f * 0.9f;
        for (int i = 0; i < n; i++) {
            int r = s->didx - d; if (r < 0) r += s->dlen;
            float yl = s->dl[r], yr = s->dr[r];
            s->lpL += (yl - s->lpL) * tone; s->lpR += (yr - s->lpR) * tone;
            if (p[2]) { s->dl[s->didx] = (L[i] + R[i]) * 0.5f + s->lpR * fb; s->dr[s->didx] = s->lpL * fb; }   // ping-pong: bounce between sides
            else { s->dl[s->didx] = L[i] + s->lpL * fb; s->dr[s->didx] = R[i] + s->lpR * fb; }
            if (++s->didx >= s->dlen) s->didx = 0;
            L[i] = L[i] * (dry + wet * 0.5f) + yl * wet; R[i] = R[i] * (dry + wet * 0.5f) + yr * wet;
        }
        break;
    }
    case FX_CHORUS: {
        float rate = 0.1f + p[0] / 127.f * 3, depth = 20 + p[1] / 127.f * 400;
        float ph0 = s->lfo, ph1 = s->lfo + rate * n / SR;
        float sl0 = sinf(6.2831853f * ph0), cl0 = cosf(6.2831853f * ph0), sl1 = sinf(6.2831853f * ph1), cl1 = cosf(6.2831853f * ph1);
        s->lfo = ph1 - ffloor(ph1);
        float invN = 1.f / n;
        for (int i = 0; i < n; i++) {
            s->dl[s->didx] = L[i]; s->dr[s->didx] = R[i];
            float k = i * invN, sv = sl0 + (sl1 - sl0) * k, cv = cl0 + (cl1 - cl0) * k;
            float ml = 600 + depth * (0.5f + 0.5f * sv), mr = 600 + depth * (0.5f + 0.5f * cv);
            float rl = s->didx - ml, rr = s->didx - mr;
            if (rl < 0) rl += s->dlen;
            if (rr < 0) rr += s->dlen;
            int il = (int)rl, ir = (int)rr; float fl = rl - il, fr = rr - ir;
            int il1 = il + 1 >= s->dlen ? 0 : il + 1, ir1 = ir + 1 >= s->dlen ? 0 : ir + 1;
            float yl = s->dl[il] + (s->dl[il1] - s->dl[il]) * fl;
            float yr = s->dr[ir] + (s->dr[ir1] - s->dr[ir]) * fr;
            if (++s->didx >= s->dlen) s->didx = 0;
            L[i] = L[i] * (1 - wet * 0.5f) + yl * wet; R[i] = R[i] * (1 - wet * 0.5f) + yr * wet;
        }
        break;
    }
    case FX_PHASER: {
        float rate = 0.05f + p[0] / 127.f * 2, depth = p[1] / 127.f, fb = p[2] / 127.f * 0.85f;
        float ph0 = s->lfo, ph1 = s->lfo + rate * n / SR;
        s->lfo = ph1 - ffloor(ph1);
        float ac[2];
        for (int e = 0; e < 2; e++) {
            float sw = 0.5f + 0.5f * sinf(6.2831853f * (e ? ph1 : ph0)) * depth;
            float fc = 200 * powf(20, sw), g = tanf(3.14159f * fc / SR); ac[e] = (g - 1) / (g + 1);
        }
        float invN = 1.f / n;
        for (int i = 0; i < n; i++) {
            float a = ac[0] + (ac[1] - ac[0]) * (i * invN);
            float xl = L[i] + s->fbL * fb, xr = R[i] + s->fbR * fb;
            for (int k = 0; k < 6; k++) {
                float yl = a * xl + s->apL[k]; s->apL[k] = xl - a * yl; xl = yl;
                float yr = a * xr + s->apR[k]; s->apR[k] = xr - a * yr; xr = yr;
            }
            s->fbL = xl; s->fbR = xr;
            L[i] = L[i] * (1 - wet * 0.5f) + xl * wet * 0.7f; R[i] = R[i] * (1 - wet * 0.5f) + xr * wet * 0.7f;
        }
        break;
    }
    case FX_DRIVE: {
        float drive = 1 + p[0] / 127.f * 20, tone = 0.05f + p[1] / 127.f * 0.95f, out = p[2] / 127.f;
        float norm = 1.f / ftanh(drive * 0.5f + 0.0001f);
        for (int i = 0; i < n; i++) {
            float yl = ftanh(L[i] * drive * 0.5f) * norm * 0.5f, yr = ftanh(R[i] * drive * 0.5f) * norm * 0.5f;
            s->lpL += (yl - s->lpL) * tone; s->lpR += (yr - s->lpR) * tone;
            L[i] = L[i] * dry + s->lpL * wet * out; R[i] = R[i] * dry + s->lpR * wet * out;
        }
        break;
    }
    case FX_CRUSH: {
        float levels = powf(2.f, 2 + (127 - p[0]) / 127.f * 12), step = 1 + p[1] / 127.f * 30;
        for (int i = 0; i < n; i++) {
            if (++s->cnt >= step) { s->cnt -= step; s->holdL = ffloor(L[i] * levels) / levels; s->holdR = ffloor(R[i] * levels) / levels; }
            L[i] = L[i] * dry + s->holdL * wet; R[i] = R[i] * dry + s->holdR * wet;
        }
        break;
    }
    case FX_EQ: {
        if (s->eqp[0] != p[0] || s->eqp[1] != p[1] || s->eqp[2] != p[2]) {
            biquadPeak(s->bq[0], 180, (p[0] - 64) / 64.f * 12, 0.7f, 0);
            biquadPeak(s->bq[1], 1200, (p[1] - 64) / 64.f * 12, 0.8f, 1);
            biquadPeak(s->bq[2], 5000, (p[2] - 64) / 64.f * 12, 0.7f, 2);
            memcpy(s->eqp, p, 3);
        }
        for (int i = 0; i < n; i++) {
            float l = L[i], r = R[i];
            for (int b = 0; b < 3; b++) { l = bqRun(s->bq[b], s->zL[b], l); r = bqRun(s->bq[b], s->zR[b], r); }
            L[i] = L[i] * dry + l * wet; R[i] = R[i] * dry + r * wet;
        }
        break;
    }
    case FX_COMP: {
        float th = powf(10.f, (-40 + p[0] / 127.f * 40) / 20), ratio = 1 + p[1] / 127.f * 19;
        float at = expf(-1.f / (SR * (0.0005f + p[2] / 127.f * 0.05f))), rl = expf(-1.f / (SR * (0.02f + p[3] / 127.f * 0.6f)));
        float mk = powf(10.f, (p[4] - 64) / 64.f * 18 / 20);
        for (int i = 0; i < n; i++) {
            float x = fmaxf(fabsf(L[i]), fabsf(R[i]));
            s->envC = x > s->envC ? at * s->envC + (1 - at) * x : rl * s->envC + (1 - rl) * x;
            if ((i & 7) == 0) s->gC = s->envC > th ? powf(s->envC / th, 1.f / ratio - 1.f) : 1;
            float g = s->gC;
            L[i] = L[i] * dry + L[i] * g * mk * wet; R[i] = R[i] * dry + R[i] * g * mk * wet;
        }
        break;
    }
    case FX_FILTER: {
        float lr = LFOHZ[p[3] & 7], la = p[4] / 127.f * 3;
        s->lfo += lr * n / SR; if (s->lfo >= 1) s->lfo -= ffloor(s->lfo);
        float fc = 30.f * exp2f(p[1] / 127.f * 9.f + sinf(6.2831853f * s->lfo) * la);
        fc = fc > SR * 0.45f ? SR * 0.45f : fc;
        float f = 2 * sinf(3.14159f * fc / SR * 0.5f), q = 2 - p[2] / 127.f * 1.9f;
        for (int i = 0; i < n; i++) {
            for (int k = 0; k < 2; k++) {   // 2x oversampled Chamberlin SVF
                float hl = L[i] - s->f1L - q * s->f2L; s->f2L += f * hl; s->f1L += f * s->f2L;
                float hr = R[i] - s->f1R - q * s->f2R; s->f2R += f * hr; s->f1R += f * s->f2R;
            }
            float yl, yr;
            if (p[0] == 0) { yl = s->f1L; yr = s->f1R; }
            else if (p[0] == 1) { yl = s->f2L; yr = s->f2R; }
            else { yl = L[i] - s->f1L - q * s->f2L; yr = R[i] - s->f1R - q * s->f2R; }
            L[i] = L[i] * dry + yl * wet; R[i] = R[i] * dry + yr * wet;
        }
        break;
    }
    }
}
