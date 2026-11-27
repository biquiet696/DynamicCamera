/*
 * Dynamic Camera - effect maths (no Windows, no game addresses; the native tests build this file).
 * Copyright (C) 2026 biquiet696 (bequiet666). License: GPL-3.0-or-later (see LICENSE)
 */
#ifndef DC_CORE_H
#define DC_CORE_H

typedef struct dc_settings {
    /* roll in turns */
    int   roll_on;
    float roll_strength;      /* degrees of roll per 1 g of sideways acceleration */
    float roll_max;           /* degrees */
    float roll_smoothing;     /* seconds; bigger = softer and later */
    float roll_min_speed;     /* km/h: no roll below */
    float roll_full_speed;    /* km/h: full roll above */
    float roll_direction;     /* 1 = lean into the turn, -1 = lean out */
    /* shake at speed */
    int   shake_on;
    float shake_strength;     /* degrees of jolting at full shake */
    float shake_move;         /* metres the camera is thrown around at full shake */
    float shake_start_speed;  /* km/h */
    float shake_full_speed;   /* km/h */
    float shake_frequency;    /* 1 = default speed of the wobble */
} dc_settings;

typedef struct dc_state {
    float vprev[3];
    int   have_prev;
    float lat;                /* smoothed sideways acceleration along the camera's right axis, m/s^2 */
    float roll;               /* smoothed roll, degrees */
    float shake;              /* smoothed shake amount 0..1 */
    float fade;               /* 0..1: effects fade in/out on toggle and camera changes */
    float t;                  /* shake time, wraps at 100 s */
} dc_state;

typedef struct dc_out {
    float roll, pitch, yaw;   /* degrees applied this frame */
    float dx, dy;             /* metres the camera was moved (view space) */
    float shake;              /* shake amount 0..1 */
    float lat_g;              /* smoothed sideways g */
    int   up_axis, y_sign;
} dc_out;

void  dc_defaults(dc_settings *s);
void  dc_reset(dc_state *st);
/* One camera frame. vel: car velocity (world, m/s); speed: |vel| as the game keeps it;
 * want: effects allowed for this camera; m: the camera's world->view matrix (row vectors,
 * view +Z forward), changed in place. Returns 1 if m was changed. */
int   dc_step(dc_state *st, const dc_settings *s, float dt, const float vel[3], float speed, int want,
              float m[4][4], dc_out *out);

float dc_sin(float x);
float dc_cos(float x);
float dc_sqrt(float x);
float dc_exp(float x);

#endif
