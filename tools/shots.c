// Headless harness: runs the real app with scripted input and saves screenshots
// (software renderer) + renders the demos to WAV through the real engine.
#include "../src/app.h"

static SDL_Renderer* R; static SDL_Surface* surf;
static void frame(void) {
    IN.dx = IN.dy = 0;
    app_frame(1 / 60.f);
    IN.pressed = IN.released = IN.doubleTap = IN.longPress = 0; IN.bPressed = IN.bRepeat = 0;
    static float buf[4096]; eng_render(buf, 800);   // advance audio ~1 frame
}
static void frames(int n) { for (int i = 0; i < n; i++) frame(); }
static void shot(const char* name) { frame(); char p[256]; sprintf(p, "/tmp/pb/%s.bmp", name); SDL_SaveBMP(surf, p); }
static void tap(float x, float y) { IN.x = x; IN.y = y; IN.sx = x; IN.sy = y; IN.down = 1; IN.pressed = 1; frame(); IN.down = 0; IN.released = 1; frame(); }
static void dtap(float x, float y) { tap(x, y); IN.x = x; IN.y = y; IN.sx = x; IN.sy = y; IN.down = 1; IN.pressed = 1; IN.doubleTap = 1; frame(); IN.down = 0; IN.released = 1; frame(); }
static void drag(float x0, float y0, float x1, float y1, int steps) {
    IN.x = x0; IN.y = y0; IN.sx = x0; IN.sy = y0; IN.down = 1; IN.pressed = 1; frame();
    for (int i = 1; i <= steps; i++) { float nx = x0 + (x1 - x0) * i / steps, ny = y0 + (y1 - y0) * i / steps; IN.dx = nx - IN.x; IN.dy = ny - IN.y; IN.x = nx; IN.y = ny; app_frame(1 / 60.f); IN.pressed = 0; }
    IN.down = 0; IN.released = 1; frame();
}
static void btn(u32 b) { IN.bPressed = b; IN.bRepeat = b; IN.buttons = b; app_frame(1 / 60.f); IN.buttons = 0; frame(); }
extern Settings CFG;

int main(int argc, char** argv) {
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    setenv("KORDEX_DATA", "/tmp/pb/data", 1);
    SDL_Init(SDL_INIT_AUDIO);
    surf = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
    R = SDL_CreateSoftwareRenderer(surf);
    app_init(R);
    SDL_PauseAudio(1);
    const char* mode = argc > 1 ? argv[1] : "shots";
    if (!strcmp(mode, "wav")) {
        for (int d = 0; d < NDEMO; d++) {
            demo_load(d);
            char p[256]; sprintf(p, "/tmp/pb/demo%d.wav", d);
            printf("render %s -> %d\n", DEMO_NAMES[d], export_wav(p, 0));
        }
        return 0;
    }
    demo_load(0);
    frames(2);
    shot("01_playlist");
    TR.songMode = 1; transport_set_pos(BAR_TICKS * 12); transport_play();
    for (int i = 0; i < 90; i++) frame();
    shot("02_playlist_playing");
    extern struct { int view, browser, selCh, mixSel, fxSlot, frame; float mx, my, mw, mh; int dirty; char projectName[64]; int recNotes[128]; } U;
    U.view = 1; S.curPat = 0; shot("03_rack");
    U.view = 2; U.selCh = 6; S.curPat = 5; shot("04_piano");
    U.view = 3; U.mixSel = 6; shot("05_mixer");
    U.view = 4; U.selCh = 0; shot("06_plugin");
    U.selCh = 6; shot("07_plugin_elixir");
    U.selCh = 4; shot("08_plugin_trio");
    U.mixSel = 6; U.fxSlot = 0; U.view = 5; shot("09_fx_delay");
    U.view = 6; shot("10_settings");
    for (int t = 1; t < NTHEMES; t += 1) { CFG.theme = t; theme_set(t); U.view = t % 4 == 0 ? 0 : t % 4 == 1 ? 1 : t % 4 == 2 ? 2 : 3; char n[64]; sprintf(n, "11_theme_%02d", t); shot(n); }
    CFG.theme = 0; theme_set(0);
    U.view = 1; tap(960 - 80, 64 + 19); shot("12_add_menu");
    IN.bPressed = B_CIRCLE; frame();
    U.browser = 0; U.view = 2; shot("13_piano_full");
    // edit test: draw a note in the piano roll
    int before = S.pat[S.curPat].nl[U.selCh].count;
    tap(400, 250);
    printf("piano roll: notes %d -> %d\n", before, S.pat[S.curPat].nl[U.selCh].count);
    printf("undo -> %d (notes %d)\n", undo(), S.pat[S.curPat].nl[U.selCh].count);
    // keyboard dialog
    U.view = 0; frame();
    tap(40, 12); shot("14_file_menu");
    IN.pressed = 0; frame();
    { extern void kb_open(const char*, char*, int, int); static char nm[40] = "My Song"; kb_open("Save project as", nm, 30, 999); }
    shot("15_save_keyboard");
    return 0;
}
