// Built-in sample kit (synthesized from scratch at startup) + user WAV loading.
#include "app.h"

Sample SAMPLES[MAX_SAMPLES];
int NSAMPLES, NBUILTIN_SAMPLES;

static u32 rs = 12345;
static float rnd(void) { rs = rs * 1664525u + 1013904223u; return (float)((rs >> 9) & 0x7FFF) / 16384.f - 1.f; }

typedef struct { float lo, bo; } Svf2;
static float svf_bp(Svf2* s, float x, float fc, float q) {
    float f = 2.f * sinf(3.14159265f * fc / SR);
    float hp = x - s->lo - q * s->bo;
    s->bo += f * hp; s->lo += f * s->bo;
    return s->bo;
}
static float svf_hp(Svf2* s, float x, float fc, float q) {
    float f = 2.f * sinf(3.14159265f * fc / SR);
    float hp = x - s->lo - q * s->bo;
    s->bo += f * hp; s->lo += f * s->bo;
    return hp;
}

static float* alloc(int n) { return (float*)calloc(n, sizeof(float)); }
static int add(const char* name, float* d, int n, int root) {
    if (NSAMPLES >= MAX_SAMPLES) { free(d); return -1; }
    // normalize to -1 dBFS
    float pk = 1e-6f;
    for (int i = 0; i < n; i++) if (fabsf(d[i]) > pk) pk = fabsf(d[i]);
    for (int i = 0; i < n; i++) d[i] *= 0.89f / pk;
    Sample* s = &SAMPLES[NSAMPLES];
    strncpy(s->name, name, 31); s->data = d; s->len = n; s->rate = SR; s->root = root; s->user = 0;
    return NSAMPLES++;
}

static void kick(const char* name, float f1, float f0, float pdec, float dec, float click, float drive) {
    int n = (int)(SR * (dec * 5 + 0.05f)); float* d = alloc(n); double ph = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR, f = f0 + (f1 - f0) * expf(-t / pdec);
        ph += f / SR;
        float v = sinf(6.2831853f * (float)ph) * expf(-t / dec);
        if (i < SR / 200) v += rnd() * click * (1 - i / (SR / 200.f));
        d[i] = tanhf(v * drive);
    }
    add(name, d, n, 60);
}
static void snare(const char* name, float tone, float noiseDec, float bright, float gate) {
    int n = (int)(SR * 0.45f); float* d = alloc(n); Svf2 f = {0}; double ph = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR;
        ph += (tone + 60 * expf(-t / 0.02f)) / SR;
        float body = sinf(6.2831853f * (float)ph) * expf(-t / 0.06f) * 0.7f;
        float nz = svf_bp(&f, rnd(), bright, 0.7f) * expf(-t / noiseDec) * 1.4f;
        float g = gate > 0 && t > gate ? expf(-(t - gate) / 0.01f) : 1;
        d[i] = tanhf((body + nz) * 1.2f) * g;
    }
    add(name, d, n, 60);
}
static void hat(const char* name, float dec, float hp) {
    int n = (int)(SR * (dec * 5 + 0.02f)); float* d = alloc(n); Svf2 f = {0};
    // metallic: sum of detuned squares + noise
    static const float fr[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
    double ph[6] = {0};
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR, m = 0;
        for (int k = 0; k < 6; k++) { ph[k] += fr[k] * 2.f / SR; m += (fmod(ph[k], 1.0) < 0.5 ? 1 : -1); }
        d[i] = svf_hp(&f, m * 0.15f + rnd() * 0.6f, hp, 0.6f) * expf(-t / dec);
    }
    add(name, d, n, 60);
}
static void clap(void) {
    int n = (int)(SR * 0.4f); float* d = alloc(n); Svf2 f = {0};
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR, e = 0;
        for (int k = 0; k < 4; k++) { float o = k * 0.009f; if (t >= o) { float x = expf(-(t - o) / (k < 3 ? 0.005f : 0.09f)); if (x > e) e = x; } }
        d[i] = svf_bp(&f, rnd(), 1300, 0.6f) * e;
    }
    add("Clap", d, n, 60);
}
static void tom(const char* name, float f1, float f0) {
    int n = (int)(SR * 0.6f); float* d = alloc(n); double ph = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR; ph += (f0 + (f1 - f0) * expf(-t / 0.05f)) / SR;
        d[i] = sinf(6.2831853f * (float)ph) * expf(-t / 0.18f) + rnd() * 0.05f * expf(-t / 0.02f);
    }
    add(name, d, n, 60);
}
static void cowbell(void) {
    int n = (int)(SR * 0.5f); float* d = alloc(n); Svf2 f = {0}; double a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR; a += 540.f / SR; b += 800.f / SR;
        float v = (fmod(a, 1.0) < .5 ? 1 : -1) + (fmod(b, 1.0) < .5 ? 1 : -1);
        d[i] = svf_bp(&f, v, 900, 0.4f) * (expf(-t / 0.05f) * 0.6f + expf(-t / 0.25f) * 0.4f);
    }
    add("Cowbell", d, n, 60);
}
static void shaker(void) {
    int n = (int)(SR * 0.2f); float* d = alloc(n); Svf2 f = {0};
    for (int i = 0; i < n; i++) { float t = (float)i / SR; float e = t < 0.03f ? t / 0.03f : expf(-(t - 0.03f) / 0.04f); d[i] = svf_hp(&f, rnd(), 6000, 0.7f) * e; }
    add("Shaker", d, n, 60);
}
static void crash(const char* name, float dec) {
    int n = (int)(SR * dec * 4); float* d = alloc(n); Svf2 f = {0}, g = {0};
    for (int i = 0; i < n; i++) { float t = (float)i / SR; d[i] = (svf_hp(&f, rnd(), 4000, 0.5f) + svf_bp(&g, rnd(), 7000, 0.8f) * 0.5f) * expf(-t / dec); }
    add(name, d, n, 60);
}
static void sub808(void) {
    int n = SR * 2; float* d = alloc(n); double ph = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / SR; ph += (55.f + 40.f * expf(-t / 0.03f)) / SR; d[i] = tanhf(sinf(6.2831853f * (float)ph) * 1.6f) * expf(-t / 0.7f); }
    add("808 Sub", d, n, 33);   // A1
}
static void riser(void) {
    int n = SR * 2; float* d = alloc(n); Svf2 f = {0};
    for (int i = 0; i < n; i++) { float t = (float)i / SR; d[i] = svf_bp(&f, rnd(), 300 + 6000 * t * t / 4, 0.5f) * (t / 2); }
    add("Noise Riser", d, n, 60);
}
static void impact(void) {
    int n = SR * 2; float* d = alloc(n); Svf2 f = {0}; double ph = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / SR; ph += (40 + 120 * expf(-t / 0.08f)) / SR; d[i] = (sinf(6.2831853f * (float)ph) + svf_bp(&f, rnd(), 200, 0.5f) * 0.6f) * expf(-t / 0.5f); }
    add("Impact", d, n, 60);
}
static void blip(void) {
    int n = (int)(SR * 0.15f); float* d = alloc(n); double ph = 0;
    for (int i = 0; i < n; i++) { float t = (float)i / SR; ph += 1200.f * (1 + expf(-t / 0.01f)) / SR; d[i] = sinf(6.2831853f * (float)ph) * expf(-t / 0.03f); }
    add("Perc Blip", d, n, 60);
}
static void vinyl(void) {
    int n = SR * 2; float* d = alloc(n); Svf2 f = {0};
    for (int i = 0; i < n; i++) { float c = (rnd() > 0.9993f) ? rnd() * 4 : 0; d[i] = svf_bp(&f, rnd() * 0.15f + c, 3000, 0.9f); }
    add("Vinyl Crackle", d, n, 60);
}

void samples_init(void) {
    NSAMPLES = 0;
    kick("Kick Big", 160, 48, 0.035f, 0.14f, 0.5f, 1.8f);
    kick("Kick Punch", 220, 55, 0.018f, 0.09f, 0.9f, 2.6f);
    kick("Kick Soft", 120, 50, 0.04f, 0.12f, 0.1f, 1.2f);
    kick("Kick Long", 140, 42, 0.05f, 0.3f, 0.3f, 1.4f);
    snare("Snare", 190, 0.12f, 3200, 0);
    snare("Snare Gated", 180, 0.2f, 2600, 0.12f);
    snare("Snare Brush", 170, 0.18f, 5000, 0);
    snare("Snare Tight", 230, 0.06f, 4200, 0);
    clap();
    hat("Hat Closed", 0.025f, 7000);
    hat("Hat Pedal", 0.05f, 6000);
    hat("Hat Open", 0.16f, 6500);
    crash("Ride", 0.35f);
    crash("Crash", 0.6f);
    tom("Tom Low", 160, 80);
    tom("Tom Mid", 220, 120);
    tom("Tom High", 300, 170);
    cowbell();
    shaker();
    blip();
    sub808();
    riser();
    impact();
    vinyl();
    NBUILTIN_SAMPLES = NSAMPLES;
    // user samples
    char names[64][64];
    int n = list_dir("samples", ".wav", names, 64);
    char path[512];
    for (int i = 0; i < n; i++) {
        snprintf(path, sizeof path, "%s/samples/%s", data_dir(), names[i]);
        char nm[64]; strncpy(nm, names[i], 63); nm[63] = 0;
        char* dot = strrchr(nm, '.'); if (dot) *dot = 0;
        sample_load_wav(path, nm);
    }
}

// minimal RIFF/WAVE reader: 8/16/24-bit PCM and 32-bit float, mono or stereo (mixed to mono)
int sample_load_wav(const char* path, const char* name) {
    FILE* f = fopen(path, "rb");
    if (!f) return -1;
    u8 h[12];
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return -1; }
    int fmt = 0, chans = 0, rate = 0, bits = 0;
    float* out = 0; int frames = 0;
    for (;;) {
        u8 ck[8];
        if (fread(ck, 1, 8, f) != 8) break;
        u32 sz = ck[4] | ck[5] << 8 | ck[6] << 16 | (u32)ck[7] << 24;
        if (!memcmp(ck, "fmt ", 4)) {
            u8 b[40] = {0};
            fread(b, 1, sz < 40 ? sz : 40, f);
            if (sz > 40) fseek(f, sz - 40, SEEK_CUR);
            fmt = b[0] | b[1] << 8; chans = b[2] | b[3] << 8; rate = b[4] | b[5] << 8 | b[6] << 16 | b[7] << 24; bits = b[14] | b[15] << 8;
            if (fmt == 0xFFFE) fmt = b[24] | b[25] << 8;
        } else if (!memcmp(ck, "data", 4) && chans) {
            int bps = bits / 8;
            if (!bps || chans > 2) break;
            frames = sz / (bps * chans);
            if (frames > SR * 30) frames = SR * 30;   // 30 s max
            u8* raw = (u8*)malloc((size_t)frames * bps * chans);
            frames = (int)fread(raw, bps * chans, frames, f);
            out = (float*)malloc(sizeof(float) * (frames + 1));
            for (int i = 0; i < frames; i++) {
                float acc = 0;
                for (int c = 0; c < chans; c++) {
                    const u8* p = raw + ((size_t)i * chans + c) * bps;
                    float v;
                    if (fmt == 3 && bits == 32) { memcpy(&v, p, 4); }
                    else if (bits == 8) v = (p[0] - 128) / 128.f;
                    else if (bits == 16) v = (s16)(p[0] | p[1] << 8) / 32768.f;
                    else if (bits == 24) v = (s32)((u32)(p[0] << 8 | p[1] << 16 | (u32)p[2] << 24)) / 2147483648.f;
                    else v = (s32)(p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24) / 2147483648.f;
                    acc += v;
                }
                out[i] = acc / chans;
            }
            out[frames] = 0;
            free(raw);
            break;
        } else fseek(f, sz + (sz & 1), SEEK_CUR);
    }
    fclose(f);
    if (!out || frames < 2 || NSAMPLES >= MAX_SAMPLES) { free(out); return -1; }
    Sample* s = &SAMPLES[NSAMPLES];
    strncpy(s->name, name, 31); s->name[31] = 0;
    s->data = out; s->len = frames; s->rate = rate ? rate : SR; s->root = 60; s->user = 1;
    return NSAMPLES++;
}
