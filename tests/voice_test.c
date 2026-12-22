/* SPDX-License-Identifier: MPL-2.0 */
/* The voice, measured on a held saw C2 (65 Hz, cutoff ~800 Hz, no envelope):
 *   gcc -O2 -Idsp tests/voice_test.c dsp/ba55_core.c -lm -o build/voice_test && build/voice_test
 * Up to v0.4.0 the filter saturated what its integrators had stored, at every sample: a leak. RESONANCE did next to
 * nothing and low cutoffs lost up to 12 dB of the bass. This keeps it from coming back. */
#include <math.h>
#include <stdio.h>
#include "ba55_core.h"

static ba_engine e;
static ba_patch p;
static float x[88200 + 256];
static int fails;

static void tone(int cut, int res, int drive, int sub, int eco)
{
    float r[256];
    int t;
    ba_patch_init(&p);
    p.p[P_WAVE] = 64; p.p[P_SUB] = (uint8_t)sub; p.p[P_DRIVE] = (uint8_t)drive; p.p[P_CUTOFF] = (uint8_t)cut;
    p.p[P_RESON] = (uint8_t)res; p.p[P_FDEPTH] = 0; p.p[P_VREL] = 127;
    ba_init(&e, 44100.0f, &p);
    e.eco = eco;
    ba_note_on(&e, 36, 100);
    for (t = 0; t < 88200; t += 256)
        ba_render(&e, x + t, r, 256);
}
static double level(double f)
{
    double re = 0, im = 0;
    int i, n = 43000;
    for (i = 0; i < n; i++) {
        double w = 0.5 - 0.5 * cos(6.283185307 * i / n), a = 6.283185307 * f * i / 44100.0;
        re += x[44100 + i] * w * cos(a);
        im += x[44100 + i] * w * sin(a);
    }
    return 10.0 * log10((re * re + im * im) * 16.0 / n / n + 1e-12);
}
static void check(int ok, const char *what)
{
    printf("[%s] %s\n", ok ? " ok " : "FAIL", what);
    fails += !ok;
}
int main(void)
{
    static const int R[4] = {0, 70, 100, 118};
    const double f = 65.406;
    int eco, i, h, k;
    for (eco = 0; eco < 2; eco++) {
        double top[4], low[4], b0, b1, sb;
        for (i = 0; i < 4; i++) {
            tone(67, R[i], 0, 0, eco);
            low[i] = level(f);
            top[i] = -99;
            for (h = 10; h <= 14; h++)
                top[i] = fmax(top[i], level(f * h));
        }
        printf("%soversampled: overtone at the cutoff %.0f %.0f %.0f %.0f dB, bass %.1f .. %.1f dB\n", eco ? "not " : "", top[0], top[1], top[2], top[3], low[0], low[3]);
        check(top[1] > top[0] + 5 && top[2] > top[1] + 3 && top[3] > top[2] + 2, "RESONANCE rises along the whole knob");
        check(fabs(low[3] - low[0]) < 1.5, "the lowpass keeps its bass");
        tone(45, 60, 0, 0, eco); b0 = level(f);
        tone(45, 60, 0, 127, eco); b1 = level(f); sb = level(f * 0.5);
        check(b1 > b0 - 4.5 && sb > b0 + 2, "SUB adds an octave below, the root stays");
    }
    for (i = 0, k = 1; i < 128; i += 9)     /* every cutoff at full resonance and drive: finite, in bounds */
        for (eco = 0; eco < 2; eco++) {
            tone(i, 127, 127, 127, eco);
            for (h = 0; h < 88200; h++)
                k = k && x[h] >= -1.0f && x[h] <= 1.0f;
        }
    check(k, "full resonance and drive: stable at every cutoff");
    return fails != 0;
}
