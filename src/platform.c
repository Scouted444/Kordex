// Files, folders and settings (Vita: ux0:data/kordex, PC: ./kordex_data).
#include "app.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>

#ifdef __vita__
int g_isVita = 1;
const char* data_dir(void) { return "ux0:data/kordex"; }
#elif defined(__EMSCRIPTEN__)
int g_isVita = 0;
const char* data_dir(void) { return "/kordex"; }
#else
int g_isVita = 0;
const char* data_dir(void) { const char* e = getenv("KORDEX_DATA"); return e ? e : "kordex_data"; }
#endif

static void mk(const char* sub) {
    char p[512];
    snprintf(p, sizeof p, "%s%s%s", data_dir(), sub[0] ? "/" : "", sub);
#ifdef _WIN32
    mkdir(p);
#else
    mkdir(p, 0777);
#endif
}
void ensure_dirs(void) {
#ifdef __vita__
    mkdir("ux0:data", 0777);
#endif
    mk(""); mk("projects"); mk("exports"); mk("samples"); mk("plugins");
}

int list_dir(const char* sub, const char* ext, char names[][64], int max) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s", data_dir(), sub);
    DIR* d = opendir(p);
    if (!d) return 0;
    int n = 0, el = (int)strlen(ext);
    struct dirent* e;
    while ((e = readdir(d)) && n < max) {
        int l = (int)strlen(e->d_name);
        if (l <= el || l > 63 || strcasecmp(e->d_name + l - el, ext)) continue;
        strcpy(names[n++], e->d_name);
    }
    closedir(d);
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && strcasecmp(names[j - 1], names[j]) > 0; j--) {
            char t[64]; strcpy(t, names[j]); strcpy(names[j], names[j - 1]); strcpy(names[j - 1], t);
        }
    return n;
}

void settings_load(void) {
    char p[512]; snprintf(p, sizeof p, "%s/settings.cfg", data_dir());
    FILE* f = fopen(p, "r");
    if (!f) return;
    char k[32]; int v;
    while (fscanf(f, "%31s %d", k, &v) == 2) {
        if (!strcmp(k, "theme")) CFG.theme = clampi(v, 0, NTHEMES - 1);
        else if (!strcmp(k, "metronome")) CFG.metronomeVol = clampi(v, 0, 100);
        else if (!strcmp(k, "autosave")) CFG.autosave = !!v;
        else if (!strcmp(k, "hints")) CFG.showHints = !!v;
        else if (!strcmp(k, "knobsens")) CFG.knobSens = clampi(v, 0, 100);
        else if (!strcmp(k, "latency")) CFG.latency = clampi(v, 0, 2);
        else if (!strcmp(k, "firstrun")) CFG.firstRun = !!v;
    }
    fclose(f);
}
void settings_save(void) {
    ensure_dirs();
    char p[512]; snprintf(p, sizeof p, "%s/settings.cfg", data_dir());
    FILE* f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "theme %d\nmetronome %d\nautosave %d\nhints %d\nknobsens %d\nlatency %d\nfirstrun 0\n",
            CFG.theme, CFG.metronomeVol, CFG.autosave, CFG.showHints, CFG.knobSens, CFG.latency);
    fclose(f);
}
