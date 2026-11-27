/* Freestanding 32-bit x87 build of the maths, same flags as the plugin (no SSE). Linux, raw syscalls. */
#include "../src/dc_core.h"
static int sys3(int n, int a, int b, int c) { int r; __asm__ volatile ("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory"); return r; }
static void puts_(const char *s) { int n = 0; while (s[n]) n++; sys3(4, 1, (int)s, n); }
static void puti(int v) { char b[16]; int i = 15; b[i] = 0; int neg = v < 0; if (neg) v = -v; do { b[--i] = '0' + v % 10; v /= 10; } while (v); if (neg) b[--i] = '-'; puts_(b + i); }
static void *memset_(void *d, int c, unsigned n) { char *p = d; while (n--) *p++ = c; return d; }
void *memset(void *d, int c, unsigned n) { return memset_(d, c, n); }
void *memcpy(void *d, const void *s, unsigned n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
static float run(float fps)
{
    dc_settings s; dc_state st; dc_out o; float m[4][4], ang = 0, v = 27.78f, a = 0.8f * 9.81f, dt = 1.0f / fps;
    dc_defaults(&s); s.shake_on = 0; dc_reset(&st);
    for (int i = 0; i < (int)(3 * fps); i++) {
        ang += a / v * dt;
        float c = dc_cos(ang), sn = dc_sin(ang), vel[3] = { v * c, -v * sn, 0 };
        for (int k = 0; k < 4; k++) for (int j = 0; j < 4; j++) m[k][j] = (k == 3 && j == 3);
        m[0][0] = -sn; m[1][0] = -c; m[2][1] = 1; m[0][2] = c; m[1][2] = -sn;
        dc_step(&st, &s, dt, vel, v, 1, m, &o);
    }
    return o.roll;
}
void _start(void)
{
    int bad = 0, r30 = (int)(run(30) * 1000), r144 = (int)(run(144) * 1000);
    puts_("i686 x87: roll x1000 at 30 fps "); puti(r30); puts_(", at 144 fps "); puti(r144); puts_("\n");
    bad |= r30 < 3950 || r30 > 4050 || r144 < 3950 || r144 > 4050;
    int e = (int)(dc_exp(-1.0f) * 1000000); puts_("exp(-1) x1e6 "); puti(e); puts_("\n"); bad |= e < 367870 || e > 367890;
    puts_(bad ? "FAILED\n" : "ok\n");
    sys3(1, bad, 0, 0);
}
