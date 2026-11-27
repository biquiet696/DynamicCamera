/* Native test of the effect maths (x86-64 Linux, gcc): build with tests/run.sh */
#include <stdio.h>
#include <math.h>
#include "../src/dc_core.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void cam(float m[4][4])   /* world Z up, camera at origin looking along +X */
{
    float r[4][4] = {{0,0,1,0},{-1,0,0,0},{0,1,0,0},{0,0,0,1}};
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) m[i][j] = r[i][j];
}
static void xform(float m[4][4], const float p[3], float o[3])
{
    for (int j = 0; j < 3; j++) o[j] = p[0]*m[0][j] + p[1]*m[1][j] + p[2]*m[2][j] + m[3][j];
}
/* run seconds of a right turn: speed v m/s, lateral accel a m/s^2, at fps; returns final roll */
static float run(dc_settings *s, float v, float a, float fps, float secs, int want, dc_out *o, float m_out[4][4])
{
    dc_state st; dc_reset(&st);
    float dt = 1.0f / fps, w = a / v, ang = 0, m[4][4];
    int n = (int)(secs * fps + 0.5f);
    for (int i = 0; i < n; i++) {
        ang += w * dt;
        float vel[3] = { v * cosf(ang), -v * sinf(ang), 0 };   /* turning right = towards -Y */
        cam(m);   /* camera keeps facing +X: sideways accel is mostly along view X at small angles */
        /* keep the camera behind the car: rotate the camera with the heading */
        float c = cosf(ang), sn = sinf(ang);
        float colx[3] = { -sn, -c, 0 }, colz[3] = { c, -sn, 0 };   /* right, forward */
        for (int k = 0; k < 3; k++) { m[k][0] = colx[k]; m[k][1] = k == 2; m[k][2] = colz[k]; }
        dc_step(&st, s, dt, vel, v, want, m, o);
    }
    if (m_out) for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) m_out[i][j] = m[i][j];
    return o->roll;
}

int main(void)
{
    dc_settings s; dc_out o; float m[4][4];
    /* maths helpers */
    for (float x = -6; x <= 6; x += 0.37f) {
        CHECK(fabsf(dc_sin(x) - sinf(x)) < 1e-5f, "sin %f", x);
        CHECK(fabsf(dc_cos(x) - cosf(x)) < 1e-5f, "cos %f", x);
    }
    for (float x = -20; x <= 5; x += 0.73f) CHECK(fabsf(dc_exp(x) - expf(x)) <= 1e-5f * expf(x) + 1e-12f, "exp %f: %g vs %g", x, dc_exp(x), expf(x));
    CHECK(fabsf(dc_sqrt(2.0f) - 1.41421356f) < 1e-6f, "sqrt");

    dc_defaults(&s); s.shake_on = 0;
    /* 100 km/h right turn at 0.8 g: roll = 5 deg/g * 0.8 = 4.0 deg, into the turn */
    float r60 = run(&s, 27.78f, 0.8f * 9.81f, 60, 3, 1, &o, m);
    printf("right turn 0.8 g, 60 fps: roll %.3f deg, side g %.3f\n", r60, o.lat_g);
    CHECK(fabsf(r60 - 4.0f) < 0.1f, "roll magnitude %.3f", r60);
    /* screen check: a point ahead-right on the horizon must move UP when leaning into a right turn */
    {
        float mm[4][4], p[3] = { 10, -5, 0 }, q[3]; cam(mm);
        dc_state st; dc_reset(&st); st.fade = 1; st.roll = 2.0f; st.have_prev = 0;
        float vel[3] = {0,0,0};
        dc_settings s2 = s; s2.roll_on = 0;            /* roll decays slowly; one frame keeps ~2 deg */
        dc_step(&st, &s2, 0.0f, vel, 0, 1, mm, &o);    /* dt = 0: state frozen, only applied */
        xform(mm, p, q);
        printf("right-horizon point after roll +%.2f: view y = %.3f (must be > 0)\n", o.roll, q[1]);
        CHECK(q[1] > 0.05f, "lean-in direction");
        /* rotation must stay orthonormal and keep the camera position */
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
            float d = 0; for (int k = 0; k < 3; k++) d += mm[k][i] * mm[k][j];
            CHECK(fabsf(d - (i == j)) < 1e-5f, "orthonormal %d %d %f", i, j, d);
        }
        CHECK(mm[3][0] == 0 && mm[3][1] == 0 && mm[3][2] == 0, "position kept");
    }
    float r30 = run(&s, 27.78f, 0.8f * 9.81f, 30, 3, 1, &o, 0);
    float r144 = run(&s, 27.78f, 0.8f * 9.81f, 144, 3, 1, &o, 0);
    printf("same turn: 30 fps %.3f, 60 fps %.3f, 144 fps %.3f\n", r30, r60, r144);
    CHECK(fabsf(r30 - r144) < 0.05f && fabsf(r60 - r144) < 0.05f, "frame-rate independent");
    /* left turn gives the opposite sign; direction -1 flips; max clamps; slow speed fades */
    float rl = run(&s, 27.78f, -0.8f * 9.81f, 60, 3, 1, &o, 0);
    CHECK(fabsf(rl + r60) < 0.05f, "left turn %.3f", rl);
    s.roll_direction = -1; CHECK(run(&s, 27.78f, 0.8f * 9.81f, 60, 3, 1, &o, 0) < -3.9f, "direction -1"); s.roll_direction = 1;
    CHECK(fabsf(run(&s, 40.0f, 3.0f * 9.81f, 60, 3, 1, &o, 0) - 6.0f) < 0.05f, "clamped to MaxAngle");
    CHECK(fabsf(run(&s, 5.0f, 0.8f * 9.81f, 60, 3, 1, &o, 0)) < 0.01f, "no roll at 18 km/h");
    CHECK(fabsf(run(&s, 27.78f, 0.8f * 9.81f, 60, 3, 0, &o, 0)) < 0.01f, "off for other cameras");
    /* time to reach 90 %% */
    {
        dc_state st; dc_reset(&st); float t = 0, v = 27.78f, a = 0.8f * 9.81f, ang = 0; int hit = 0;
        for (int i = 0; i < 600 && !hit; i++) { float dt = 1/60.f; ang += a / v * dt; t += dt;
            float vel[3] = { v * cosf(ang), -v * sinf(ang), 0 }; cam(m);
            float c = cosf(ang), sn = sinf(ang); float cx[3] = {-sn,-c,0}, cz[3] = {c,-sn,0};
            for (int k = 0; k < 3; k++) { m[k][0] = cx[k]; m[k][1] = k == 2; m[k][2] = cz[k]; }
            dc_step(&st, &s, dt, vel, v, 1, m, &o); if (o.roll > 3.6f) hit = 1; }
        printf("90%% of the roll after %.2f s\n", t);
        CHECK(t > 0.3f && t < 1.2f, "response time");
    }
    /* teleport: a 200 km/h jump in velocity must not kick the camera */
    {
        dc_state st; dc_reset(&st); float mx = 0;
        for (int i = 0; i < 300; i++) { float vel[3] = { i < 150 ? 20.f : -40.f, i < 150 ? 0.f : 30.f, 0 };
            cam(m); dc_step(&st, &s, 1/60.f, vel, 25, 1, m, &o); if (fabsf(o.roll) > mx) mx = fabsf(o.roll); }
        printf("teleport: max roll %.4f deg\n", mx);
        CHECK(mx < 0.01f, "teleport ignored");
    }
    /* shake: bounded, smooth, scales with speed (0.9 deg at 320 km/h and above) */
    dc_defaults(&s); s.roll_on = 0;
    {
        dc_state st; dc_reset(&st); float mx = 0, step = 0, prev = 0; int first = 1;
        for (int i = 0; i < 60 * 20; i++) { float v = 330 / 3.6f, vel[3] = { v, 0, 0 };
            cam(m); dc_step(&st, &s, 1/60.f, vel, v, 1, m, &o);
            if (i > 300) { if (fabsf(o.pitch) > mx) mx = fabsf(o.pitch); if (!first && fabsf(o.pitch - prev) > step) step = fabsf(o.pitch - prev); first = 0; }
            prev = o.pitch; }
        printf("shake at 330 km/h: max pitch %.3f deg, max change per frame %.4f deg\n", mx, step);
        CHECK(mx > 0.5f && mx <= 0.9001f, "shake amplitude");
        CHECK(step < 0.5f, "shake has no jumps");
        { dc_state s2; dc_reset(&s2); float mdx = 0, mdy = 0;
          for (int i = 0; i < 60 * 20; i++) { float v = 330 / 3.6f, vel[3] = { v, 0, 0 };
            cam(m); dc_step(&s2, &s, 1/60.f, vel, v, 1, m, &o);
            if (i > 300) { if (fabsf(o.dx) > mdx) mdx = fabsf(o.dx); if (fabsf(o.dy) > mdy) mdy = fabsf(o.dy); } }
          printf("camera thrown around by up to %.1f cm sideways, %.1f cm up/down\n", mdx * 100, mdy * 100);
          CHECK(mdx > 0.06f && mdx <= 0.1201f && mdy > 0.06f && mdy <= 0.1201f, "camera movement");
          /* 155 mph = 249.5 km/h, half way between 193 and 306 km/h: half the shake (linear) */
          dc_reset(&s2); for (int i = 0; i < 300; i++) { float v = 249.5f / 3.6f, vel[3] = { v, 0, 0 };
            cam(m); dc_step(&s2, &s, 1/60.f, vel, v, 1, m, &o); }
          printf("at 155 mph shake amount %.2f\n", o.shake);
          CHECK(fabsf(o.shake - 0.5f) < 0.02f, "linear ramp"); }
        dc_reset(&st); mx = 0;
        for (int i = 0; i < 600; i++) { float v = 190 / 3.6f, vel[3] = { v, 0, 0 };
            cam(m); dc_step(&st, &s, 1/60.f, vel, v, 1, m, &o); if (fabsf(o.pitch) > mx) mx = fabsf(o.pitch); }
        CHECK(mx < 1e-4f, "no shake at 190 km/h (%.5f)", mx);
    }
    /* NaN dt and huge dt are survived */
    { dc_state st; dc_reset(&st); float vel[3] = {30,0,0}; cam(m);
      dc_step(&st, &s, NAN, vel, 30, 1, m, &o); dc_step(&st, &s, 5.0f, vel, 30, 1, m, &o);
      for (int i = 0; i < 16; i++) CHECK(m[i/4][i%4] == m[i/4][i%4], "nan in matrix"); }

    printf(fails ? "%d FAILED\n" : "all checks passed\n", fails);
    return fails != 0;
}
