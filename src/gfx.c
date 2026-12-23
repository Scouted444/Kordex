// Batched 2D renderer: every shape and glyph goes into one vertex buffer that
// uses a single texture (the font atlas, which has a solid white corner), so a
// whole frame is drawn with one SDL_RenderGeometry call. Fast on the Vita GPU.
#include "app.h"

static SDL_Renderer* R;
static SDL_Texture* tex;
static SDL_Vertex* vb;
static int* ib;
static int nv, ni, cap, icap;
static float wu, wv;              // uv of the white texel
static int clipOn;
static float cx0, cy0, cx1, cy1;
#define CLIPSTACK 8
static float cs[CLIPSTACK][4];
static int csn;

Col col_a(Col c, int a) { return (c & 0x00FFFFFFu) | ((u32)clampi(a, 0, 255) << 24); }
Col col_mix(Col a, Col b, float t) {
    t = clampf(t, 0, 1);
    int r = (int)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t);
    int g = (int)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t);
    int bl = (int)((a & 255) * (1 - t) + (b & 255) * t);
    int al = (int)(((a >> 24) & 255) * (1 - t) + ((b >> 24) & 255) * t);
    return ((u32)al << 24) | ((u32)r << 16) | ((u32)g << 8) | (u32)bl;
}
Col col_shade(Col c, float amt) {
    return amt >= 0 ? col_mix(c, (c & 0xFF000000u) | 0xFFFFFF, amt) : col_mix(c, c & 0xFF000000u, -amt);
}

void gfx_init(SDL_Renderer* r) {
    R = r;
    int W = FONT_ATLAS_W, H = FONT_ATLAS_H;
    u32* px = (u32*)malloc(W * H * 4);
    for (int i = 0; i < W * H; i++) px[i] = ((u32)FONT_ATLAS[i] << 24) | 0xFFFFFF;
    tex = SDL_CreateTexture(R, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
    SDL_UpdateTexture(tex, NULL, px, W * 4);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
    free(px);
    wu = 1.5f / W; wv = 1.5f / H;
    cap = 65536; icap = cap * 2;
    vb = (SDL_Vertex*)malloc(sizeof(SDL_Vertex) * cap);
    ib = (int*)malloc(sizeof(int) * icap);
}

static void flush(void) {
    if (ni) SDL_RenderGeometry(R, tex, vb, nv, ib, ni);
    nv = ni = 0;
}
void gfx_begin(void) { nv = ni = 0; clipOn = 0; csn = 0; }
void gfx_end(void) { flush(); }

static inline SDL_Color sc(Col c) { SDL_Color s = {(c >> 16) & 255, (c >> 8) & 255, c & 255, (c >> 24) & 255}; return s; }
static inline int room(int v, int i) { if (nv + v > cap || ni + i > icap) flush(); return nv; }
static inline void vtx(float x, float y, Col c, float u, float v) {
    SDL_Vertex* p = &vb[nv++];
    p->position.x = x; p->position.y = y; p->color = sc(c); p->tex_coord.x = u; p->tex_coord.y = v;
}

void g_clip(float x, float y, float w, float h) {
    if (csn < CLIPSTACK) { cs[csn][0] = clipOn ? cx0 : -1e9f; cs[csn][1] = clipOn ? cy0 : -1e9f; cs[csn][2] = clipOn ? cx1 : 1e9f; cs[csn][3] = clipOn ? cy1 : 1e9f; csn++; }
    float nx0 = x, ny0 = y, nx1 = x + w, ny1 = y + h;
    if (clipOn) { if (nx0 < cx0) nx0 = cx0; if (ny0 < cy0) ny0 = cy0; if (nx1 > cx1) nx1 = cx1; if (ny1 > cy1) ny1 = cy1; }
    cx0 = nx0; cy0 = ny0; cx1 = nx1; cy1 = ny1; clipOn = 1;
}
void g_unclip(void) {
    if (!csn) { clipOn = 0; return; }
    csn--;
    cx0 = cs[csn][0]; cy0 = cs[csn][1]; cx1 = cs[csn][2]; cy1 = cs[csn][3];
    clipOn = cx0 > -1e8f;
}

// textured, clipped quad (used for rects and glyphs)
static void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, Col ct, Col cb) {
    if (clipOn) {
        if (x1 <= cx0 || y1 <= cy0 || x0 >= cx1 || y0 >= cy1) return;
        if (x0 < cx0) { u0 += (u1 - u0) * (cx0 - x0) / (x1 - x0); x0 = cx0; }
        if (x1 > cx1) { u1 -= (u1 - u0) * (x1 - cx1) / (x1 - x0); x1 = cx1; }
        if (y0 < cy0) { float t = (cy0 - y0) / (y1 - y0); v0 += (v1 - v0) * t; ct = col_mix(ct, cb, t); y0 = cy0; }
        if (y1 > cy1) { float t = (y1 - cy1) / (y1 - y0); v1 -= (v1 - v0) * t; cb = col_mix(cb, ct, t); y1 = cy1; }
    }
    if (x1 <= x0 || y1 <= y0) return;
    int b = room(4, 6);
    vtx(x0, y0, ct, u0, v0); vtx(x1, y0, ct, u1, v0); vtx(x1, y1, cb, u1, v1); vtx(x0, y1, cb, u0, v1);
    ib[ni++] = b; ib[ni++] = b + 1; ib[ni++] = b + 2; ib[ni++] = b; ib[ni++] = b + 2; ib[ni++] = b + 3;
}
void g_rect(float x, float y, float w, float h, Col c) { quad(x, y, x + w, y + h, wu, wv, wu, wv, c, c); }
void g_grad(float x, float y, float w, float h, Col t, Col b) { quad(x, y, x + w, y + h, wu, wv, wu, wv, t, b); }
void g_hgrad(float x, float y, float w, float h, Col l, Col r) {
    int n = 8;
    for (int i = 0; i < n; i++) g_rect(x + w * i / n, y, w / n + 0.01f, h, col_mix(l, r, (i + 0.5f) / n));
}
void g_frame(float x, float y, float w, float h, float t, Col c) {
    g_rect(x, y, w, t, c); g_rect(x, y + h - t, w, t, c);
    g_rect(x, y + t, t, h - 2 * t, c); g_rect(x + w - t, y + t, t, h - 2 * t, c);
}

static int insideClip(float x, float y) { return !clipOn || (x >= cx0 && x <= cx1 && y >= cy0 && y <= cy1); }
void g_tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c) {
    if (clipOn && !insideClip(x0, y0) && !insideClip(x1, y1) && !insideClip(x2, y2)) return;
    int b = room(3, 3);
    vtx(x0, y0, c, wu, wv); vtx(x1, y1, c, wu, wv); vtx(x2, y2, c, wu, wv);
    ib[ni++] = b; ib[ni++] = b + 1; ib[ni++] = b + 2;
}
static void fan(float cx, float cy, float r, float a0, float a1, Col c, Col edge, int segs) {
    if (clipOn && (cx + r < cx0 || cx - r > cx1 || cy + r < cy0 || cy - r > cy1)) return;
    int b = room(segs + 2, segs * 3);
    vtx(cx, cy, c, wu, wv);
    for (int i = 0; i <= segs; i++) { float a = a0 + (a1 - a0) * i / segs; vtx(cx + cosf(a) * r, cy + sinf(a) * r, edge, wu, wv); }
    for (int i = 0; i < segs; i++) { ib[ni++] = b; ib[ni++] = b + 1 + i; ib[ni++] = b + 2 + i; }
}
void g_circle(float cx, float cy, float r, Col c) { fan(cx, cy, r, 0, 6.2831853f, c, c, r < 6 ? 12 : r < 20 ? 20 : 32); }
void g_arc(float cx, float cy, float r, float th, float a0, float a1, Col c) {
    int segs = (int)(fabsf(a1 - a0) * r / 4) + 4;
    if (segs > 64) segs = 64;
    if (clipOn && (cx + r < cx0 || cx - r > cx1 || cy + r < cy0 || cy - r > cy1)) return;
    int b = room((segs + 1) * 2, segs * 6);
    float ri = r - th;
    for (int i = 0; i <= segs; i++) {
        float a = a0 + (a1 - a0) * i / segs, cs_ = cosf(a), sn = sinf(a);
        vtx(cx + cs_ * r, cy + sn * r, c, wu, wv); vtx(cx + cs_ * ri, cy + sn * ri, c, wu, wv);
    }
    for (int i = 0; i < segs; i++) {
        int k = b + i * 2;
        ib[ni++] = k; ib[ni++] = k + 1; ib[ni++] = k + 2; ib[ni++] = k + 1; ib[ni++] = k + 3; ib[ni++] = k + 2;
    }
}
void g_ring(float cx, float cy, float r, float th, Col c) { g_arc(cx, cy, r, th, 0, 6.2831853f, c); }
void g_line(float x0, float y0, float x1, float y1, float th, Col c) {
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.001f) return;
    if (clipOn && ((x0 < cx0 && x1 < cx0) || (x0 > cx1 && x1 > cx1) || (y0 < cy0 && y1 < cy0) || (y0 > cy1 && y1 > cy1))) return;
    float nx = -dy / l * th * 0.5f, ny = dx / l * th * 0.5f;
    int b = room(4, 6);
    vtx(x0 + nx, y0 + ny, c, wu, wv); vtx(x1 + nx, y1 + ny, c, wu, wv); vtx(x1 - nx, y1 - ny, c, wu, wv); vtx(x0 - nx, y0 - ny, c, wu, wv);
    ib[ni++] = b; ib[ni++] = b + 1; ib[ni++] = b + 2; ib[ni++] = b; ib[ni++] = b + 2; ib[ni++] = b + 3;
}

void g_round(float x, float y, float w, float h, float r, Col c) { g_roundg(x, y, w, h, r, c, c); }
void g_roundg(float x, float y, float w, float h, float r, Col t, Col b) {
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    if (r < 1) { g_grad(x, y, w, h, t, b); return; }
    float tt = r / h;
    g_grad(x, y + r, w, h - 2 * r, col_mix(t, b, tt), col_mix(t, b, 1 - tt));
    g_rect(x + r, y, w - 2 * r, r, col_mix(t, b, tt * 0.5f));
    g_rect(x + r, y + h - r, w - 2 * r, r, col_mix(t, b, 1 - tt * 0.5f));
    int s = 6;
    fan(x + r, y + r, r, 3.14159f, 4.71239f, col_mix(t, b, tt * .5f), col_mix(t, b, tt * .5f), s);
    fan(x + w - r, y + r, r, 4.71239f, 6.28318f, col_mix(t, b, tt * .5f), col_mix(t, b, tt * .5f), s);
    fan(x + w - r, y + h - r, r, 0, 1.5708f, col_mix(t, b, 1 - tt * .5f), col_mix(t, b, 1 - tt * .5f), s);
    fan(x + r, y + h - r, r, 1.5708f, 3.14159f, col_mix(t, b, 1 - tt * .5f), col_mix(t, b, 1 - tt * .5f), s);
}
void g_rframe(float x, float y, float w, float h, float r, float t, Col c) {
    if (r > h / 2) r = h / 2;
    if (r < 1) { g_frame(x, y, w, h, t, c); return; }
    g_rect(x + r, y, w - 2 * r, t, c); g_rect(x + r, y + h - t, w - 2 * r, t, c);
    g_rect(x, y + r, t, h - 2 * r, c); g_rect(x + w - t, y + r, t, h - 2 * r, c);
    g_arc(x + r, y + r, r, t, 3.14159f, 4.71239f, c); g_arc(x + w - r, y + r, r, t, 4.71239f, 6.28318f, c);
    g_arc(x + w - r, y + h - r, r, t, 0, 1.5708f, c); g_arc(x + r, y + h - r, r, t, 1.5708f, 3.14159f, c);
}
void g_shadow(float x, float y, float w, float h, float r, int strength) {
    for (int i = 0; i < 4; i++) {
        float e = 2 + i * 3;
        g_round(x - e + 2, y - e + 4, w + 2 * e - 4, h + 2 * e - 4, r + e, col_a(0, strength / (i + 2)));
    }
}

// ------------------------------------------------------------------ text
int font_h(int f) { return FONTS[f].asc + FONTS[f].desc; }
float g_text(int f, float x, float y, const char* s, Col c) {
    const FontDef* F = &FONTS[f];
    float iw = 1.f / FONT_ATLAS_W, ih = 1.f / FONT_ATLAS_H;
    for (; *s; s++) {
        int ch = (u8)*s;
        if (ch < 32 || ch > 126) ch = '?';
        const Glyph* g = &F->g[ch - 32];
        if (g->w) {
            float gx = floorf(x + g->xo + 0.5f), gy = y + g->yo;
            quad(gx, gy, gx + g->w, gy + g->h, g->x * iw, g->y * ih, (g->x + g->w) * iw, (g->y + g->h) * ih, c, c);
        }
        x += g->adv;
    }
    return x;
}
float g_textw(int f, const char* s) {
    float w = 0;
    for (; *s; s++) { int ch = (u8)*s; if (ch < 32 || ch > 126) ch = '?'; w += FONTS[f].g[ch - 32].adv; }
    return w;
}
void g_textc(int f, float x, float y, float w, const char* s, Col c) { g_text(f, x + floorf((w - g_textw(f, s)) / 2), y, s, c); }
void g_textr(int f, float x, float y, const char* s, Col c) { g_text(f, x - g_textw(f, s), y, s, c); }
void g_textfit(int f, float x, float y, float w, const char* s, Col c) {
    if (g_textw(f, s) <= w) { g_text(f, x, y, s, c); return; }
    char b[128]; int n = (int)strlen(s); if (n > 120) n = 120;
    memcpy(b, s, n); b[n] = 0;
    while (n > 0 && g_textw(f, b) + g_textw(f, "..") > w) b[--n] = 0;
    strcat(b, "..");
    g_text(f, x, y, b, c);
}

// ------------------------------------------------------------------ icons
void g_icon(int ic, float x, float y, float s, Col c) {
    float h = s / 2, t = s > 14 ? 2.f : 1.6f;
    switch (ic) {
    case IC_PLAY: g_tri(x - h * .6f, y - h * .8f, x + h * .8f, y, x - h * .6f, y + h * .8f, c); break;
    case IC_PAUSE: g_rect(x - h * .6f, y - h * .7f, h * .45f, h * 1.4f, c); g_rect(x + h * .15f, y - h * .7f, h * .45f, h * 1.4f, c); break;
    case IC_STOP: g_round(x - h * .65f, y - h * .65f, h * 1.3f, h * 1.3f, 2, c); break;
    case IC_REC: g_circle(x, y, h * .7f, c); break;
    case IC_PLUS: g_rect(x - h * .7f, y - t / 2, h * 1.4f, t, c); g_rect(x - t / 2, y - h * .7f, t, h * 1.4f, c); break;
    case IC_MINUS: g_rect(x - h * .7f, y - t / 2, h * 1.4f, t, c); break;
    case IC_X: g_line(x - h * .6f, y - h * .6f, x + h * .6f, y + h * .6f, t, c); g_line(x + h * .6f, y - h * .6f, x - h * .6f, y + h * .6f, t, c); break;
    case IC_LEFT: g_tri(x + h * .4f, y - h * .6f, x - h * .5f, y, x + h * .4f, y + h * .6f, c); break;
    case IC_RIGHT: g_tri(x - h * .4f, y - h * .6f, x + h * .5f, y, x - h * .4f, y + h * .6f, c); break;
    case IC_UP: g_tri(x - h * .6f, y + h * .4f, x, y - h * .5f, x + h * .6f, y + h * .4f, c); break;
    case IC_DOWN: g_tri(x - h * .6f, y - h * .4f, x, y + h * .5f, x + h * .6f, y - h * .4f, c); break;
    case IC_MENU: for (int i = -1; i <= 1; i++) g_rect(x - h * .7f, y + i * h * .5f - t / 2, h * 1.4f, t, c); break;
    case IC_PENCIL: g_line(x - h * .6f, y + h * .6f, x + h * .5f, y - h * .5f, t * 1.8f, c); g_tri(x - h * .75f, y + h * .75f, x - h * .75f, y + h * .35f, x - h * .35f, y + h * .75f, c); break;
    case IC_BRUSH: g_line(x - h * .2f, y + h * .2f, x + h * .6f, y - h * .6f, t * 1.3f, c); g_circle(x - h * .45f, y + h * .45f, h * .35f, c); break;
    case IC_ERASE: g_round(x - h * .7f, y - h * .3f, h * 1.4f, h * .8f, 2, c); g_rect(x - h * .7f, y + h * .15f, h * 1.4f, t, col_shade(c, -.5f)); break;
    case IC_SELECT: g_rframe(x - h * .7f, y - h * .6f, h * 1.4f, h * 1.2f, 1, t, c); break;
    case IC_METRO: g_tri(x - h * .6f, y + h * .7f, x, y - h * .8f, x + h * .6f, y + h * .7f, col_a(c, 120)); g_line(x, y + h * .4f, x + h * .45f, y - h * .55f, t, c); break;
    case IC_LOOP: g_arc(x, y, h * .7f, t, 0.6f, 5.6f, c); g_tri(x + h * .5f, y - h * .55f, x + h * .9f, y - h * .1f, x + h * .25f, y - h * .1f, c); break;
    case IC_UNDO: g_arc(x + h * .1f, y + h * .1f, h * .6f, t, 3.6f, 7.6f, c); g_tri(x - h * .8f, y - h * .2f, x - h * .3f, y - h * .6f, x - h * .3f, y + h * .1f, c); break;
    case IC_REDO: g_arc(x - h * .1f, y + h * .1f, h * .6f, t, 1.8f, 5.8f, c); g_tri(x + h * .8f, y - h * .2f, x + h * .3f, y - h * .6f, x + h * .3f, y + h * .1f, c); break;
    case IC_SAVE: g_round(x - h * .7f, y - h * .7f, h * 1.4f, h * 1.4f, 2, c); g_rect(x - h * .4f, y - h * .7f, h * .8f, h * .5f, col_shade(c, -.6f)); g_rect(x - h * .45f, y + h * .1f, h * .9f, h * .5f, col_shade(c, -.6f)); break;
    case IC_FOLDER: g_round(x - h * .8f, y - h * .45f, h * 1.6f, h * 1.15f, 2, c); g_round(x - h * .8f, y - h * .7f, h * .7f, h * .4f, 2, c); break;
    case IC_GEAR: g_ring(x, y, h * .65f, h * .3f, c); for (int i = 0; i < 8; i++) { float a = i * .785f; g_circle(x + cosf(a) * h * .72f, y + sinf(a) * h * .72f, h * .17f, c); } break;
    case IC_PIANO: g_round(x - h * .8f, y - h * .7f, h * 1.6f, h * 1.4f, 1, c); for (int i = 0; i < 3; i++) g_rect(x - h * .45f + i * h * .45f, y - h * .7f, h * .22f, h * .8f, col_shade(c, -.75f)); break;
    case IC_RACK: for (int i = 0; i < 3; i++) { g_rect(x - h * .8f, y - h * .7f + i * h * .55f, h * .5f, h * .35f, c); g_rect(x - h * .2f, y - h * .7f + i * h * .55f, h, h * .35f, col_a(c, 150)); } break;
    case IC_PLAYLIST: for (int i = 0; i < 3; i++) g_rect(x - h * .8f + (i & 1) * h * .5f, y - h * .7f + i * h * .55f, h * 1.1f, h * .35f, c); break;
    case IC_MIXER: for (int i = 0; i < 3; i++) { g_rect(x - h * .6f + i * h * .6f - t / 2, y - h * .75f, t, h * 1.5f, col_a(c, 140)); g_rect(x - h * .6f + i * h * .6f - h * .2f, y - h * .3f + (i == 1 ? -h * .3f : i ? h * .3f : 0), h * .4f, h * .3f, c); } break;
    case IC_BROWSER: g_rframe(x - h * .8f, y - h * .7f, h * 1.6f, h * 1.4f, 1, t, c); g_rect(x - h * .3f, y - h * .7f, t, h * 1.4f, c); break;
    case IC_PLUG: g_round(x - h * .5f, y - h * .2f, h, h * .7f, 2, c); g_rect(x - h * .3f, y - h * .75f, t, h * .55f, c); g_rect(x + h * .2f, y - h * .75f, t, h * .55f, c); g_rect(x - t / 2, y + h * .5f, t, h * .4f, c); break;
    case IC_WAVE: { float px = x - h * .8f, py = y; for (int i = 1; i <= 12; i++) { float nx = x - h * .8f + i * h * 1.6f / 12, ny = y - sinf(i * .52f) * h * .6f; g_line(px, py, nx, ny, t, c); px = nx; py = ny; } break; }
    case IC_SPEAKER: g_rect(x - h * .7f, y - h * .3f, h * .4f, h * .6f, c); g_tri(x - h * .3f, y - h * .3f, x + h * .2f, y - h * .75f, x + h * .2f, y + h * .75f, c); g_tri(x - h * .3f, y + h * .3f, x - h * .3f, y - h * .3f, x + h * .2f, y + h * .75f, c); g_arc(x + h * .2f, y, h * .5f, t, -0.8f, 0.8f, c); break;
    case IC_MAGNET: g_arc(x, y, h * .6f, h * .35f, 0, 3.1416f, c); g_rect(x - h * .6f, y - h * .6f, h * .35f, h * .6f, c); g_rect(x + h * .25f, y - h * .6f, h * .35f, h * .6f, c); break;
    case IC_ZOOMIN: case IC_ZOOMOUT: g_ring(x - h * .15f, y - h * .15f, h * .5f, t, c); g_line(x + h * .2f, y + h * .2f, x + h * .7f, y + h * .7f, t * 1.5f, c);
        g_rect(x - h * .4f, y - h * .15f - t / 2, h * .5f, t, c); if (ic == IC_ZOOMIN) g_rect(x - h * .15f - t / 2, y - h * .4f, t, h * .5f, c); break;
    case IC_COPY: g_rframe(x - h * .7f, y - h * .7f, h * 1.0f, h * 1.0f, 1, t, col_a(c, 150)); g_round(x - h * .3f, y - h * .3f, h * 1.0f, h * 1.0f, 1, c); break;
    case IC_CHORD: for (int i = 0; i < 3; i++) g_round(x - h * .6f, y - h * .7f + i * h * .5f, h * 1.2f, h * .35f, 1, c); break;
    case IC_HELP: g_ring(x, y, h * .75f, t, c); g_text(F_BOLD, x - 3, y - 8, "?", c); break;
    case IC_EXPORT: g_rect(x - t / 2, y - h * .6f, t, h * .9f, c); g_tri(x - h * .4f, y - h * .25f, x, y - h * .8f, x + h * .4f, y - h * .25f, c); g_rect(x - h * .7f, y + h * .5f, h * 1.4f, t, c); break;
    case IC_STAR: for (int i = 0; i < 5; i++) { float a = -1.5708f + i * 1.2566f; g_tri(x, y, x + cosf(a) * h * .8f, y + sinf(a) * h * .8f, x + cosf(a + .63f) * h * .32f, y + sinf(a + .63f) * h * .32f, c); g_tri(x, y, x + cosf(a) * h * .8f, y + sinf(a) * h * .8f, x + cosf(a - .63f) * h * .32f, y + sinf(a - .63f) * h * .32f, c); } break;
    case IC_DICE: g_round(x - h * .7f, y - h * .7f, h * 1.4f, h * 1.4f, 3, c); { Col d = col_shade(c, -.7f); g_circle(x - h * .3f, y - h * .3f, h * .14f, d); g_circle(x, y, h * .14f, d); g_circle(x + h * .3f, y + h * .3f, h * .14f, d); } break;
    case IC_MUTE: g_icon(IC_SPEAKER, x - 2, y, s * .8f, c); g_line(x + h * .2f, y - h * .5f, x + h * .9f, y + h * .5f, t, c); break;
    case IC_PATTERN: for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) g_rect(x - h * .75f + i * h * .4f, y - h * .45f + j * h * .55f, h * .3f, h * .4f, (i + j) & 1 ? c : col_a(c, 110)); break;
    }
}

// ------------------------------------------------------------------ 2000s-style depth
// Glossy raised button: drop shadow, dark outline, lit-from-above body, glass shine
// on the top half and a bright top edge. BV_DOWN = pushed in, BV_LIT = switched on (glows).
void g_radial(float cx, float cy, float r, Col in, Col out) { fan(cx, cy, r, 0, 6.2831853f, in, out, r < 6 ? 12 : r < 20 ? 20 : 32); }
void g_bevel(float x, float y, float w, float h, float r, Col base, int st) {
    int down = st & BV_DOWN, lit = st & BV_LIT;
    if (r > h / 2) r = h / 2;
    if (lit && !(st & BV_NOGLOW)) g_round(x - 2, y - 2, w + 4, h + 4, r + 2, col_a(base, 70));
    if (!down) g_round(x, y + 1.5f, w, h, r, col_a(0, 120));                     // drop shadow
    g_round(x, y, w, h, r, col_shade(base, -.62f));                               // outline
    float ri = r > 1 ? r - 1 : 0;
    if (down) {
        g_roundg(x + 1, y + 1, w - 2, h - 2, ri, col_shade(base, -.30f), col_shade(base, .02f));
        g_roundg(x + 1, y + 1, w - 2, 4 < h / 3 ? 4 : h / 3, ri, col_a(0, 90), col_a(0, 0));   // inner shadow
    } else {
        g_roundg(x + 1, y + 1, w - 2, h - 2, ri, col_shade(base, lit ? .30f : .26f), col_shade(base, -.20f));
        float gh = (h - 2) * 0.5f, gr = ri > 1 ? ri - 1 : 0;
        g_roundg(x + 2, y + 2, w - 4, gh, gr, col_a(0xFFFFFF, lit ? 105 : 78), col_a(0xFFFFFF, lit ? 34 : 16));   // gloss
        g_rect(x + (r > 2 ? r : 2), y + 1, w - 2 * (r > 2 ? r : 2), 1, col_a(0xFFFFFF, lit ? 150 : 115));     // top edge
        g_rect(x + (r > 2 ? r : 2), y + h - 2, w - 2 * (r > 2 ? r : 2), 1, col_a(0, 60));                       // bottom edge
    }
}
// Sunken well (LCDs, slots): inner shadow on top, light lip on the bottom edge.
void g_well(float x, float y, float w, float h, float r, Col base) {
    g_round(x, y + 1, w, h, r, col_a(0xFFFFFF, 34));        // light lip below
    g_round(x, y, w, h, r, col_shade(base, -.55f));         // dark rim
    float ri = r > 1 ? r - 1 : 0;
    g_roundg(x + 1, y + 1, w - 2, h - 2, ri, col_shade(base, -.25f), base);
    g_roundg(x + 1, y + 1, w - 2, h / 3, ri, col_a(0, 80), col_a(0, 0));
}
// Domed knob cap with a specular highlight.
void g_dome(float cx, float cy, float r, Col base) {
    g_circle(cx, cy + 2, r + 1, col_a(0, 110));
    g_circle(cx, cy, r + 1, col_shade(base, -.6f));
    g_radial(cx, cy, r, col_shade(base, .05f), col_shade(base, -.35f));
    g_radial(cx, cy - r * .12f, r * .82f, col_shade(base, .32f), col_shade(base, .02f));
    g_radial(cx - r * .28f, cy - r * .38f, r * .42f, col_a(0xFFFFFF, 150), col_a(0xFFFFFF, 0));
}
