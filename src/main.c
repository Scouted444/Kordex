// Entry point: SDL window/renderer, input (touch, mouse, Vita buttons, sticks, keyboard).
#include "app.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
void web_download(const char* path) {
    EM_ASM({
        var p = UTF8ToString($0);
        try {
            var data = FS.readFile(p);
            var blob = new Blob([data], {type: 'audio/wav'});
            var a = document.createElement('a');
            a.href = URL.createObjectURL(blob); a.download = p.split('/').pop();
            document.body.appendChild(a); a.click(); a.remove();
            setTimeout(function(){ URL.revokeObjectURL(a.href); }, 4000);
        } catch (e) { console.log(e); }
    }, path);
}
#endif

#ifdef __vita__
#include <psp2/power.h>
#include <psp2/kernel/threadmgr.h>
int _newlib_heap_size_user = 192 * 1024 * 1024;
// Vita SDL joystick button order
enum { VB_TRIANGLE, VB_CIRCLE, VB_CROSS, VB_SQUARE, VB_L, VB_R, VB_DOWN, VB_LEFT, VB_UP, VB_RIGHT, VB_SELECT, VB_START };
static const u32 VMAP[12] = {B_TRIANGLE, B_CIRCLE, B_CROSS, B_SQUARE, B_L, B_R, B_DOWN, B_LEFT, B_UP, B_RIGHT, B_SELECT, B_START};
#endif

static u32 lastTapTime;
static float lastTapX, lastTapY;
#ifdef __vita__
static u32 repeatAt[16];
#endif

static void pointerDown(float x, float y) {
    u32 now = SDL_GetTicks();
    IN.x = x; IN.y = y; IN.down = 1; IN.pressed = 1; IN.sx = x; IN.sy = y; IN.pressTime = now;
    IN.doubleTap = now - lastTapTime < 320 && fabsf(x - lastTapX) < 18 && fabsf(y - lastTapY) < 18;
    lastTapTime = IN.doubleTap ? 0 : now; lastTapX = x; lastTapY = y;
}
static void pointerMove(float x, float y) { IN.dx += x - IN.x; IN.dy += y - IN.y; IN.x = x; IN.y = y; }
static void pointerUp(float x, float y) { IN.x = x; IN.y = y; IN.down = 0; IN.released = 1; }

static u32 keyToButton(SDL_Keycode k) {
    switch (k) {
    case SDLK_UP: return B_UP; case SDLK_DOWN: return B_DOWN; case SDLK_LEFT: return B_LEFT; case SDLK_RIGHT: return B_RIGHT;
    case SDLK_z: return B_CROSS; case SDLK_x: case SDLK_ESCAPE: return B_CIRCLE; case SDLK_a: return B_SQUARE; case SDLK_s: return B_TRIANGLE;
    case SDLK_q: return B_L; case SDLK_w: return B_R; case SDLK_SPACE: case SDLK_RETURN: return B_START; case SDLK_TAB: return B_SELECT;
    }
    return 0;
}

static SDL_Window* win;
static SDL_Renderer* ren;
static SDL_Joystick* joy;
static SDL_GameController* pad;
static u32 last;
static int running = 1;

static void frame(void) {
        IN.pressed = IN.released = IN.doubleTap = IN.longPress = 0;
        IN.dx = IN.dy = 0; IN.bPressed = IN.bRepeat = 0; IN.wheel = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: running = 0; break;
            case SDL_MOUSEBUTTONDOWN: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) pointerDown(e.button.x, e.button.y); break;
            case SDL_MOUSEMOTION: if (e.motion.which != SDL_TOUCH_MOUSEID) pointerMove(e.motion.x, e.motion.y); break;
            case SDL_MOUSEBUTTONUP: if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT) pointerUp(e.button.x, e.button.y); break;
            case SDL_MOUSEWHEEL: IN.wheel += e.wheel.y; break;
#ifdef __EMSCRIPTEN__
            case SDL_FINGERDOWN: if (!IN.down) pointerDown(e.tfinger.x * SCREEN_W, e.tfinger.y * SCREEN_H); break;
            case SDL_FINGERMOTION: pointerMove(e.tfinger.x * SCREEN_W, e.tfinger.y * SCREEN_H); break;
            case SDL_FINGERUP: pointerUp(e.tfinger.x * SCREEN_W, e.tfinger.y * SCREEN_H); break;
#else
            case SDL_FINGERDOWN: if (e.tfinger.touchId == SDL_GetTouchDevice(0) && !IN.down) pointerDown(e.tfinger.x * SCREEN_W, e.tfinger.y * SCREEN_H); break;
            case SDL_FINGERMOTION: if (e.tfinger.touchId == SDL_GetTouchDevice(0)) pointerMove(e.tfinger.x * SCREEN_W, e.tfinger.y * SCREEN_H); break;
            case SDL_FINGERUP: if (e.tfinger.touchId == SDL_GetTouchDevice(0)) pointerUp(e.tfinger.x * SCREEN_W, e.tfinger.y * SCREEN_H); break;
#endif
#ifdef __vita__
            case SDL_JOYBUTTONDOWN: if (e.jbutton.button < 12) { IN.buttons |= VMAP[e.jbutton.button]; IN.bPressed |= VMAP[e.jbutton.button]; IN.bRepeat |= VMAP[e.jbutton.button]; repeatAt[e.jbutton.button] = SDL_GetTicks() + 350; } break;
            case SDL_JOYBUTTONUP: if (e.jbutton.button < 12) IN.buttons &= ~VMAP[e.jbutton.button]; break;
#endif
            case SDL_KEYDOWN: { u32 b = keyToButton(e.key.keysym.sym); if (b) { if (!e.key.repeat) IN.bPressed |= b; IN.bRepeat |= b; IN.buttons |= b; } break; }
            case SDL_KEYUP: { u32 b = keyToButton(e.key.keysym.sym); IN.buttons &= ~b; break; }
            }
        }
#ifdef __vita__
        for (int i = 0; i < 12; i++) if ((IN.buttons & VMAP[i]) && SDL_GetTicks() >= repeatAt[i]) { IN.bRepeat |= VMAP[i]; repeatAt[i] = SDL_GetTicks() + 70; }
        if (joy) {
            float a[4];
            for (int i = 0; i < 4; i++) { int v = SDL_JoystickGetAxis(joy, i); a[i] = fabsf(v) < 7000 ? 0 : v / 32768.f; }
            IN.lx = a[0]; IN.ly = a[1]; IN.rx = a[2]; IN.ry = a[3];
        }
#else
        if (pad) {
            float a[4] = {SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32768.f, SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) / 32768.f,
                          SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX) / 32768.f, SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY) / 32768.f};
            for (int i = 0; i < 4; i++) if (fabsf(a[i]) < 0.2f) a[i] = 0;
            IN.lx = a[0]; IN.ly = a[1]; IN.rx = a[2]; IN.ry = a[3];
        }
        if (IN.wheel) IN.ly = -IN.wheel * 3;
        else if (!pad) IN.ly = IN.lx = IN.rx = IN.ry = 0;
#endif
        if (IN.down && !IN.longPress && SDL_GetTicks() - IN.pressTime > 500 && fabsf(IN.x - IN.sx) < 10 && fabsf(IN.y - IN.sy) < 10 && IN.pressTime) { IN.longPress = 1; IN.pressTime = 0; }
        u32 now = SDL_GetTicks();
        app_frame((now - last) / 1000.f);
        last = now;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderPresent(ren);
        if (app_wants_quit()) running = 0;
#ifdef __EMSCRIPTEN__
        static u32 lastSync;
        if (now - lastSync > 3000) { lastSync = now; EM_ASM({ if (!Module.syncing) { Module.syncing = 1; FS.syncfs(false, function(){ Module.syncing = 0; }); } }); }
#endif
}

#ifdef __EMSCRIPTEN__
static void fitCanvas(void) {
    double w, h; emscripten_get_element_css_size("#canvas", &w, &h);
    if (w > 0 && h > 0) SDL_SetWindowSize(win, (int)w, (int)h);
}
static EM_BOOL onResize(int t, const EmscriptenUiEvent* e, void* u) { (void)t; (void)e; (void)u; fitCanvas(); return 0; }
EMSCRIPTEN_KEEPALIVE void kordex_start(void);
#endif

static void startApp(void) {
#ifdef __vita__
    // Run at full speed (the default is 333 MHz) and keep the UI on core 0;
    // the audio thread pins itself to core 1 so drawing can never starve it.
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
#endif
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
#ifdef __EMSCRIPTEN__
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) < 0) { running = 0; return; }
    win = SDL_CreateWindow(APP_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W, SCREEN_H,
                                       g_isVita ? 0 : SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
    SDL_RenderSetLogicalSize(ren, SCREEN_W, SCREEN_H);
    joy = SDL_NumJoysticks() > 0 ? SDL_JoystickOpen(0) : NULL;
    if (!g_isVita) for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }
    (void)joy;
    app_init(ren);
    last = SDL_GetTicks();
}

#ifdef __EMSCRIPTEN__
// Called from JS once the saved files have been loaded from browser storage.
void kordex_start(void) {
    startApp();
    fitCanvas();
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, 0, 0, onResize);
    EM_ASM({ if (Module.onKordexReady) Module.onKordexReady(); });
    emscripten_set_main_loop(frame, 0, 0);
}
int main(int argc, char** argv) {
    (void)argc; (void)argv;
    EM_ASM({
        FS.mkdir('/kordex');
        FS.mount(IDBFS, {}, '/kordex');
        FS.syncfs(true, function(err) { Module.ccall('kordex_start', null, [], []); });
    });
    return 0;
}
#else
int main(int argc, char** argv) {
    (void)argc; (void)argv;
    startApp();
    while (running) frame();
    app_quit_save();
    audio_shutdown();
    SDL_Quit();
    return 0;
}
#endif
