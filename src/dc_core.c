/*
 * Dynamic Camera - effect maths.
 * Copyright (C) 2026 biquiet696 (bequiet666). License: GPL-3.0-or-later (see LICENSE)
 *
 * Roll:  the car's sideways acceleration (change of its velocity, taken along the camera's own
 *        right axis, so no assumption about the game's world axes is needed) -> degrees of roll,
 *        faded in with speed, clamped and smoothed twice (acceleration, then roll).
 * Shake: buffeting like a strong head wind: smooth random jolts (value noise, ~11 Hz, plus a
 *        slower ~3 Hz drift) on pitch, yaw and roll, and the camera itself thrown sideways and
 *        up and down around the car. The noise repeats every 100 s, so it never jumps; the amount
 *        grows linearly with speed between two thresholds.
 * Both are applied as rotations in view space (camera position is unchanged), M' = M * R.
 * Every smoothing step uses the real frame time, so 30, 60 and 144 fps look the same.
 */
#include "dc_core.h"

#define PI      3.14159265f
#define DEG2RAD 0.01745329f
#define G       9.81f

float dc_sin(float x)  { float r; __asm__ ("fsin"  : "=t" (r) : "0" (x)); return r; }
float dc_cos(float x)  { float r; __asm__ ("fcos"  : "=t" (r) : "0" (x)); return r; }
float dc_sqrt(float x) { float r; if (x <= 0.0f) return 0.0f; __asm__ ("fsqrt" : "=t" (r) : "0" (x)); return r; }

/* e^x with the x87: 2^(x*log2 e) = 2^f * 2^n */
float dc_exp(float x)
{
    float r;
    if (x < -80.0f) return 0.0f;
    if (x > 80.0f) x = 80.0f;
    __asm__ (
        "fldl2e\n\t"
        "fmulp\n\t"              /* st0 = y = x*log2(e)           */
        "fld    %%st(0)\n\t"
        "frndint\n\t"            /* st0 = n, st1 = y              */
        "fxch\n\t"               /* st0 = y, st1 = n              */
        "fsub   %%st(1), %%st\n\t" /* st0 = y - n                 */
        "f2xm1\n\t"
        "fld1\n\t"
        "faddp\n\t"              /* st0 = 2^(y-n), st1 = n        */
        "fscale\n\t"
        "fstp   %%st(1)\n\t"
        : "=t" (r) : "0" (x));
    return r;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float absf(float v) { return v < 0.0f ? -v : v; }

/* 0 below a, 1 above b, smooth in between */
static float ramp(float v, float a, float b)
{
    float t;
    if (b <= a) return v >= a ? 1.0f : 0.0f;
    t = clampf((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* share of the way to the target after dt with time constant tau */
static float follow(float dt, float tau)
{
    if (tau <= 0.0001f) return 1.0f;
    return 1.0f - dc_exp(-dt / tau);
}

/* 0 below a, 1 above b, straight line in between */
static float lin(float v, float a, float b)
{
    if (b <= a) return v >= a ? 1.0f : 0.0f;
    return clampf((v - a) / (b - a), 0.0f, 1.0f);
}

/* whole part of a non-negative float (x87, no C runtime helper) */
static int trunc_i(float f)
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

/* random value in -1..1 for an integer */
static float hrand(unsigned k)
{
    k ^= k >> 16; k *= 0x7FEB352Du;
    k ^= k >> 15; k *= 0x846CA68Bu;
    k ^= k >> 16;
    return (float)(k & 0xFFFFu) / 32767.5f - 1.0f;
}

/* smooth random noise at f jolts per second; f*100 is whole, so it repeats every 100 s */
static float vnoise(float t, float f, unsigned seed)
{
    float x = t * f, u, a, b;
    int k = (int)(f * 100.0f + 0.5f), i = trunc_i(x);
    if (k < 1) k = 1;
    u = x - (float)i;
    u = u * u * (3.0f - 2.0f * u);
    a = hrand(seed * 0x9E3779B1u + (unsigned)(i % k));
    b = hrand(seed * 0x9E3779B1u + (unsigned)((i + 1) % k));
    return a + (b - a) * u;
}

/* wind buffeting: quick jolts over a slower drift, about -1..1 */
static float buffet(float t, unsigned seed)
{
    return 0.65f * vnoise(t, 11.0f, seed) + 0.35f * vnoise(t, 3.0f, seed + 101u);
}

/* M = M * R, R = rotation by deg in the plane of view axes a -> b */
static void turn(float m[4][4], int a, int b, float deg)
{
    float c, s;
    int r;
    if (deg == 0.0f) return;
    c = dc_cos(deg * DEG2RAD);
    s = dc_sin(deg * DEG2RAD);
    for (r = 0; r < 4; r++) {
        float x = m[r][a], y = m[r][b];
        m[r][a] = x * c - y * s;
        m[r][b] = x * s + y * c;
    }
}

void dc_defaults(dc_settings *s)
{
    s->roll_on = 1;
    s->roll_strength = 5.0f;
    s->roll_max = 6.0f;
    s->roll_smoothing = 0.25f;
    s->roll_min_speed = 30.0f;
    s->roll_full_speed = 90.0f;
    s->roll_direction = 1.0f;
    s->shake_on = 1;
    s->shake_strength = 0.9f;
    s->shake_move = 0.08f;
    s->shake_start_speed = 225.0f;
    s->shake_full_speed = 320.0f;
    s->shake_frequency = 1.0f;
}

void dc_reset(dc_state *st)
{
    st->vprev[0] = st->vprev[1] = st->vprev[2] = 0.0f;
    st->have_prev = 0;
    st->lat = st->roll = st->shake = st->fade = st->t = 0.0f;
}

int dc_step(dc_state *st, const dc_settings *s, float dt, const float vel[3], float speed, int want,
            float m[4][4], dc_out *out)
{
    float kmh = speed * 3.6f, roll, pitch = 0.0f, yaw = 0.0f, dx = 0.0f, dy = 0.0f, amp, move, ysign;
    int k, up = 0;

    if (!(dt == dt) || dt < 0.0f) dt = 0.0f;   /* NaN guard */
    if (dt > 0.1f) dt = 0.1f;

    /* which world axis the camera's vertical is closest to, and whether view Y points up */
    for (k = 1; k < 3; k++) if (absf(m[k][1]) > absf(m[up][1])) up = k;
    ysign = m[up][1] < 0.0f ? -1.0f : 1.0f;

    if (dt > 0.0001f) {
        float dv[3], jump;
        st->fade += ((want ? 1.0f : 0.0f) - st->fade) * follow(dt, 0.30f);
        dv[0] = vel[0] - st->vprev[0];
        dv[1] = vel[1] - st->vprev[1];
        dv[2] = vel[2] - st->vprev[2];
        jump = dc_sqrt(dv[0] * dv[0] + dv[1] * dv[1] + dv[2] * dv[2]);
        if (st->have_prev && jump < 30.0f) {
            /* view-space X axis in world = column 0 of the rotation part */
            float a = (dv[0] * m[0][0] + dv[1] * m[1][0] + dv[2] * m[2][0]) / dt;
            a = clampf(a, -3.0f * G, 3.0f * G);              /* crashes are not turns */
            st->lat += (a - st->lat) * follow(dt, 0.12f);
        } else {
            st->lat *= 1.0f - follow(dt, 0.12f);            /* car was placed: forget, don't jump */
        }
        st->vprev[0] = vel[0]; st->vprev[1] = vel[1]; st->vprev[2] = vel[2];
        st->have_prev = 1;
        {
            float target = 0.0f;
            if (s->roll_on)
                target = clampf(s->roll_direction * s->roll_strength * (st->lat / G)
                                * ramp(kmh, s->roll_min_speed, s->roll_full_speed),
                                -s->roll_max, s->roll_max);
            st->roll += (target - st->roll) * follow(dt, s->roll_smoothing);
        }
        st->shake += ((s->shake_on ? lin(kmh, s->shake_start_speed, s->shake_full_speed) : 0.0f) - st->shake)
                     * follow(dt, 0.4f);
        st->t += dt * clampf(s->shake_frequency, 0.0f, 5.0f);
        while (st->t >= 100.0f) st->t -= 100.0f;            /* every frequency is k/100 Hz */
    }

    roll = st->roll * st->fade;
    amp  = s->shake_strength * st->shake * st->fade;
    move = s->shake_move * st->shake * st->fade;
    if (amp > 0.0f) {
        pitch = amp * buffet(st->t, 1u);
        yaw   = amp * 0.8f * buffet(st->t, 2u);
        roll += amp * 0.6f * buffet(st->t, 3u);
    }
    if (move > 0.0f) {
        dx = move * buffet(st->t, 4u);
        dy = move * buffet(st->t, 5u);
    }

    if (out) {
        out->roll = roll; out->pitch = pitch; out->yaw = yaw;
        out->dx = dx; out->dy = dy; out->shake = st->shake * st->fade;
        out->lat_g = st->lat / G; out->up_axis = up; out->y_sign = (int)ysign;
    }
    if (absf(roll) < 0.0005f && absf(pitch) < 0.0005f && absf(yaw) < 0.0005f && dx == 0.0f && dy == 0.0f) return 0;

    /* roll: positive = camera turns clockwise around its forward axis when view Y is up */
    turn(m, 0, 1, roll * ysign);
    turn(m, 1, 2, pitch);
    turn(m, 2, 0, yaw);
    /* move the camera in its own plane: shifting view-space coordinates by (dx, dy) */
    m[3][0] += dx;
    m[3][1] += dy;
    return 1;
}
