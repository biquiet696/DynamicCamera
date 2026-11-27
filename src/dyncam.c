/*
 * Dynamic Camera - camera roll in turns and shake at speed for NFS Most Wanted (2005) v1.3
 * Copyright (C) 2026 biquiet696 (bequiet666). License: GPL-3.0-or-later (see LICENSE)
 *
 * One change to the game: in CubicCameraMover::Update (0x47D3C0), the driving camera, the call
 * that hands the finished camera matrix to Camera::SetCameraMatrix (0x4700D0) at 0x47DDFE goes
 * through cave_cam first. The cave adds a small rotation in view space to that matrix (a local
 * of Update) and then continues into the original function. Every other camera (NIS, replay
 * cameras, menus, the rear-view mirror, photo mode) never passes through it.
 *
 * Release builds write no log. Development builds (./build.sh dev, DC_DEV) write DynamicCamera.log
 * and honour Debug = 1 in the ini (speed, sideways g and the applied angles once a second).
 */
#include "win32.h"
#include "version.h"
#include "dc_core.h"

/* ------------------------------------------------------------------------------------------ */
/* Game (speed.exe v1.3)                                                                       */
/* ------------------------------------------------------------------------------------------ */

#define SITE_CALL          0x0047DDFEu   /* call Camera::SetCameraMatrix in CubicCameraMover::Update */
#define FN_SETCAMERAMATRIX 0x004700D0u
#define GAME_STATE         0x00925E90u   /* 6 = racing / free roam */
#define GS_INGAME          6
/* CubicCameraMover: +0x80 CameraAnchor*, +0x9C camera (POV) used this frame */
#define MOVER_ANCHOR       0x80
#define MOVER_POV          0x9C
/* CameraAnchor: +0x00 velocity (vec3), +0x10 speed m/s */
#define ANCHOR_VEL         0x00
#define ANCHOR_SPEED       0x10

static const BYTE k_site_orig[5] = { 0xE8, 0xCD, 0x22, 0xFF, 0xFF };   /* call 0x4700D0 */

__attribute__((used)) DWORD p_4700D0 = FN_SETCAMERAMATRIX;
void __cdecl dc_frame(float dt, const BYTE *mover, float *matrix);

/* Entered by "call" from 0x47DDFE: [esp] = return, [esp+4] = matrix*, [esp+8] = time, ecx = Camera*.
 * esi = CubicCameraMover*, ebp = Update's frame ([ebp+8] = dT). */
__asm__ (
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl _cave_cam\n"
    "_cave_cam:\n"
    "    pushad\n"
    "    mov   eax, dword ptr [esp + 36]\n"   /* matrix (8 registers + return address) */
    "    push  eax\n"
    "    push  esi\n"
    "    push  dword ptr [ebp + 8]\n"
    "    call  _dc_frame\n"
    "    add   esp, 12\n"
    "    popad\n"
    "    jmp   dword ptr [_p_4700D0]\n"
    ".att_syntax prefix\n"
);
extern const BYTE cave_cam[];

/* ------------------------------------------------------------------------------------------ */
/* Settings                                                                                    */
/* ------------------------------------------------------------------------------------------ */

static dc_settings S;
static struct {
    int   enabled;          /* [GENERAL] Enabled */
    int   toggle_key;       /* virtual-key code, 0 = none */
    DWORD pov_mask;         /* bit n = camera n gets the effects */
#ifdef DC_DEV
    int   debug;
#endif
} G;

static dc_state ST;
static int   g_on = 1;      /* toggled by the key */
static int   g_key_was_down;
static char  g_ini[320];
#ifdef DC_DEV
static int   g_last_pov = -1, g_first = 1;
static float g_debug_timer;
static char  g_logp[320];
static HANDLE g_log = INVALID_HANDLE_VALUE;
#endif

static DWORD str_len(const char *s) { DWORD n = 0; while (s[n]) n++; return n; }
static void str_copy(char *d, DWORD cap, const char *s) { DWORD i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void str_cat(char *d, DWORD cap, const char *s) { DWORD n = str_len(d); if (n < cap) str_copy(d + n, cap - n, s); }

#ifdef DC_DEV
static void log_line(const char *f, ...)
{
    char body[700], line[800];
    DWORD w, a[4];
    SYSTEMTIME t;
    __builtin_va_list ap;
    if (g_log == INVALID_HANDLE_VALUE) return;
    __builtin_va_start(ap, f);
    wvsprintfA(body, f, (va_list_t)ap);
    __builtin_va_end(ap);
    GetLocalTime(&t);
    a[0] = t.wHour; a[1] = t.wMinute; a[2] = t.wSecond; a[3] = (DWORD)body;
    wvsprintfA(line, "%02u:%02u:%02u [DynamicCamera] %s\r\n", (va_list_t)a);
    WriteFile(g_log, line, str_len(line), &w, 0);
}
#else
#define log_line(...) ((void)0)
#endif

static int ini_int(const char *sec, const char *key, int def)
{
    return (int)GetPrivateProfileIntA(sec, key, def, g_ini);
}

static float ini_float(const char *sec, const char *key, float def)
{
    char buf[64];
    const char *p = buf;
    float v = 0.0f, scale = 1.0f;
    int neg = 0, digits = 0;
    if (!GetPrivateProfileStringA(sec, key, "", buf, sizeof(buf), g_ini)) return def;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    for (; *p >= '0' && *p <= '9'; p++, digits++) v = v * 10.0f + (float)(*p - '0');
    if (*p == '.')
        for (p++; *p >= '0' && *p <= '9'; p++, digits++) { scale *= 0.1f; v += (float)(*p - '0') * scale; }
    if (!digits) return def;
    return neg ? -v : v;
}

/* "2,3" -> bits 2 and 3; also accepts hex key codes like 0x24 through GetPrivateProfileInt */
static DWORD ini_list(const char *sec, const char *key, DWORD def)
{
    char buf[64];
    DWORD mask = 0;
    const char *p;
    if (!GetPrivateProfileStringA(sec, key, "", buf, sizeof(buf), g_ini)) return def;
    for (p = buf; *p && *p != ';'; p++) if (*p >= '0' && *p <= '9') mask |= 1u << (*p - '0');
    return mask ? mask : def;
}

static int ini_hex(const char *sec, const char *key, int def)
{
    char buf[32];
    const char *p = buf;
    int v = 0, any = 0, base = 10;
    if (!GetPrivateProfileStringA(sec, key, "", buf, sizeof(buf), g_ini)) return def;
    while (*p == ' ' || *p == '\t') p++;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
    for (;; p++) {
        int d;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (base == 16 && *p >= 'a' && *p <= 'f') d = *p - 'a' + 10;
        else if (base == 16 && *p >= 'A' && *p <= 'F') d = *p - 'A' + 10;
        else break;
        v = v * base + d; any = 1;
    }
    return any ? v : def;
}

#ifdef DC_DEV
static int f2i(float f)
{
    unsigned short cw, tr;
    int r;
    __asm__ volatile (
        "fnstcw %[cw]\n\t"
        "movw   %[cw], %%ax\n\t"
        "orw    $0x0C00, %%ax\n\t"
        "movw   %%ax, %[tr]\n\t"
        "flds   %[f]\n\t"
        "fldcw  %[tr]\n\t"
        "fistpl %[r]\n\t"
        "fldcw  %[cw]\n\t"
        : [cw] "=m" (cw), [tr] "=m" (tr), [r] "=m" (r) : [f] "m" (f) : "eax");
    return r;
}
#define X100(v) (f2i((v) * 100.0f))
#endif

static void load_settings(void)
{
    dc_defaults(&S);
    G.enabled    = ini_int("GENERAL", "Enabled", 1);
    G.toggle_key = ini_hex("GENERAL", "ToggleKey", 0x24);
    G.pov_mask   = ini_list("GENERAL", "Cameras", (1u << 2) | (1u << 3));
#ifdef DC_DEV
    G.debug      = ini_int("GENERAL", "Debug", 0);
#endif

    S.roll_on           = ini_int("ROLL", "Enabled", 1);
    S.roll_strength     = ini_float("ROLL", "Strength", S.roll_strength);
    S.roll_max          = ini_float("ROLL", "MaxAngle", S.roll_max);
    S.roll_smoothing    = ini_float("ROLL", "Smoothing", S.roll_smoothing);
    S.roll_min_speed    = ini_float("ROLL", "StartSpeed", S.roll_min_speed);
    S.roll_full_speed   = ini_float("ROLL", "FullSpeed", S.roll_full_speed);
    S.roll_direction    = ini_int("ROLL", "Direction", 1) < 0 ? -1.0f : 1.0f;

    S.shake_on          = ini_int("SHAKE", "Enabled", 1);
    S.shake_strength    = ini_float("SHAKE", "Strength", S.shake_strength);
    S.shake_move        = ini_float("SHAKE", "Move", S.shake_move);
    S.shake_start_speed = ini_float("SHAKE", "StartSpeed", S.shake_start_speed);
    S.shake_full_speed  = ini_float("SHAKE", "FullSpeed", S.shake_full_speed);
    S.shake_frequency   = ini_float("SHAKE", "Frequency", S.shake_frequency);

    /* keep the motion sane whatever is typed in the ini */
    if (S.roll_max < 0.0f) S.roll_max = 0.0f;
    if (S.roll_max > 15.0f) S.roll_max = 15.0f;
    if (S.shake_strength < 0.0f) S.shake_strength = 0.0f;
    if (S.shake_strength > 3.0f) S.shake_strength = 3.0f;
    if (S.shake_move < 0.0f) S.shake_move = 0.0f;
    if (S.shake_move > 0.5f) S.shake_move = 0.5f;
}

/* ------------------------------------------------------------------------------------------ */
/* Per frame (called from cave_cam)                                                            */
/* ------------------------------------------------------------------------------------------ */

void __cdecl dc_frame(float dt, const BYTE *mover, float *matrix)
{
    const BYTE *anchor;
    int pov, want;
    dc_out o;

    if (*(volatile int *)GAME_STATE != GS_INGAME) { dc_reset(&ST); return; }
    anchor = *(const BYTE *const *)(mover + MOVER_ANCHOR);
    if (!anchor) return;
    pov = *(const int *)(mover + MOVER_POV);

#ifdef DC_DEV
    if (pov != g_last_pov) {
        log_line("camera %d - effects %s", pov, (pov >= 0 && pov < 32 && (G.pov_mask >> pov & 1)) ? "on" : "off");
        g_last_pov = pov;
    }
#endif
    if (G.toggle_key) {
        int down = (GetAsyncKeyState(G.toggle_key) & 0x8000) != 0;
        if (down && !g_key_was_down) { g_on = !g_on; log_line("toggle key: effects %s", g_on ? "on" : "off"); }
        g_key_was_down = down;
    }
    want = g_on && pov >= 0 && pov < 32 && (G.pov_mask >> pov & 1);

    dc_step(&ST, &S, dt, (const float *)(anchor + ANCHOR_VEL), *(const float *)(anchor + ANCHOR_SPEED), want,
            (float (*)[4])matrix, &o);
#ifdef DC_DEV

    if (g_first) {
        g_first = 0;
        log_line("first frame: camera vertical = world axis %d, view Y %s", o.up_axis, o.y_sign > 0 ? "up" : "down");
    }
    if (G.debug) {
        g_debug_timer += dt;
        if (g_debug_timer >= 1.0f) {
            g_debug_timer = 0.0f;
            log_line("speed %d km/h, side g x100 %d, roll x100 %d deg, shake %d%%, pitch x100 %d, yaw x100 %d, move %d/%d cm",
                     f2i(*(const float *)(anchor + ANCHOR_SPEED) * 3.6f), X100(o.lat_g), X100(o.roll),
                     X100(o.shake), X100(o.pitch), X100(o.yaw), X100(o.dx), X100(o.dy));
        }
    }
#else
    (void)o;
#endif
}

/* ------------------------------------------------------------------------------------------ */
/* Entry                                                                                       */
/* ------------------------------------------------------------------------------------------ */

static void message(const char *text)
{
    MessageBoxA(0, text, "Dynamic Camera " DC_VERSION_STR, MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
}

static void paths(HMODULE self)
{
    char dir[300];
    DWORD n = GetModuleFileNameA(self, dir, sizeof(dir)), i, cut = 0;
    if (n == 0 || n >= sizeof(dir)) n = 0;
    for (i = 0; i < n; i++) if (dir[i] == '\\' || dir[i] == '/') cut = i + 1;
    dir[cut] = 0;
    str_copy(g_ini, sizeof(g_ini), dir); str_cat(g_ini, sizeof(g_ini), "DynamicCamera.ini");
#ifdef DC_DEV
    str_copy(g_logp, sizeof(g_logp), dir); str_cat(g_logp, sizeof(g_logp), "DynamicCamera.log");
#endif
}

static void startup(HMODULE self)
{
    DWORD base = (DWORD)GetModuleHandleA(0), nt, old, i;
    BYTE code[5];
    volatile BYTE *site = (volatile BYTE *)SITE_CALL;
    LONG rel;

    paths(self);
#ifdef DC_DEV
    g_log = CreateFileA(g_logp, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
#endif
    log_line("=== Dynamic Camera " DC_VERSION_STR " ===");

    nt = base + *(DWORD *)(base + 0x3C);
    if (base != 0x400000 || *(DWORD *)(nt + 8) != 0x438E4C8Cu || base + *(DWORD *)(nt + 40) != 0x7C4040u) {
        log_line("speed.exe is not v1.3 - nothing changed");
        message("This speed.exe is not supported.\n\nDynamic Camera needs NFS Most Wanted v1.3. Nothing was changed.");
        return;
    }
    load_settings();
    if (!G.enabled) { log_line("Enabled = 0 - nothing changed"); return; }

    for (i = 0; i < 5; i++)
        if (site[i] != k_site_orig[i]) {
            log_line("game code at %08lX was changed by another plugin - nothing changed", SITE_CALL);
            message("Another plugin already changed the game's driving camera code (0x47DDFE).\n\n"
                    "Dynamic Camera did not change anything.");
            return;
        }

    rel = (LONG)((DWORD)cave_cam - (SITE_CALL + 5));
    code[0] = 0xE8;
    code[1] = (BYTE)rel; code[2] = (BYTE)(rel >> 8); code[3] = (BYTE)(rel >> 16); code[4] = (BYTE)(rel >> 24);
    if (!VirtualProtect((void *)SITE_CALL, 5, PAGE_EXECUTE_READWRITE, &old)) {
        log_line("VirtualProtect failed - nothing changed");
        return;
    }
    for (i = 0; i < 5; i++) site[i] = code[i];
    VirtualProtect((void *)SITE_CALL, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)SITE_CALL, 5);

#ifdef DC_DEV
    log_line("roll: %s, %d.%02d deg per g, max %d.%02d deg, smoothing %d ms, %d..%d km/h, direction %d",
             S.roll_on ? "on" : "off", X100(S.roll_strength) / 100, X100(S.roll_strength) % 100,
             X100(S.roll_max) / 100, X100(S.roll_max) % 100, f2i(S.roll_smoothing * 1000.0f),
             f2i(S.roll_min_speed), f2i(S.roll_full_speed), f2i(S.roll_direction));
    log_line("shake: %s, %d.%02d deg, move %d cm, %d..%d km/h, frequency x100 %d", S.shake_on ? "on" : "off",
             X100(S.shake_strength) / 100, X100(S.shake_strength) % 100, X100(S.shake_move),
             f2i(S.shake_start_speed), f2i(S.shake_full_speed), X100(S.shake_frequency));
    log_line("cameras mask %08lX, toggle key 0x%02X, debug %d", G.pov_mask, G.toggle_key, G.debug);
    log_line("hooked the driving camera at %08lX", SITE_CALL);
#endif
}

BOOL WINAPI DllMain(HMODULE self, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        startup(self);
    }
#ifdef DC_DEV
    else if (reason == DLL_PROCESS_DETACH && g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
#endif
    return TRUE;
}
